#pragma once
#include <Arduino.h>
#include "Config.h"
#include "ShiftRegisterChain.h"
#include "Road.h"
#include "EnvironmentMonitor.h"

class TrafficController {
private:
  struct Slot {
    int      group;
    uint32_t start, ryMs, greenMs, yellowMs, allRedMs;
  };

  ShiftRegisterChain leds;
  EnvironmentMonitor env;
  Road               roads[Config::NUM_ROADS];
  uint8_t            trigPin;

  Slot     slot;
  uint32_t lastGreenEnd[Config::NUM_GROUPS];
  int      nextGroup;
  uint32_t emptySince;

  int      emergencyRoad;
  int      manualRoad;
  uint32_t lastCommand;

  uint32_t lastSensorUpdate;
  uint32_t lastStatusPrint;
  uint8_t  sensorIdx;
  String   serialBuf;

  uint8_t groupActiveCount(int g, bool &anyFault) const {
    uint8_t c = 0;
    anyFault = false;
    for (int r = g; r < Config::NUM_ROADS; r += 2) {
      c += roads[r].activeSensorCount(anyFault);
    }
    return c;
  }

  uint8_t groupLevel(int g) const {
    bool fault = false;
    uint8_t lv = Config::LEVEL_FROM_COUNT[groupActiveCount(g, fault)];
    if (fault && lv < Config::FAULT_DEFAULT_LEVEL) lv = Config::FAULT_DEFAULT_LEVEL;
    return lv;
  }

  int forcedGroup() const {
    if (manualRoad >= 0)    return Config::groupOf(manualRoad);
    if (emergencyRoad >= 0) return Config::groupOf(emergencyRoad);
    return -1;
  }

  const char* modeName() const {
    if (manualRoad >= 0)    return "manual";
    if (emergencyRoad >= 0) return "emergency";
    return "auto";
  }

  static uint32_t clampGreen(uint32_t g) {
    if (g < Config::MIN_GREEN_MS) return Config::MIN_GREEN_MS;
    if (g > Config::MAX_GREEN_MS) return Config::MAX_GREEN_MS;
    return g;
  }

  int peekNext() const {
    int f = forcedGroup();
    if (f >= 0 && f != slot.group) return f;
    if (slot.group < 0) return (groupLevel(1) > groupLevel(0)) ? 1 : 0;
    return 1 - slot.group;
  }

  uint32_t slotLength() const {
    return slot.ryMs + slot.greenMs + slot.yellowMs + slot.allRedMs;
  }

  void startSlot(int g, uint32_t now) {
    if (slot.group >= 0) {
      lastGreenEnd[slot.group] = slot.start + slot.ryMs + slot.greenMs + slot.yellowMs;
    }
    slot.group    = g;
    slot.start    = now;
    slot.ryMs     = Config::USE_RED_YELLOW ? Config::RED_YELLOW_MS : 0;
    slot.greenMs  = clampGreen(Config::GREEN_LEVEL_MS[groupLevel(g)]);
    slot.yellowMs = Config::YELLOW_MS + ((env.isOk() && env.isWet()) ? Config::WET_YELLOW_EXTRA_MS : 0);
    slot.allRedMs = Config::ALL_RED_MS;
    emptySince    = 0;
  }

  void updateSensors(uint32_t now) {
    if (now - lastSensorUpdate < Config::SENSOR_PERIOD_MS) return;
    lastSensorUpdate = now;
    roads[sensorIdx / Config::NUM_SENSORS].sampleSensor(sensorIdx % Config::NUM_SENSORS, trigPin);
    sensorIdx = (sensorIdx + 1) % (Config::NUM_ROADS * Config::NUM_SENSORS);
  }

  void manageSlot(uint32_t now) {
    uint32_t el         = now - slot.start;
    uint32_t greenStart = slot.ryMs;
    uint32_t greenEnd   = slot.ryMs + slot.greenMs;
    bool     inGreen    = (el >= greenStart && el < greenEnd);
    int      f          = forcedGroup();

    if (f >= 0 && f == slot.group) {
      int o = 1 - slot.group;
      uint32_t redAge = (lastGreenEnd[o] != 0) ? (now - lastGreenEnd[o]) : (now - slot.start);
      if (redAge > Config::MAX_RED_MS) {
        emergencyRoad = -1;
        manualRoad    = -1;
        f = -1;
        Serial.println("[MODE] Expire (MAX_RED_MS) -> automatique");
      }
    }

    if (f >= 0) {
      if (slot.group != f) {
        if (el < greenEnd) {
          uint32_t t = (el > greenStart) ? (el - greenStart) : 0;
          if (t < Config::EMERGENCY_MIN_GREEN_MS) t = Config::EMERGENCY_MIN_GREEN_MS;
          if (t < slot.greenMs) slot.greenMs = t;
        }
      } else if (inGreen) {
        uint32_t t = (el - greenStart) + Config::PED_CLEAR_BEFORE_END_MS + 2000;
        if (t > slot.greenMs) slot.greenMs = t;
      }
    } else if (inGreen) {
      uint32_t g = el - greenStart;
      if (g >= Config::MIN_GREEN_MS && groupLevel(slot.group) == 0) {
        if (emptySince == 0) emptySince = now;
        if (now - emptySince >= Config::EARLY_CLEAR_HOLD_MS) slot.greenMs = g;
      } else {
        emptySince = 0;
      }
      for (int r = slot.group; r < Config::NUM_ROADS; r += 2) {
        if (g >= Config::MIN_GREEN_MS && (now - roads[r].getLastPedGreen()) > Config::PED_MAX_WAIT_MS && g < slot.greenMs) {
          slot.greenMs = g;
        }
      }
    }

    nextGroup = peekNext();

    if (now - slot.start >= slotLength()) {
      bool redOk = (lastGreenEnd[nextGroup] == 0) || ((now - lastGreenEnd[nextGroup]) >= Config::MIN_RED_MS);
      if (redOk) startSlot(nextGroup, now);
    }
  }

  void render(uint32_t now) {
    uint32_t el   = now - slot.start;
    uint32_t bits = 0;

    for (int r = 0; r < Config::NUM_ROADS; r++) {
      bool own = (Config::groupOf(r) == slot.group);
      bool R = true, Y = false, G = false;

      if (own) {
        if (el < slot.ryMs)                                     { R = true;  Y = true; }
        else if (el < slot.ryMs + slot.greenMs)                 { R = false; G = true; }
        else if (el < slot.ryMs + slot.greenMs + slot.yellowMs) { R = false; Y = true; }
      }

      ShiftRegisterChain::setBit(bits, Config::bitCarR(r), R);
      ShiftRegisterChain::setBit(bits, Config::bitCarY(r), Y);
      ShiftRegisterChain::setBit(bits, Config::bitCarG(r), G);

      bool pedGreen = roads[r].updatePedestrian(own, R, el, slot.ryMs, slot.greenMs, now);
      ShiftRegisterChain::setBit(bits, Config::bitPedR(r), !pedGreen);
      ShiftRegisterChain::setBit(bits, Config::bitPedG(r), pedGreen);
    }

    leds.write(bits);
  }

  void handleSerial(uint32_t now) {
    while (Serial.available()) {
      char ch = (char)Serial.read();
      if (ch == '\n' || ch == '\r') {
        if (serialBuf.length()) processCommand(serialBuf, now);
        serialBuf = "";
      } else if (serialBuf.length() < 8) {
        serialBuf += ch;
      }
    }
  }

  void printStatus(uint32_t now) {
    if (now - lastStatusPrint < Config::STATUS_PERIOD_MS) return;
    lastStatusPrint = now;

    bool f0, f1;
    uint8_t c0 = groupActiveCount(0, f0), c1 = groupActiveCount(1, f1);

    Serial.print("Groupe actif="); Serial.print(Config::groupName(slot.group));
    Serial.print(" t="); Serial.print((now - slot.start) / 1000);
    Serial.print("s vert="); Serial.print(slot.greenMs / 1000);
    Serial.print("s next="); Serial.print(Config::groupName(nextGroup));
    Serial.print(" niveaux NS/EW="); Serial.print(groupLevel(0)); Serial.print('/'); Serial.print(groupLevel(1));
    Serial.print(" capteurs actifs="); Serial.print(c0); Serial.print('/'); Serial.print(c1);
    Serial.print(" pannes=");  for (int r = 0; r < Config::NUM_ROADS; r++) Serial.print(roads[r].hasFault() ? '!' : '.');
    Serial.print(" pietons="); for (int r = 0; r < Config::NUM_ROADS; r++) Serial.print(roads[r].isPedGreenOn() ? 'V' : 'R');
    Serial.print(" mode=");    Serial.print(modeName());
    Serial.print(" T=");       Serial.print(env.isOk() ? env.getTemp() : NAN);
    Serial.print(" H=");       Serial.println(env.isOk() ? env.getHum() : NAN);
  }

public:
  TrafficController()
    : leds(Config::PIN_SR_DATA, Config::PIN_SR_CLK, Config::PIN_SR_LATCH),
      env(Config::DHT_PIN, Config::DHT_TYPE),
      trigPin(Config::PIN_TRIG),
      slot{-1, 0, 0, 0, 0, 0},
      lastGreenEnd{0, 0},
      nextGroup(-1),
      emptySince(0),
      emergencyRoad(-1),
      manualRoad(-1),
      lastCommand(0),
      lastSensorUpdate(0),
      lastStatusPrint(0),
      sensorIdx(0),
      serialBuf("") {}

  void begin() {
    pinMode(trigPin, OUTPUT);
    for (int r = 0; r < Config::NUM_ROADS; r++) {
      roads[r].init(r, Config::PIN_ECHO[r]);
    }
    leds.begin();

    uint32_t bits = 0;
    for (int r = 0; r < Config::NUM_ROADS; r++) {
      ShiftRegisterChain::setBit(bits, Config::bitCarR(r), true);
      ShiftRegisterChain::setBit(bits, Config::bitPedR(r), true);
    }
    leds.write(bits);

    env.begin();
    for (uint8_t n = 0; n < Config::SENSOR_CONFIRM; n++) {
      for (int r = 0; r < Config::NUM_ROADS; r++) {
        for (uint8_t k = 0; k < Config::NUM_SENSORS; k++) {
          roads[r].sampleSensor(k, trigPin);
        }
      }
    }

    startSlot(peekNext(), millis());
  }

  void update(uint32_t now) {
    handleSerial(now);
    updateSensors(now);
    env.update(now);
    manageSlot(now);
    render(now);
    printStatus(now);
  }

  void processCommand(String c, uint32_t now) {
    c.trim();
    c.toUpperCase();
    if (c.length() == 0) return;

    if (lastCommand != 0 && (now - lastCommand) < Config::COMMAND_COOLDOWN_MS) {
      Serial.println("Commande ignoree (anti-spam)");
      return;
    }
    lastCommand = now;

    if (c[0] == 'A') {
      emergencyRoad = -1;
      manualRoad    = -1;
      Serial.println("Mode automatique");
      return;
    }

    if ((c[0] == 'E' || c[0] == 'M') && c.length() >= 2) {
      int r = -1;
      if (c[1] >= '0' && c[1] < '0' + Config::NUM_ROADS) r = c[1] - '0';
      else if (c[1] != '-') {
        Serial.println("Commande inconnue");
        return;
      }

      if (c[0] == 'E') { emergencyRoad = r; Serial.print("Urgence: "); }
      else             { manualRoad    = r; Serial.print("Manuel: ");  }
      Serial.println(r);
      return;
    }

    Serial.println("Commande inconnue");
  }

  int buildTelemetryJson(char* buf, size_t bufSize) const {
    char temp[12] = "null", hum[12] = "null";
    if (env.isOk()) {
      snprintf(temp, sizeof(temp), "%.1f", env.getTemp());
      snprintf(hum,  sizeof(hum),  "%.1f", env.getHum());
    }

    bool f0, f1;
    uint8_t c0 = groupActiveCount(0, f0), c1 = groupActiveCount(1, f1);

    return snprintf(buf, bufSize,
      "{\"groupLevels\":[%u,%u],\"sensorsActive\":[%u,%u],\"faulty\":[%s,%s,%s,%s],"
      "\"activeGroup\":%d,\"nextGroup\":%d,\"greenMs\":%lu,\"mode\":\"%s\","
      "\"pedGreenOn\":[%s,%s,%s,%s],"
      "\"temp\":%s,\"humidity\":%s,\"envOk\":%s,\"envWet\":%s}",
      groupLevel(0), groupLevel(1), c0, c1,
      Config::jsonBool(roads[0].hasFault()), Config::jsonBool(roads[1].hasFault()),
      Config::jsonBool(roads[2].hasFault()), Config::jsonBool(roads[3].hasFault()),
      slot.group, nextGroup, (unsigned long)slot.greenMs, modeName(),
      Config::jsonBool(roads[0].isPedGreenOn()), Config::jsonBool(roads[1].isPedGreenOn()),
      Config::jsonBool(roads[2].isPedGreenOn()), Config::jsonBool(roads[3].isPedGreenOn()),
      temp, hum, Config::jsonBool(env.isOk()), Config::jsonBool(env.isWet()));
  }

  int getEmergencyRoad() const { return emergencyRoad; }
  int getManualRoad()    const { return manualRoad; }
};