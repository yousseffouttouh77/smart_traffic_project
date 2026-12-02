#pragma once
#include <Arduino.h>

class ShiftRegisterChain {
private:
  uint8_t  dataPin;
  uint8_t  clkPin;
  uint8_t  latchPin;
  uint32_t lastBits;

public:
  ShiftRegisterChain(uint8_t data, uint8_t clk, uint8_t latch)
    : dataPin(data), clkPin(clk), latchPin(latch), lastBits(0xFFFFFFFF) {}

  void begin() {
    pinMode(dataPin, OUTPUT);
    pinMode(clkPin, OUTPUT);
    pinMode(latchPin, OUTPUT);
  }

  void write(uint32_t bits) {
    if (bits == lastBits) return;
    digitalWrite(latchPin, LOW);
    for (int chip = 2; chip >= 0; chip--) {
      shiftOut(dataPin, clkPin, MSBFIRST, (bits >> (8 * chip)) & 0xFF);
    }
    digitalWrite(latchPin, HIGH);
    lastBits = bits;
  }

  static inline void setBit(uint32_t &bits, uint8_t n, bool v) {
    if (v) bits |= (1UL << n);
  }
};