#pragma once
#include <Arduino.h>
#include <DHT.h>
#include "Config.h"

class EnvironmentMonitor {
private:
  DHT      dht;
  bool     ok;
  bool     wet;
  float    temp;
  float    hum;
  uint32_t lastRead;

public:
  EnvironmentMonitor(uint8_t pin, uint8_t type)
    : dht(pin, type), ok(false), wet(false), temp(NAN), hum(NAN), lastRead(0) {}

  void begin() {
    dht.begin();
    readNow();
  }

  void readNow() {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (isnan(t) || isnan(h)) {
      ok  = false;
      wet = false;
      return;
    }
    ok   = true;
    temp = t;
    hum  = h;
    wet  = (h >= Config::HUMIDITY_WET_PCT) || (t <= Config::TEMP_ICE_C);
  }

  void update(uint32_t now) {
    if (now - lastRead < Config::DHT_PERIOD_MS) return;
    lastRead = now;
    readNow();
  }

  bool  isOk()    const { return ok; }
  bool  isWet()   const { return wet; }
  float getTemp() const { return temp; }
  float getHum()  const { return hum; }
};