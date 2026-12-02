#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "Config.h"
#include "TrafficController.h"

class MqttConnectivity {
private:
  TrafficController& controller;
  WiFiClient         netClient;
  PubSubClient       mqtt;
  String             clientId;
  uint32_t           lastWifiAttempt;
  uint32_t           lastMqttAttempt;
  uint32_t           wifiConnectedAt;
  uint32_t           lastTelemetry;
  bool               wifiWasUp;
  bool               mqttWasUp;
  int                lastWifiStatus;

  static MqttConnectivity*& instancePtr() {
    static MqttConnectivity* ptr = nullptr;
    return ptr;
  }

  static void callbackTrampoline(char* topic, byte* payload, unsigned int length) {
    if (instancePtr()) instancePtr()->onMessage(topic, payload, length);
  }

  static const char* wifiStatusName(int s) {
    switch (s) {
      case WL_IDLE_STATUS:     return "WL_IDLE_STATUS";
      case WL_NO_SSID_AVAIL:   return "WL_NO_SSID_AVAIL";
      case WL_SCAN_COMPLETED:  return "WL_SCAN_COMPLETED";
      case WL_CONNECTED:       return "WL_CONNECTED";
      case WL_CONNECT_FAILED:  return "WL_CONNECT_FAILED";
      case WL_CONNECTION_LOST: return "WL_CONNECTION_LOST";
      case WL_DISCONNECTED:    return "WL_DISCONNECTED";
      default:                 return "WL_?";
    }
  }

  static bool extractCommand(const char* in, char* out, size_t outSize) {
    while (*in == ' ' || *in == '\t' || *in == '\r' || *in == '\n') in++;
    const char* start = in;
    size_t len = 0;

    if (*in == '{') {
      const char* k = strstr(in, "\"cmd\"");
      if (!k) return false;
      k = strchr(k + 5, ':');
      if (!k) return false;
      k = strchr(k, '"');
      if (!k) return false;
      start = k + 1;
      const char* e = strchr(start, '"');
      if (!e) return false;
      len = (size_t)(e - start);
    } else {
      len = strlen(start);
    }

    while (len > 0 && (start[len - 1] == ' ' || start[len - 1] == '\t' || start[len - 1] == '\r' || start[len - 1] == '\n')) {
      len--;
    }
    if (len == 0 || len >= outSize) return false;
    memcpy(out, start, len);
    out[len] = '\0';
    return true;
  }

  void onMessage(char* topic, byte* payload, unsigned int length) {
    if (strcmp(topic, Config::MQTT_TOPIC_CMD) != 0) return;

    if (length == 0 || length > Config::MQTT_CMD_MAX_LEN) {
      Serial.print("[MQTT] Commande ignoree (taille invalide: ");
      Serial.print(length);
      Serial.println(")");
      return;
    }

    char raw[Config::MQTT_CMD_MAX_LEN + 1];
    memcpy(raw, payload, length);
    raw[length] = '\0';

    char cmd[16];
    if (!extractCommand(raw, cmd, sizeof(cmd))) {
      Serial.println("[MQTT] Commande ignoree (vide ou mal formee)");
      return;
    }

    Serial.print("[MQTT] Commande recue sur "); Serial.print(topic);
    Serial.print(" : "); Serial.println(cmd);

    int emBefore = controller.getEmergencyRoad();
    int maBefore = controller.getManualRoad();
    controller.processCommand(String(cmd), millis());

    Serial.print("[MQTT] Resultat : urgence="); Serial.print(controller.getEmergencyRoad());
    Serial.print(" manuel="); Serial.print(controller.getManualRoad());
    Serial.println((emBefore != controller.getEmergencyRoad() || maBefore != controller.getManualRoad())
                   ? " (modifie)" : " (inchange)");
  }

  void publishTelemetry(uint32_t now) {
    if ((now - lastTelemetry) < Config::TELEMETRY_PERIOD_MS) return;
    lastTelemetry = now;

    if (!mqtt.connected()) {
      Serial.println("[TELEMETRY] Ignoree (MQTT non connecte)");
      return;
    }

    char buf[Config::TELEMETRY_BUFFER_SIZE];
    int n = controller.buildTelemetryJson(buf, sizeof(buf));
    if (n <= 0 || n >= (int)sizeof(buf)) {
      Serial.println("[TELEMETRY] Echec : JSON trop long");
      return;
    }

    if (mqtt.publish(Config::MQTT_TOPIC_TELEMETRY, buf)) {
      Serial.print("[TELEMETRY] Publiee ("); Serial.print(n); Serial.println(" octets)");
    } else {
      Serial.println("[TELEMETRY] Echec de publication");
    }
  }

public:
  explicit MqttConnectivity(TrafficController& ctrl)
    : controller(ctrl),
      mqtt(netClient),
      lastWifiAttempt(0),
      lastMqttAttempt(0),
      wifiConnectedAt(0),
      lastTelemetry(0),
      wifiWasUp(false),
      mqttWasUp(false),
      lastWifiStatus(-1) {
    instancePtr() = this;
  }

  void begin() {
    clientId = String(Config::MQTT_CLIENT_ID);
    if (Config::MQTT_APPEND_UNIQUE_SUFFIX) {
      clientId += "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    }

    mqtt.setServer(Config::MQTT_SERVER, Config::MQTT_PORT);
    mqtt.setCallback(callbackTrampoline);
    mqtt.setKeepAlive(Config::MQTT_KEEPALIVE_S);
    mqtt.setSocketTimeout(Config::MQTT_SOCKET_TIMEOUT_S);
    mqtt.setBufferSize(Config::TELEMETRY_BUFFER_SIZE);

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    Serial.print("[WiFi] Connexion a "); Serial.println(Config::WIFI_SSID);
    WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
    lastWifiAttempt = millis();
  }

  void update(uint32_t now) {
    // ---- Wi-Fi ----
    wl_status_t st = WiFi.status();
    if ((int)st != lastWifiStatus) {
      lastWifiStatus = (int)st;
      Serial.print("[WiFi] Etat status="); Serial.print((int)st);
      Serial.print(" ("); Serial.print(wifiStatusName((int)st)); Serial.println(")");
    }

    bool wifiUp = (st == WL_CONNECTED);
    if (wifiUp && !wifiWasUp) {
      Serial.print("[WiFi] Connecte, IP="); Serial.println(WiFi.localIP());
      wifiConnectedAt = now;
      lastMqttAttempt = now - Config::MQTT_RETRY_MS;
    }
    if (!wifiUp && wifiWasUp) {
      Serial.println("[WiFi] Deconnecte");
      lastWifiAttempt = now;
    }
    wifiWasUp = wifiUp;

    if (!wifiUp && (now - lastWifiAttempt) >= Config::WIFI_RETRY_MS) {
      lastWifiAttempt = now;
      if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL) {
        Serial.println("[WiFi] Echec -> nouvelle tentative");
        WiFi.disconnect();
        WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
      } else {
        Serial.println("[WiFi] Tentative en cours, on patiente");
      }
    }

    // ---- MQTT ----
    if (wifiUp && mqtt.connected()) mqtt.loop();

    bool mqttUp = wifiUp && mqtt.connected();
    if (!mqttUp && mqttWasUp) Serial.println("[MQTT] Deconnecte");
    mqttWasUp = mqttUp;

    if (wifiUp && !mqttUp &&
        (now - wifiConnectedAt) >= Config::MQTT_FIRST_ATTEMPT_DELAY_MS &&
        (now - lastMqttAttempt) >= Config::MQTT_RETRY_MS) {
      lastMqttAttempt = now;
      Serial.print("[MQTT] Tentative de connexion a ");
      Serial.print(Config::MQTT_SERVER); Serial.print(':'); Serial.println(Config::MQTT_PORT);

      if (mqtt.connect(clientId.c_str())) {
        Serial.print("[MQTT] Connecte, client="); Serial.println(clientId);
        if (mqtt.subscribe(Config::MQTT_TOPIC_CMD)) {
          Serial.print("[MQTT] Abonne a "); Serial.println(Config::MQTT_TOPIC_CMD);
        }
        mqttWasUp = true;
      } else {
        Serial.print("[MQTT] Echec, rc="); Serial.print(mqtt.state());
        Serial.println(" - nouvelle tentative plus tard");
      }
    }

    publishTelemetry(now);
  }
};