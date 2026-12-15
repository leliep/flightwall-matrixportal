#pragma once
#include "TemporaryPsram.hpp"
#include <nvs.h>
#include <esp_err.h>

// NVS occupancy only; profile payloads now live in verified filesystem slots.
namespace SettingsProfileNvs {
struct Snapshot {
  esp_err_t error = ESP_OK;
  nvs_stats_t entries = {};
};
inline Snapshot snapshot() {
  Snapshot result;
  result.error = nvs_get_stats(nullptr, &result.entries);
  return result;
}
inline void appendSnapshot(JsonObject out, const Snapshot &s) {
  out["error_code"] = s.error;
  out["error_name"] = esp_err_to_name(s.error);
  if (s.error == ESP_OK) {
    out["used_entries"] = s.entries.used_entries;
    out["free_entries"] = s.entries.free_entries;
    out["total_entries"] = s.entries.total_entries;
    out["namespace_count"] = s.entries.namespace_count;
  }
}
} // namespace SettingsProfileNvs
