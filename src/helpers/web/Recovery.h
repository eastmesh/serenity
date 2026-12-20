#pragma once
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <cstring>

// Only offer a slot recorded while actually running this board's firmware.
// esp_ota_set_boot_partition validates the full image before it selects it.
namespace recovery {
struct Record {
  char build[96];
  uint8_t elf[32];
};
inline void remember() {
  esp_app_desc_t app;
  Preferences nvs;
  if (esp_ota_get_partition_description(esp_ota_get_running_partition(), &app) != ESP_OK ||
      !nvs.begin("serenity", false)) return;
  Record record = {SERENITY_BUILD, {}};
  memcpy(record.elf, app.app_elf_sha256, sizeof(record.elf));
  nvs.putBytes("previous", &record, sizeof(record));
  nvs.end();
}
inline const esp_partition_t* previous() {
  Preferences nvs;
  Record record = {};
  if (!nvs.begin("serenity", true)) return nullptr;
  size_t len = nvs.getBytes("previous", &record, sizeof(record));
  nvs.end();
  auto slot = esp_ota_get_next_update_partition(nullptr);
  esp_app_desc_t app;
  if (len != sizeof(record) || strncmp(record.build, SERENITY_BUILD, sizeof(record.build)) ||
      !slot || esp_ota_get_partition_description(slot, &app) != ESP_OK ||
      memcmp(record.elf, app.app_elf_sha256, sizeof(record.elf))) return nullptr;
  return slot;
}
}
