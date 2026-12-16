// Smart Environmental Monitor · EE535 · University of Tripoli · Edition 2
#include <Arduino.h>
#include <DHT.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <mqtt_client.h>
#include <esp_sleep.h>
#include "monitor.h"
#if __has_include("uot_env_private.h")
#include "uot_env_private.h"
#else
#include "settings.example.h"
#endif

constexpr uint8_t sensorPin = 23, potPin = 34;
constexpr uint8_t leds[] = {5, 18, 19, 21, 22};
constexpr uint8_t buttons[] = {25, 26, 27};
extern const char dashboard[] asm("_binary_dashboard_html_start");
DHT dht(sensorPin, SENSOR_MODEL);
WebServer server(80);
Preferences prefs;
esp_mqtt_client_handle_t mqtt = nullptr;
env::Button keys[3];
env::Sample reading = {0, NAN, NAN};
env::History history;
env::Limits limits = {30, 70};
bool on = true, sampled = false, tempMode = true, relative = true, eco = false;
bool online = false, storage = false;
uint32_t lastRead = 0, wifiAttempt = 0;
int threshold = 20;

env::State state() {
  return env::classify(on, sampled, reading, limits, millis());
}

void light(unsigned n) {
  for (unsigned i = 0; i < 5; ++i) digitalWrite(leds[i], i < n ? HIGH : LOW);
}

void display() {
  env::State status = state();
  if (status == env::Fault || status == env::Stale) {
    light((millis() / 300) % 2 ? 5 : 0);
  } else if (status < env::Normal) {
    light(0);
  } else {
    light(env::bars(tempMode ? reading.temp : reading.hum, tempMode, relative, threshold));
  }
}

String pairJSON(env::Sample point) {
  if (!point.valid()) return "null,null";
  return String(point.temp, 1) + "," + String(point.hum, 1);
}

String report(bool includeHistory) {
  const env::State status = state();
  String result;
  result.reserve(includeHistory ? 4300 : 320);
  result = "{\"status\":\"";
  result += env::label(status);
  result += "\",\"sensor\":\"";
  result += SENSOR_MODEL == DHT11 ? "DHT11" : "DHT22";
  result += "\",\"values\":[";
  result += status >= env::Normal ? pairJSON(reading) : String("null,null");
  result += "],\"limits\":[" + String(limits.temp, 1) + "," + String(limits.hum, 1) + "]";
  result += ",\"mode\":\"";
  result += tempMode ? "Temperature" : "Humidity";
  result += "\",\"display\":\"";
  result += relative ? "Threshold" : "Absolute";
  result += "\",\"power\":\"";
  result += eco ? "Eco" : "Normal";
  result += "\",\"threshold\":" + String(threshold);
  result += ",\"uptime\":" + String(millis() / 1000);
  if (includeHistory) {
    result += ",\"history\":[";
    for (unsigned i = 0; i < history.size; ++i) {
      const env::Sample& s = history.at(i);
      if (i) result += ',';
      result += "[" + String(s.ms) + "," + pairJSON(s) + "]";
    }
    result += ']';
  }
  result += '}';
  return result;
}

void announce() {
  String payload = report(false);
  Serial.println(payload);
  if (mqtt && online) {
    esp_mqtt_client_enqueue(mqtt, MONITOR_TOPIC, payload.c_str(), payload.length(), 0, 0, false);
  }
}

void network(bool enable) {
  if (!MONITOR_SSID[0]) return;
  if (!enable) {
    if (mqtt) {
      esp_mqtt_client_destroy(mqtt);
      mqtt = nullptr;
    }
    server.stop();
    online = false;
    WiFi.mode(WIFI_OFF);
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  wifiAttempt = millis();
  WiFi.begin(MONITOR_SSID, MONITOR_PASSWORD);
}

void serve() {
  if (eco || !MONITOR_SSID[0]) return;
  if (WiFi.status() != WL_CONNECTED) {
    if (online) server.stop();
    if (uint32_t(millis() - wifiAttempt) >= 30000) {
      wifiAttempt = millis();
      WiFi.reconnect();
    }
    online = false;
    return;
  }
  if (!online) {
    online = true;
    server.begin();
    Serial.print("Dashboard http://");
    Serial.println(WiFi.localIP());
    if (MONITOR_BROKER[0] && !mqtt) {
      esp_mqtt_client_config_t cfg = {};
      cfg.uri = MONITOR_BROKER;
      mqtt = esp_mqtt_client_init(&cfg);
      if (!mqtt || esp_mqtt_client_start(mqtt) != ESP_OK) Serial.println("MQTT start failed");
    }
  }
  server.handleClient();
}

void sleepOnce() {
  if (!eco) network(false);
  light(0);
  Serial.flush();
  esp_sleep_enable_timer_wakeup(10000000ULL);
  esp_light_sleep_start();
  sampled = false;
  if (!eco) network(true);
}

void setEco(bool value) {
  if (value == eco) return;
  eco = value;
  network(!eco);
}

void command(String cmd) {
  cmd.trim();
  cmd.toUpperCase();
  if (!cmd.length()) return;
  if (cmd == "ON") on = true;
  else if (cmd == "OFF") { on = false; sampled = false; light(0); }
  else if (cmd == "MODE TEMP") tempMode = true;
  else if (cmd == "MODE HUM") tempMode = false;
  else if (cmd == "LED ABS") relative = false;
  else if (cmd == "LED REL") relative = true;
  else if (cmd == "ECO ON") setEco(true);
  else if (cmd == "ECO OFF") setEco(false);
  else if (cmd == "SLEEP") sleepOnce();
  else if (cmd.startsWith("LIMIT ")) {
    env::Limits next;
    char extra;
    if (sscanf(cmd.c_str(), "LIMIT %f %f %c", &next.temp, &next.hum, &extra) != 2 ||
        !next.valid()) {
      Serial.println("Expected LIMIT temperature_C humidity_pct");
      return;
    }
    limits = next;
    if (!storage || prefs.putBytes("limits", &limits, sizeof limits) != sizeof limits)
      Serial.println("Limits active for this run only");
  } else if (cmd != "STATUS") {
    Serial.println("Use ON, OFF, STATUS, MODE TEMP/HUM, LED ABS/REL, LIMIT 30 70, ECO ON/OFF, SLEEP");
    return;
  }
  threshold = env::target(analogRead(potPin), tempMode);
  announce();
}

void serialInput() {
  static char line[64];
  static size_t used = 0;
  static bool overflow = false;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n' || c == '\r') {
      line[used] = 0;
      if (overflow) Serial.println("Command too long");
      else if (used) command(String(line));
      used = 0;
      overflow = false;
    } else if (used < sizeof(line)-1) line[used++] = c;
    else overflow = true;
  }
}

void setup() {
  Serial.begin(115200);
  for (auto pin : leds) pinMode(pin, OUTPUT);
  for (auto pin : buttons) pinMode(pin, INPUT_PULLUP);
  pinMode(potPin, INPUT);
  dht.begin();
  storage = prefs.begin("uot-env", false);
  env::Limits saved;
  if (storage && prefs.getBytesLength("limits") == sizeof saved &&
      prefs.getBytes("limits", &saved, sizeof saved) == sizeof saved && saved.valid())
    limits = saved;
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", dashboard); });
  server.on("/api/status", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", report(true));
  });
  network(true);
  Serial.println("Environmental monitor 2 | type STATUS");
}

void loop() {
  serialInput();
  const uint32_t now = millis();
  if (keys[0].update(!digitalRead(buttons[0]), now)) tempMode = !tempMode;
  if (keys[1].update(!digitalRead(buttons[1]), now)) relative = !relative;
  if (keys[2].update(!digitalRead(buttons[2]), now)) setEco(!eco);
  threshold = env::target(analogRead(potPin), tempMode);
  if (on && uint32_t(now - lastRead) >= env::interval) {
    lastRead = now;
    reading = {now, dht.readTemperature(), dht.readHumidity()};
    sampled = true;
    history.push(reading);
    announce();
  }
  display();
  serve();
  // Keep the display and buttons active for 1.5 seconds before sleep.
  if (on && eco && sampled && uint32_t(now - lastRead) >= 1500) sleepOnce();
  delay(10);
}
