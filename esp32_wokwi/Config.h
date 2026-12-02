#pragma once
#include <Arduino.h>
#include <DHT.h>

namespace Config {
  constexpr uint8_t  NUM_ROADS         = 4;
  constexpr uint8_t  NUM_GROUPS        = 2;
  constexpr uint8_t  NUM_SENSORS       = 3;
  constexpr uint8_t  SENSORS_PER_GROUP = 6;

  const uint8_t LEVEL_FROM_COUNT[SENSORS_PER_GROUP + 1] = {0, 1, 1, 2, 2, 3, 3};

  // Durées du vert selon le niveau du groupe (ms)
  constexpr uint32_t GREEN_LEVEL_MS[4] = {15000, 30000, 60000, 90000};

  // Bornes
  constexpr uint32_t MIN_GREEN_MS = 15000;
  constexpr uint32_t MAX_GREEN_MS = 90000;
  constexpr uint32_t MIN_RED_MS   = 10000;
  constexpr uint32_t MAX_RED_MS   = 300000;

  // Feux voitures
  constexpr uint32_t YELLOW_MS      = 3000;
  constexpr bool     USE_RED_YELLOW = true;
  constexpr uint32_t RED_YELLOW_MS  = 2000;
  constexpr uint32_t ALL_RED_MS     = 1000;

  // Piétons
  constexpr uint32_t PED_DELAY_MS            = 2000;
  constexpr uint32_t PED_CLEAR_BEFORE_END_MS = 3000;
  constexpr uint32_t PED_MAX_WAIT_MS         = 150000;

  // Capteurs ultrasons
  constexpr uint16_t SENSOR_PRESENT_CM   = 150;
  constexpr uint32_t ECHO_TIMEOUT_US     = 45000;
  constexpr uint32_t SENSOR_PERIOD_MS    = 100;
  constexpr uint8_t  SENSOR_CONFIRM      = 2;
  constexpr uint8_t  SENSOR_FAULT_LIMIT  = 5;
  constexpr uint8_t  FAULT_DEFAULT_LEVEL = 2;

  // DHT22
  constexpr uint8_t  DHT_PIN             = 17;
  constexpr uint8_t  DHT_TYPE            = DHT22;
  constexpr uint32_t DHT_PERIOD_MS       = 5000;
  constexpr float    HUMIDITY_WET_PCT    = 80.0f;
  constexpr float    TEMP_ICE_C          = 3.0f;
  constexpr uint32_t WET_YELLOW_EXTRA_MS = 1000;

  // Priorités / commandes
  constexpr uint32_t EARLY_CLEAR_HOLD_MS    = 5000;
  constexpr uint32_t EMERGENCY_MIN_GREEN_MS = 3000;
  constexpr uint32_t COMMAND_COOLDOWN_MS    = 1000;
  constexpr uint32_t STATUS_PERIOD_MS       = 5000;

  // Wi-Fi
  const char* const  WIFI_SSID     = "Wokwi-GUEST";
  const char* const  WIFI_PASSWORD = "";
  constexpr uint32_t WIFI_RETRY_MS = 10000;

  // MQTT
  const char* const  MQTT_SERVER                 = "broker.hivemq.com";
  constexpr uint16_t MQTT_PORT                   = 1883;
  const char* const  MQTT_CLIENT_ID              = "esp32-smart-intersection";
  constexpr bool     MQTT_APPEND_UNIQUE_SUFFIX   = true;
  constexpr uint32_t MQTT_RETRY_MS               = 5000;
  constexpr uint32_t MQTT_FIRST_ATTEMPT_DELAY_MS = 1000;
  constexpr uint16_t MQTT_KEEPALIVE_S            = 15;
  constexpr uint16_t MQTT_SOCKET_TIMEOUT_S       = 2;

  const char* const  MQTT_TOPIC_TELEMETRY = "smartcity/intersection01/telemetry";
  const char* const  MQTT_TOPIC_CMD       = "smartcity/intersection01/cmd";

  constexpr uint32_t TELEMETRY_PERIOD_MS   = 5000;
  constexpr uint16_t TELEMETRY_BUFFER_SIZE = 512;
  constexpr uint8_t  MQTT_CMD_MAX_LEN      = 64;

  // Brochage
  const uint8_t PIN_ECHO[NUM_ROADS][NUM_SENSORS] = {
    {34, 35, 36},   // 0 = N
    {39, 32, 33},   // 1 = E
    {25, 26, 27},   // 2 = S
    {14, 13, 4}     // 3 = W
  };
  constexpr uint8_t PIN_TRIG     = 16;
  constexpr uint8_t PIN_SR_DATA  = 18;
  constexpr uint8_t PIN_SR_CLK   = 19;
  constexpr uint8_t PIN_SR_LATCH = 21;

  // Helpers bits 74HC595 et groupes
  constexpr uint8_t bitCarR(int r) { return 5 * r + 0; }
  constexpr uint8_t bitCarY(int r) { return 5 * r + 1; }
  constexpr uint8_t bitCarG(int r) { return 5 * r + 2; }
  constexpr uint8_t bitPedR(int r) { return 5 * r + 3; }
  constexpr uint8_t bitPedG(int r) { return 5 * r + 4; }

  constexpr uint8_t groupOf(int r)   { return r % 2; }
  inline const char* groupName(int g) { return g == 0 ? "NS" : (g == 1 ? "EW" : "--"); }
  inline const char* jsonBool(bool v) { return v ? "true" : "false"; }
}