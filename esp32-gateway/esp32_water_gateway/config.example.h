// Copy this file to config.h and fill in your values. config.h is git-ignored.
#pragma once

#define WIFI_SSID      "your-wifi-name"
#define WIFI_PASSWORD  "your-wifi-password"

#define MQTT_HOST      "192.168.1.10"   // PC / Raspberry Pi running Mosquitto
#define MQTT_PORT      1883
#define MQTT_USER      ""               // leave empty if the broker allows anonymous
#define MQTT_PASS      ""

#define DEVICE_ID      "ws01"           // used in topics: water/<DEVICE_ID>/...

// UART link to the STM32 (STM32 USART1 <-> ESP32 Serial2)
#define STM32_RX_PIN   16               // ESP32 RX2  <- STM32 TX
#define STM32_TX_PIN   17               // ESP32 TX2  -> STM32 RX
#define STM32_BAUD     115200
