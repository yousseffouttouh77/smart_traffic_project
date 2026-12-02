#pragma once
#include <Arduino.h>
#include "Config.h"

class UltrasonicSensor {
private:
  uint8_t echoPin;
  bool    present;
  bool    pendState;
  uint8_t pendCount;
  uint8_t failCount;
  bool    faulty;

  long readCm(uint8_t trigPin) const {
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    unsigned long d = pulseIn(echoPin, HIGH, Config::ECHO_TIMEOUT_US);
    if (d == 0) return -1;
    return (long)(d / 58);
  }

public:
  UltrasonicSensor()
    : echoPin(0), present(false), pendState(false), pendCount(0), failCount(0), faulty(false) {}

  void init(uint8_t pin) {
    echoPin   = pin;
    present   = false;
    pendState = false;
    pendCount = 0;
    failCount = 0;
    faulty    = false;
    pinMode(echoPin, INPUT);
  }

  void sample(uint8_t trigPin) {
    long cm = readCm(trigPin);
    if (cm < 0) {
      if (failCount < 255) failCount++;
      if (failCount >= Config::SENSOR_FAULT_LIMIT) faulty = true;
      return;
    }
    failCount = 0;
    faulty    = false;

    bool p = (cm <= Config::SENSOR_PRESENT_CM);
    if (p == pendState) {
      if (pendCount < 255) pendCount++;
    } else {
      pendState = p;
      pendCount = 1;
    }
    if (pendCount >= Config::SENSOR_CONFIRM) present = p;
  }

  bool isPresent() const { return present; }
  bool isFaulty()  const { return faulty; }
};