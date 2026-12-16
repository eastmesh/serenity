#include "TDeckBoot.h"

#include <Arduino.h>
#include <esp_system.h>

namespace TDeckBoot {
namespace {

// Keep the last checkpoint across warm resets, even if USB never enumerated.
// Store text rather than a pointer into a possibly different firmware image.
constexpr uint32_t kMagic = 0x54444231;
RTC_NOINIT_ATTR struct {
  uint32_t magic;
  char stage[48];
} previous;

char trace[2048];
size_t used = 0;
bool replayed = false;
uint32_t lastPoll = 0;

const char* resetName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
  }
}

void logLine(const char* text) {
  char line[160];
  snprintf(line, sizeof(line), "[TDECK +%lu ms] %s\r\n", millis(), text);
  const size_t len = strlen(line);
  if (used + len < sizeof(trace)) {
    memcpy(trace + used, line, len + 1);
    used += len;
  }
  Serial.print(line);
}

}  // namespace

void begin() {
  const esp_reset_reason_t reason = esp_reset_reason();
  char info[120];
  snprintf(info, sizeof(info), "Serenity boot %s %s reset=%s (%d)", __DATE__, __TIME__, resetName(reason), (int)reason);
  logLine(info);
  if (reason != ESP_RST_POWERON && previous.magic == kMagic) {
    snprintf(info, sizeof(info), "previous boot last stage: %.47s", previous.stage);
    logLine(info);
  }
  snprintf(info, sizeof(info), "flash=%u PSRAM=%u free heap=%u bytes",
           ESP.getFlashChipSize(), ESP.getPsramSize(), ESP.getFreeHeap());
  logLine(info);
  mark("board and I2C init");
}

void mark(const char* stage) {
  previous.magic = 0;
  strlcpy(previous.stage, stage, sizeof(previous.stage));
  previous.magic = kMagic;
  logLine(stage);
}

void poll() {
  // Give the host time to open the USB monitor. Never wait for USB to boot.
  if (replayed) return;
  const uint32_t now = millis();
  if (now < 10000 || now - lastPoll < 500) return;
  lastPoll = now;
  if (!Serial) return;
  replayed = true;
  Serial.println("[TDECK] boot log replay");
  Serial.print(trace);
  Serial.println("[TDECK] end boot log");
}

}  // namespace TDeckBoot
