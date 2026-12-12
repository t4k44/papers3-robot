#pragma once

// Copy to config.h and fill in. config.h is gitignored.
#define WIFI_SSID "your-ssid"
#define WIFI_PASSWORD "your-wifi-password"

// Device-side MQTT account (separate from the "muse" sender account).
// ACL example:
//   user papers3
//   topic read  papers3/cmd
//   topic write papers3/status
#define MQTT_HOST "mqtt.example.com"
#define MQTT_PORT 8883
#define MQTT_USER "papers3"
#define MQTT_PASSWORD "change-me"
