#include <WiFi.h>
#include <PubSubClient.h>

#define TOPIC_BASE "noise-iot/Zammouri-Smaili"

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";
const char* MQTT_HOST = "broker.hivemq.com";
const int   MQTT_PORT = 1883;

const char* T_DATA   = TOPIC_BASE "/data";
const char* T_STATUS = TOPIC_BASE "/status";
const char* T_THRESH = TOPIC_BASE "/threshold";

const int PIN_MIC_AO = 34;
const int PIN_MIC_DO = 27;
const int PIN_LED    = 26;

int thresholdDb = 70;
unsigned long lastPublish = 0;

WiFiClient wifi;
PubSubClient mqtt(wifi);

void onMessage(char* topic, byte* payload, unsigned int len) {
  if (strcmp(topic, T_THRESH) != 0) return;
  String s;
  for (unsigned int i = 0; i < len; i++) s += (char)payload[i];
  thresholdDb = constrain(s.toInt(), 30, 120);
  Serial.printf("Threshold set to %d dB\n", thresholdDb);
}

void connectWifi() {
  Serial.print("Connecting to Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
  while (WiFi.status() != WL_CONNECTED) { delay(250); Serial.print("."); }
  Serial.println(" connected");
}

void connectMqtt() {
  while (!mqtt.connected()) {
    String id = "esp32-noise-" + String(random(0xffff), HEX);
    Serial.print("Connecting to MQTT... ");

    if (mqtt.connect(id.c_str(), NULL, NULL, T_STATUS, 0, true, "offline")) {
      Serial.println("ok");
      mqtt.publish(T_STATUS, "online", true);
      mqtt.subscribe(T_THRESH);
    } else {
      Serial.printf("failed (rc=%d), retrying\n", mqtt.state());
      delay(2000);
    }
  }
}

int readNoiseDb() {
  long sum = 0;
  for (int i = 0; i < 64; i++) { sum += analogRead(PIN_MIC_AO); delay(2); }
  int raw = sum / 64;
  return 30 + (raw * 90L) / 4095;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_MIC_DO, INPUT);
  pinMode(PIN_LED, OUTPUT);
  connectWifi();
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWifi();
  if (!mqtt.connected()) connectMqtt();
  mqtt.loop();

  if (millis() - lastPublish >= 1000) {
    lastPublish = millis();
    int db = readNoiseDb();
    bool alarm = db >= thresholdDb;
    digitalWrite(PIN_LED, alarm ? HIGH : LOW);

    char msg[96];
    snprintf(msg, sizeof(msg),
             "{\"db\":%d,\"threshold\":%d,\"alarm\":%s,\"digital\":%d}",
             db, thresholdDb, alarm ? "true" : "false", digitalRead(PIN_MIC_DO));
    mqtt.publish(T_DATA, msg);
    Serial.println(msg);
  }
}
