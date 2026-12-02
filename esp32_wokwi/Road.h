#pragma once
#include <Arduino.h>
#include "Config.h"
#include "UltrasonicSensor.h"

class Road {
private:
  int              id;
  UltrasonicSensor sensors[Config::NUM_SENSORS];
  uint32_t         pedRedSince;
  uint32_t         lastPedGreen;
  bool             prevPedRed;
  bool             pedGreenOn;

public:
  Road() : id(0), pedRedSince(0), lastPedGreen(0), prevPedRed(false), pedGreenOn(false) {}

  void init(int roadId, const uint8_t echoPins[Config::NUM_SENSORS]) {
    id           = roadId;
    pedRedSince  = 0;
    lastPedGreen = 0;
    prevPedRed   = false;
    pedGreenOn   = false;
    for (uint8_t k = 0; k < Config::NUM_SENSORS; k++) {
      sensors[k].init(echoPins[k]);
    }
  }

  void sampleSensor(uint8_t k, uint8_t trigPin) {
    if (k < Config::NUM_SENSORS) sensors[k].sample(trigPin);
  }

  uint8_t activeSensorCount(bool &anyFault) const {
    uint8_t c = 0;
    for (uint8_t k = 0; k < Config::NUM_SENSORS; k++) {
      if (sensors[k].isFaulty()) anyFault = true;
      else if (sensors[k].isPresent()) c++;
    }
    return c;
  }

  bool hasFault() const {
    for (uint8_t k = 0; k < Config::NUM_SENSORS; k++) {
      if (sensors[k].isFaulty()) return true;
    }
    return false;
  }

  bool updatePedestrian(bool ownGroup, bool carRed, uint32_t el, uint32_t ryMs, uint32_t greenMs, uint32_t now) {
    if (carRed && !prevPedRed) pedRedSince = now;
    prevPedRed = carRed;

    bool green = !ownGroup && carRed
                 && (el >= ryMs)
                 && (now - pedRedSince >= Config::PED_DELAY_MS)
                 && (el + Config::PED_CLEAR_BEFORE_END_MS < ryMs + greenMs);
    if (green) lastPedGreen = now;
    pedGreenOn = green;
    return green;
  }

  bool     isPedGreenOn()    const { return pedGreenOn; }
  uint32_t getLastPedGreen() const { return lastPedGreen; }
};