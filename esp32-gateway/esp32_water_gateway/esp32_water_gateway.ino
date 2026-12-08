/*
 * ESP32 MQTT gateway for the Smart Water Management & Control project
 *
 *   STM32 --(UART, JSON lines)--> ESP32 --(Wi-Fi / MQTT)--> Mosquitto --> Node-RED
 *   STM32 <--(UART, "CMD:..." )-- ESP32 <--(MQTT command)--
 *
 * Topics (DEVICE_ID = ws01):
 *   water/ws01/telemetry   STM32 telemetry JSON       (published, every ~2 s)
 *   water/ws01/ack         STM32 command acknowledge  (published)
 *   water/ws01/status      "online" / "offline"       (retained, Last Will)
 *   water/ws01/cmd         PUMP:AUTO | PUMP:ON | PUMP:OFF | RESET   (subscribed)
 *
 * Library needed (Library Manager): PubSubClient by Nick O'Leary
 */
#include <WiFi.h>
#include <PubSubClient.h>
#include "config.h"

static const char *T_TELEMETRY = "water/" DEVICE_ID "/telemetry";
static const char *T_ACK       = "water/" DEVICE_ID "/ack";
static const char *T_STATUS    = "water/" DEVICE_ID "/status";
static const char *T_CMD       = "water/" DEVICE_ID "/cmd";

WiFiClient   wifiClient;
PubSubClient mqtt(wifiClient);

static char     lineBuf[320];
static size_t   lineLen = 0;
static uint32_t lastWifiTry = 0, lastMqttTry = 0;

// Only these commands are forwarded to the STM32 (simple whitelist).
static bool commandAllowed(const String &c)
{
  return c == "PUMP:AUTO" || c == "PUMP:ON" || c == "PUMP:OFF" || c == "RESET";
}

void onMqttMessage(char *topic, byte *payload, unsigned int length)
{
  String cmd;
  for (unsigned int i = 0; i < length; i++) cmd += (char)payload[i];
  cmd.trim();
  cmd.toUpperCase();

  if (commandAllowed(cmd)) {
    Serial2.print("CMD:");
    Serial2.print(cmd);
    Serial2.print('\n');
    Serial.printf("[MQTT->STM32] CMD:%s\n", cmd.c_str());
  } else {
    Serial.printf("[MQTT] rejected command: %s\n", cmd.c_str());
  }
}

static void ensureWifi()
{
  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - lastWifiTry < 5000 && lastWifiTry != 0) return;
  lastWifiTry = millis();
  Serial.println("[WiFi] connecting...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

static void ensureMqtt()
{
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (millis() - lastMqttTry < 3000 && lastMqttTry != 0) return;
  lastMqttTry = millis();

  String clientId = String("esp32-") + DEVICE_ID + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  bool ok;
  if (strlen(MQTT_USER) > 0)
    ok = mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASS, T_STATUS, 1, true, "offline");
  else
    ok = mqtt.connect(clientId.c_str(), nullptr, nullptr, T_STATUS, 1, true, "offline");

  if (ok) {
    Serial.println("[MQTT] connected");
    mqtt.publish(T_STATUS, "online", true);      // retained
    mqtt.subscribe(T_CMD, 1);
  } else {
    Serial.printf("[MQTT] failed, rc=%d\n", mqtt.state());
  }
}

static void handleStm32Line(const char *line)
{
  if (!mqtt.connected()) return;                  // drop while offline (STM32 keeps controlling)
  if (strstr(line, "\"type\":\"ack\"")) mqtt.publish(T_ACK, line);
  else                                  mqtt.publish(T_TELEMETRY, line);
}

static void readStm32()
{
  while (Serial2.available()) {
    char c = (char)Serial2.read();
    if (c == '\n') {
      lineBuf[lineLen] = '\0';
      if (lineLen > 0 && lineBuf[0] == '{') handleStm32Line(lineBuf);
      lineLen = 0;
    } else if (c != '\r') {
      if (lineLen < sizeof(lineBuf) - 1) lineBuf[lineLen++] = c;
      else lineLen = 0;                           // overflow: discard the line
    }
  }
}

void setup()
{
  Serial.begin(115200);
  Serial2.begin(STM32_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(15);
  ensureWifi();
}

void loop()
{
  ensureWifi();      // non-blocking reconnect logic
  ensureMqtt();
  mqtt.loop();
  readStm32();
}
