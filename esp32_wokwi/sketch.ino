#include <Arduino.h>
#include "TrafficController.h"
#include "MqttConnectivity.h"

TrafficController intersection;
MqttConnectivity  network(intersection);

void setup() {
  Serial.begin(115200);
  intersection.begin();
  network.begin();
}

void loop() {
  uint32_t now = millis();
  intersection.update(now);
  network.update(now);
}