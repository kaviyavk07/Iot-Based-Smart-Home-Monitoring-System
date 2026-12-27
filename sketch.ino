// IoT Smart Home Automation: ESP32 + WiFi + MQTT web dashboard
#include <WiFi.h>
#include <PubSubClient.h>
#include "config.h"   // WiFi and topic settings (not published)

const int LIGHT_PIN = 26;
const int FAN_PIN = 27;
const unsigned long WIFI_RETRY = 10000;
const unsigned long MQTT_RETRY = 5000;

WiFiClient net;
PubSubClient mqtt(net);

bool lightOn = false;
bool fanOn = false;
bool wifiWasUp = false;
unsigned long lastWifiTry = 0;
unsigned long lastMqttTry = 0;

String topic(const char* name) {
  return String(TOPIC_PREFIX) + "/" + name;
}

void publishStates() {
  mqtt.publish(topic("light/state").c_str(), lightOn ? "ON" : "OFF", true);
  mqtt.publish(topic("fan/state").c_str(), fanOn ? "ON" : "OFF", true);
}

// Runs when the dashboard sends a command
void onMessage(char* t, byte* payload, unsigned int length) {
  String message;
  for (unsigned int i = 0; i < length; i++) message += (char)payload[i];
  if (message != "ON" && message != "OFF") return;

  bool on = (message == "ON");
  if (topic("light/set") == t) {
    lightOn = on;
    digitalWrite(LIGHT_PIN, on);
    Serial.println("Light " + message);
  } else if (topic("fan/set") == t) {
    fanOn = on;
    digitalWrite(FAN_PIN, on);
    Serial.println("Fan " + message);
  }
  publishStates();
}

void keepWiFiConnected() {
  bool up = (WiFi.status() == WL_CONNECTED);
  if (up && !wifiWasUp) Serial.println("WiFi connected: " + WiFi.localIP().toString());
  if (!up && wifiWasUp) {
    Serial.println("WiFi lost. Retrying in 10 s...");
    lastWifiTry = millis();
  }
  wifiWasUp = up;

  if (!up && millis() - lastWifiTry >= WIFI_RETRY) {
    lastWifiTry = millis();
    Serial.println("Reconnecting WiFi...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

void keepMqttConnected() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (millis() - lastMqttTry < MQTT_RETRY) return;
  lastMqttTry = millis();

  String id = "esp32-" + String(TOPIC_PREFIX);
  // The last four values make the broker announce "offline" if the ESP32 vanishes
  if (mqtt.connect(id.c_str(), topic("status").c_str(), 0, true, "offline")) {
    mqtt.publish(topic("status").c_str(), "online", true);
    mqtt.subscribe(topic("light/set").c_str());
    mqtt.subscribe(topic("fan/set").c_str());
    publishStates();
    Serial.println("Dashboard link ready");
  } else {
    Serial.println("MQTT failed, will retry");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LIGHT_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
  mqtt.setKeepAlive(5);

  Serial.println("Connecting to WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiTry = millis();
}

void loop() {
  // Type "drop" in the Serial Monitor to test reconnection
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    if (command == "drop") {
      Serial.println("Test: disconnecting WiFi");
      WiFi.disconnect();
    }
  }

  keepWiFiConnected();
  keepMqttConnected();
  mqtt.loop();
}
