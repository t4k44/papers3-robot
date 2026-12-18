// papers3-robot: receive messages from ねこ via MQTT and show them on M5Paper S3.
//
// Subscribe: papers3/cmd    {"event":"test","face":"smile","text":"..."}
//            {"event":"boot_other"} boots the other OTA slot (Matcha Reader);
//            a 3-second touch long-press does the same.
// Publish:   papers3/status {"event":"online"|"offline"|"ack"|"touch"|"boot_other", ...}
#include <ArduinoJson.h>
#include <M5Unified.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <time.h>

#include "config.h"

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "dev"
#endif

namespace {

constexpr const char* kTopicCmd = "papers3/cmd";
constexpr const char* kTopicStatus = "papers3/status";

// ISRG Root X1 (Let's Encrypt root; broker chain cross-signs to this).
constexpr const char* kRootCa = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)EOF";

WiFiClientSecure tls_client;
PubSubClient mqtt(tls_client);
uint32_t last_reconnect_ms = 0;

// Current screen contents, so the battery icon can be refreshed by
// redrawing the same face/text when no notification has arrived.
String current_face = "normal";
String current_text = "papers3-robot";
String current_style = "neko";
int displayed_battery_level = -1;
bool displayed_charging = false;

void draw_battery() {
  auto& d = M5.Display;
  int32_t level = M5.Power.getBatteryLevel();
  if (level < 0) level = 0;
  if (level > 100) level = 100;
  const bool charging = M5.Power.isCharging();
  displayed_battery_level = level;
  displayed_charging = charging;

  constexpr int icon_w = 52;
  constexpr int icon_h = 24;
  const int x = d.width() - icon_w - 18;
  constexpr int y = 16;

  // Percentage, right-aligned just left of the icon.
  d.setFont(&fonts::efontJA_24);
  d.setTextDatum(textdatum_t::top_right);
  d.drawString(String(level) + "%", x - 8, y);
  if (charging) {
    // The bolt alone turned out too subtle to notice on e-paper.
    d.drawString("充電中", x - 78, y);
  }

  // Battery outline and terminal nub.
  d.drawRect(x, y, icon_w, icon_h, TFT_BLACK);
  d.fillRect(x + icon_w, y + 7, 4, 10, TFT_BLACK);

  // Remaining charge.
  const int fill_w = (icon_w - 4) * level / 100;
  if (fill_w > 0) {
    d.fillRect(x + 2, y + 2, fill_w, icon_h - 4, TFT_BLACK);
  }

  if (charging) {
    // Small lightning bolt; white over the filled part, black otherwise.
    const int cx = x + icon_w / 2;
    const uint16_t color = level > 45 ? TFT_WHITE : TFT_BLACK;
    d.fillTriangle(cx + 5, y + 2, cx - 8, y + 14, cx + 1, y + 14, color);
    d.fillTriangle(cx - 1, y + 10, cx + 8, y + 10, cx - 5, y + 22, color);
  }
}

void draw_formal_face(const String& face, int cx, int cy) {
  auto& d = M5.Display;
  // Neat side-parted hairline.
  for (int i = 0; i < 3; ++i) {
    d.drawLine(cx - 165, cy - 98 + i, cx + 165, cy - 98 + i, TFT_BLACK);
  }
  d.drawLine(cx - 70, cy - 98, cx - 35, cy - 72, TFT_BLACK);
  d.drawLine(cx - 68, cy - 98, cx - 33, cy - 72, TFT_BLACK);

  // Square glasses.
  d.drawRect(cx - 155, cy - 48, 105, 72, TFT_BLACK);
  d.drawRect(cx + 50, cy - 48, 105, 72, TFT_BLACK);
  d.drawLine(cx - 50, cy - 25, cx + 50, cy - 25, TFT_BLACK);
  d.drawLine(cx - 155, cy - 30, cx - 190, cy - 42, TFT_BLACK);
  d.drawLine(cx + 155, cy - 30, cx + 190, cy - 42, TFT_BLACK);

  // Straight brows; angled inward when sad.
  if (face == "sad" || face == "angry") {
    for (int i = 0; i < 4; ++i) {
      d.drawLine(cx - 138, cy - 62 + i, cx - 72, cy - 48 + i, TFT_BLACK);
      d.drawLine(cx + 72, cy - 48 + i, cx + 138, cy - 62 + i, TFT_BLACK);
    }
  } else {
    d.fillRect(cx - 138, cy - 62, 70, 7, TFT_BLACK);
    d.fillRect(cx + 68, cy - 62, 70, 7, TFT_BLACK);
  }

  // Small, upright eyes (closed lines when sleeping).
  if (face == "sleep") {
    d.fillRect(cx - 128, cy - 4, 52, 5, TFT_BLACK);
    d.fillRect(cx + 76, cy - 4, 52, 5, TFT_BLACK);
  } else if (face == "wink") {
    d.fillRect(cx - 128, cy - 4, 52, 5, TFT_BLACK);
    d.fillRect(cx + 95, cy - 16, 15, 30, TFT_BLACK);
  } else if (face == "smug" || face == "nihil") {
    d.fillRect(cx - 110, cy - 2, 15, 16, TFT_BLACK);
    d.fillRect(cx + 95, cy - 2, 15, 16, TFT_BLACK);
    d.fillRect(cx - 132, cy - 10, 58, 5, TFT_BLACK);
    d.fillRect(cx + 74, cy - 10, 58, 5, TFT_BLACK);
  } else {
    d.fillRect(cx - 110, cy - 16, 15, 30, TFT_BLACK);
    d.fillRect(cx + 95, cy - 16, 15, 30, TFT_BLACK);
  }

  // Nose and restrained mouth.
  d.drawLine(cx, cy + 22, cx - 6, cy + 52, TFT_BLACK);
  d.drawLine(cx - 6, cy + 52, cx + 8, cy + 52, TFT_BLACK);
  if (face == "smile" || face == "wink" || face == "love") {
    d.drawArc(cx, cy + 58, 46, 41, 25, 155, TFT_BLACK);
  } else if (face == "sad" || face == "angry") {
    d.drawArc(cx, cy + 112, 46, 41, 205, 335, TFT_BLACK);
  } else if (face == "smug" || face == "nihil") {
    d.drawArc(cx + 14, cy + 62, 42, 37, 20, 120, TFT_BLACK);
  } else if (face == "surprised") {
    d.drawCircle(cx, cy + 88, 18, TFT_BLACK);
    d.drawCircle(cx, cy + 88, 14, TFT_BLACK);
  } else {
    d.fillRect(cx - 38, cy + 84, 76, 5, TFT_BLACK);
  }

  // Necktie.
  d.fillRect(cx - 13, cy + 122, 26, 18, TFT_BLACK);
  d.fillTriangle(cx - 20, cy + 140, cx + 20, cy + 140, cx, cy + 172,
                 TFT_BLACK);
}

void draw_face(const String& face, const String& text,
               const String& style = "neko") {
  current_face = face;
  current_text = text;
  current_style = style;
  auto& d = M5.Display;
  d.setEpdMode(epd_mode_t::epd_text);
  d.fillScreen(TFT_WHITE);
  d.setTextColor(TFT_BLACK, TFT_WHITE);
  draw_battery();

  const int cx = d.width() / 2;
  const int cy = d.height() / 2 - 60;
  if (style == "claude" || style == "formal") {
    draw_formal_face(face, cx, cy);
  } else {
    // Eyes
    if (face == "sleep") {
      d.drawLine(cx - 140, cy, cx - 60, cy, TFT_BLACK);
      d.drawLine(cx + 60, cy, cx + 140, cy, TFT_BLACK);
    } else if (face == "wink") {
      d.drawArc(cx - 100, cy + 12, 38, 32, 200, 340, TFT_BLACK);
      d.fillCircle(cx + 100, cy, 18, TFT_BLACK);
    } else if (face == "smug" || face == "nihil") {
      // Half-lidded eyes and raised brows: the nihilist look.
      d.fillCircle(cx - 100, cy + 8, 18, TFT_BLACK);
      d.fillCircle(cx + 100, cy + 8, 18, TFT_BLACK);
      d.fillRect(cx - 142, cy - 42, 84, 42, TFT_WHITE);
      d.fillRect(cx + 58, cy - 42, 84, 42, TFT_WHITE);
      for (int i = 0; i < 5; ++i) {
        d.drawLine(cx - 140, cy - 2 + i, cx - 60, cy - 12 + i, TFT_BLACK);
        d.drawLine(cx + 60, cy - 12 + i, cx + 140, cy - 2 + i, TFT_BLACK);
        d.drawLine(cx - 138, cy - 58 + i, cx - 66, cy - 70 + i, TFT_BLACK);
        d.drawLine(cx + 66, cy - 52 + i, cx + 138, cy - 58 + i, TFT_BLACK);
      }
    } else if (face == "surprised") {
      d.fillCircle(cx - 100, cy, 27, TFT_BLACK);
      d.fillCircle(cx + 100, cy, 27, TFT_BLACK);
      d.fillCircle(cx - 91, cy - 9, 8, TFT_WHITE);
      d.fillCircle(cx + 109, cy - 9, 8, TFT_WHITE);
    } else if (face == "thinking") {
      d.fillCircle(cx - 72, cy - 8, 16, TFT_BLACK);
      d.fillCircle(cx + 128, cy - 8, 16, TFT_BLACK);
      for (int i = 0; i < 5; ++i) {
        d.drawLine(cx - 140, cy - 52 + i, cx - 66, cy - 62 + i, TFT_BLACK);
        d.drawLine(cx + 66, cy - 66 + i, cx + 140, cy - 48 + i, TFT_BLACK);
      }
    } else if (face == "angry") {
      d.fillCircle(cx - 100, cy + 10, 16, TFT_BLACK);
      d.fillCircle(cx + 100, cy + 10, 16, TFT_BLACK);
      for (int i = 0; i < 6; ++i) {
        d.drawLine(cx - 142, cy - 62 + i, cx - 62, cy - 24 + i, TFT_BLACK);
        d.drawLine(cx + 62, cy - 24 + i, cx + 142, cy - 62 + i, TFT_BLACK);
      }
    } else if (face == "love") {
      for (const int ex : {cx - 100, cx + 100}) {
        d.fillCircle(ex - 17, cy - 10, 19, TFT_BLACK);
        d.fillCircle(ex + 17, cy - 10, 19, TFT_BLACK);
        d.fillTriangle(ex - 34, cy, ex + 34, cy, ex, cy + 42, TFT_BLACK);
      }
    } else {
      d.fillCircle(cx - 100, cy, 18, TFT_BLACK);
      d.fillCircle(cx + 100, cy, 18, TFT_BLACK);
    }
    // Mouth
    if (face == "smile" || face == "wink" || face == "love") {
      d.drawArc(cx, cy + 40, 70, 64, 20, 160, TFT_BLACK);
    } else if (face == "sad" || face == "angry") {
      d.drawArc(cx, cy + 130, 70, 64, 200, 340, TFT_BLACK);
    } else if (face == "smug" || face == "nihil") {
      // Asymmetric smirk. (No drawLine extension: its thickness differs
      // from drawArc, which made the joint look unnatural.)
      d.drawArc(cx + 22, cy + 52, 58, 52, 15, 125, TFT_BLACK);
    } else if (face == "surprised") {
      d.drawCircle(cx, cy + 88, 27, TFT_BLACK);
      d.drawCircle(cx, cy + 88, 22, TFT_BLACK);
    } else if (face == "thinking") {
      d.drawLine(cx - 42, cy + 94, cx + 38, cy + 78, TFT_BLACK);
      d.drawLine(cx - 42, cy + 99, cx + 38, cy + 83, TFT_BLACK);
    } else {
      d.drawLine(cx - 40, cy + 90, cx + 40, cy + 90, TFT_BLACK);
    }
  }

  if (!text.isEmpty()) {
    d.setFont(&fonts::lgfxJapanGothicP_40);
    d.setTextDatum(textdatum_t::top_center);
    // Wrap by display width, splitting on UTF-8 codepoint boundaries.
    const int max_w = d.width() - 40;
    const int line_h = 48;
    int y = cy + 180;
    String line;
    for (size_t i = 0; i < text.length();) {
      size_t len = 1;
      const uint8_t c = static_cast<uint8_t>(text[i]);
      if ((c & 0xE0) == 0xC0) len = 2;
      else if ((c & 0xF0) == 0xE0) len = 3;
      else if ((c & 0xF8) == 0xF0) len = 4;
      const String ch = text.substring(i, i + len);
      if (!line.isEmpty() && d.textWidth(line + ch) > max_w) {
        d.drawString(line, cx, y);
        y += line_h;
        line = "";
      }
      if (ch != "\n") line += ch;
      if (ch == "\n") {
        d.drawString(line, cx, y);
        y += line_h;
        line = "";
      }
      i += len;
    }
    if (!line.isEmpty()) d.drawString(line, cx, y);
  }
  d.display();
}

bool publish_status(const char* event, bool retained = false,
                    int32_t battery = -1, bool charging = false,
                    bool delayed = false) {
  JsonDocument doc;
  doc["event"] = event;
  doc["version"] = FIRMWARE_VERSION;
  // A queued event keeps the level/state from when it happened, so a
  // battery_low resent after charging started does not arrive as e.g.
  // "79%, charging". Such resends carry "delayed": true.
  doc["battery"] = battery >= 0 ? battery : M5.Power.getBatteryLevel();
  doc["charging"] = battery >= 0 ? charging : M5.Power.isCharging();
  if (delayed) doc["delayed"] = true;
  String out;
  serializeJson(doc, out);
  const bool ok = mqtt.connected() &&
                  mqtt.publish(kTopicStatus, out.c_str(), retained);
  Serial.printf("mqtt: publish %s %s -> %s\n", kTopicStatus, out.c_str(),
                ok ? "sent" : "failed");
  return ok;
}

// Battery events that must not be lost when MQTT is down at the moment
// they fire (e.g. a flaky network in the morning): queue them with a
// snapshot of the level/state and resend on reconnect. PubSubClient
// publishes QoS0 only, so this covers "not connected", not a publish
// that TCP accepts and then drops.
struct PendingStatus {
  const char* event;
  int32_t battery;
  bool charging;
};
PendingStatus pending_status[4];
size_t pending_status_count = 0;

void queue_status(const char* event, int32_t battery, bool charging) {
  if (publish_status(event, false, battery, charging)) return;
  if (pending_status_count < sizeof(pending_status) / sizeof(pending_status[0])) {
    pending_status[pending_status_count++] = {event, battery, charging};
    Serial.printf("mqtt: queued %s (%u pending)\n", event,
                  static_cast<unsigned>(pending_status_count));
  } else {
    Serial.printf("mqtt: pending queue full, dropped %s\n", event);
  }
}

void flush_pending_status() {
  while (pending_status_count > 0 && mqtt.connected()) {
    const PendingStatus head = pending_status[0];
    if (!publish_status(head.event, false, head.battery, head.charging,
                        /*delayed=*/true)) {
      return;
    }
    for (size_t i = 1; i < pending_status_count; ++i) {
      pending_status[i - 1] = pending_status[i];
    }
    --pending_status_count;
  }
}

// Periodic battery watch, independent of notifications:
// - redraw the current screen when the level/charging state changes, so
//   the icon never goes stale on the e-paper;
// - below 10% (not charging): sleep face + charge request, repeated at
//   most every 30 minutes;
// - reaching 100% while charging: charge-complete message, once until
//   the level drops to 97% or below.
void check_battery() {
  static uint32_t last_check_ms = 0;
  static bool low_announced = false;
  static bool low_alert_showing = false;
  static uint32_t last_low_alert_ms = 0;
  static bool full_announced = false;
  static uint32_t last_level_redraw_ms = 0;
  const uint32_t now = millis();
  // Poll every second so plugging/unplugging USB flips the charging icon
  // (and the 「充電して〜」 -> 「充電中だよ〜」 switch) right away. Level-only
  // redraws stay throttled below, since the estimate jitters by +-1%.
  if (last_check_ms != 0 && now - last_check_ms < 1000) return;
  last_check_ms = now;

  int32_t level = M5.Power.getBatteryLevel();
  if (level < 0) level = 0;
  if (level > 100) level = 100;
  const bool charging = M5.Power.isCharging();

  if (level >= 12 || charging) low_announced = false;
  if (level <= 97) full_announced = false;

  // The low-battery alert replaces the current face/text, so without this
  // the icon refresh below would keep redrawing 「充電して〜」 forever.
  if (charging && low_alert_showing && current_text == "充電して〜") {
    low_alert_showing = false;
    draw_face("smile", "充電中だよ〜");
    queue_status("charging_started", level, charging);
    return;
  }

  if (level < 10 && !charging &&
      (!low_announced || now - last_low_alert_ms > 30 * 60 * 1000)) {
    low_announced = true;
    low_alert_showing = true;
    last_low_alert_ms = now;
    draw_face("sleep", "充電して〜");
    M5.Speaker.tone(660, 150);
    delay(180);
    M5.Speaker.tone(440, 250);
    queue_status("battery_low", level, charging);
    return;
  }

  if (level >= 100 && charging && !full_announced) {
    full_announced = true;
    draw_face("love", "充電完了だよ〜");
    M5.Speaker.tone(880, 120);
    delay(150);
    M5.Speaker.tone(1320, 180);
    queue_status("charge_full", level, charging);
    return;
  }

  if (charging != displayed_charging ||
      (level != displayed_battery_level &&
       now - last_level_redraw_ms >= 30000)) {
    last_level_redraw_ms = now;
    draw_face(current_face, current_text, current_style);
  }
}

// Dual boot: Matcha Reader lives in the other OTA slot (same partitions.csv).
// Point the bootloader at it and restart; switching back is Matcha's SD-card
// firmware update picking this firmware's bin again.
void boot_other_partition() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  if (!next || next == running) {
    Serial.println("boot_other: no other OTA partition");
    publish_status("boot_other_failed");
    return;
  }
  Serial.printf("boot_other: %s -> %s\n", running ? running->label : "?",
                next->label);
  if (esp_ota_set_boot_partition(next) != ESP_OK) {
    Serial.println("boot_other: set_boot_partition failed");
    publish_status("boot_other_failed");
    return;
  }
  publish_status("boot_other");
  draw_face("sleep", "Matcha Readerへ切り替え中…");
  delay(500);
  ESP.restart();
}

void on_message(char* topic, byte* payload, unsigned int length) {
  Serial.printf("mqtt: rx topic=%s len=%u\n", topic, length);
  if (String(topic) != kTopicCmd) return;
  JsonDocument doc;
  if (deserializeJson(doc, payload, length)) {
    Serial.println("bad json");
    return;
  }
  const String event = doc["event"] | "";
  if (event == "boot_other" || event == "boot_matcha") {
    boot_other_partition();
    return;
  }
  const String face = doc["face"] | "normal";
  const String style = doc["style"] | "neko";
  const String text = doc["text"] | "";
  Serial.printf("cmd style=%s face=%s text=%s\n", style.c_str(), face.c_str(),
                text.c_str());
  draw_face(face, text, style);
  M5.Speaker.tone(880, 120);
  delay(150);
  M5.Speaker.tone(1320, 180);
  publish_status("ack");
}

bool connect_wifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  Serial.printf("wifi: connecting to %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; ++i) delay(500);
  if (WiFi.status() != WL_CONNECTED) return false;
  Serial.printf("wifi: %s\n", WiFi.localIP().toString().c_str());
  // TLS certificate verification needs a sane clock.
  configTime(9 * 3600, 0, "pool.ntp.org", "time.google.com");
  struct tm tm {};
  for (int i = 0; i < 20 && !getLocalTime(&tm, 500); ++i) {
  }
  // Modem sleep between beacons; the MQTT connection stays up.
  WiFi.setSleep(true);
  return true;
}

bool connect_mqtt() {
  if (mqtt.connected()) return true;
  Serial.println("mqtt: connecting");
  // Last will: retained offline notice.
  if (!mqtt.connect("papers3-robot", MQTT_USER, MQTT_PASSWORD,
                    kTopicStatus, 1, true, "{\"event\":\"offline\"}")) {
    Serial.printf("mqtt: failed rc=%d\n", mqtt.state());
    return false;
  }
  const bool sub_ok = mqtt.subscribe(kTopicCmd, 1);
  Serial.printf("mqtt: subscribe %s -> %s\n", kTopicCmd, sub_ok ? "sent" : "failed");
  publish_status("online", true);
  flush_pending_status();
  Serial.println("mqtt: connected");
  return true;
}

}  // namespace

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  setCpuFrequencyMhz(80);
  M5.Speaker.setVolume(220);
  Serial.begin(115200);
  M5.Display.setRotation(3);  // landscape 960x540, flipped 180 degrees
  draw_face("normal", "papers3-robot");

  tls_client.setCACert(kRootCa);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(on_message);
  mqtt.setBufferSize(1024);
  mqtt.setKeepAlive(60);
}

void loop() {
  M5.update();
  if (connect_wifi() && !mqtt.connected() &&
      millis() - last_reconnect_ms > 5000) {
    last_reconnect_ms = millis();
    connect_mqtt();
  }
  mqtt.loop();
  check_battery();

  // Short tap: touch event. Long press (3s): boot the other OTA slot
  // (Matcha Reader), so switching needs neither MQTT nor a cable.
  static uint32_t touch_since_ms = 0;
  if (M5.Touch.getCount() > 0 && M5.Touch.getDetail().isPressed()) {
    if (touch_since_ms == 0) {
      touch_since_ms = millis();
      publish_status("touch");
      M5.Speaker.tone(660, 80);
    } else if (millis() - touch_since_ms > 3000) {
      touch_since_ms = 0;
      boot_other_partition();
    }
  } else {
    touch_since_ms = 0;
  }
  delay(50);
}
