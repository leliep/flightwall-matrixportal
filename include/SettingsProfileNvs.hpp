#pragma once
#include "TemporaryPsram.hpp"
#include <nvs.h>
#include <esp_err.h>
#include <cstdio>

// Diagnostics contain sizes/error codes only, never profile values or secrets.
// Retained in RAM until the next profile write or reboot; no diagnostic flash writes.
namespace SettingsProfileNvs {
struct Snapshot {
  esp_err_t error = ESP_OK;
  nvs_stats_t entries = {};
};
struct Diagnostic {
  bool attempted = false;
  const char *step = "not_attempted";
  esp_err_t error = ESP_OK;
  size_t requestedBytes = 0, previousBytes = 0;
  bool previousReadAttempted = false;
  esp_err_t previousReadError = ESP_OK;
  Snapshot before, after;
};
inline Snapshot snapshot() {
  Snapshot result;
  result.error = nvs_get_stats(nullptr, &result.entries);
  return result;
}
// Caller holds the existing preferences mutex. A separate handle exposes the
// original ESP-IDF errors that Preferences::putBytes otherwise reduces to zero.
// Same namespace/key/encoding as before: no migration, erase or fallback writes.
inline Diagnostic write(const void *bytes, size_t length) {
  Diagnostic d;
  d.attempted = true; d.requestedBytes = length; d.before = snapshot();
  nvs_handle_t handle = 0;
  d.step = "nvs_open";
  d.error = nvs_open("flightwall", NVS_READWRITE, &handle);
  if (d.error == ESP_OK) {
    d.step = "nvs_get_blob_size";
    d.previousReadAttempted = true;
    d.previousReadError = nvs_get_blob(handle, "setProfiles", nullptr, &d.previousBytes);
    d.error = d.previousReadError == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : d.previousReadError;
    if (d.error == ESP_OK) {
      d.step = "nvs_set_blob";
      d.error = nvs_set_blob(handle, "setProfiles", bytes, length);
      if (d.error == ESP_OK) {
        d.step = "nvs_commit";
        d.error = nvs_commit(handle);
      }
    }
    nvs_close(handle);
  }
  if (d.error == ESP_OK) d.step = "complete";
  d.after = snapshot();
  return d;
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
inline void appendDiagnostic(JsonObject out, const Diagnostic &d) {
  out["partition"] = "nvs"; out["namespace"] = "flightwall"; out["key"] = "setProfiles";
  appendSnapshot(out["current"].to<JsonObject>(), snapshot());
  JsonObject last = out["last_write"].to<JsonObject>();
  last["attempted"] = d.attempted;
  if (!d.attempted) return;
  last["step"] = d.step;
  last["error_code"] = d.error;
  last["error_name"] = esp_err_to_name(d.error);
  last["requested_bytes"] = d.requestedBytes;
  last["previous_read_attempted"] = d.previousReadAttempted;
  if (d.previousReadAttempted) {
    last["previous_read_error_code"] = d.previousReadError;
    last["previous_read_error_name"] = esp_err_to_name(d.previousReadError);
    if (d.previousReadError == ESP_OK || d.previousReadError == ESP_ERR_NVS_NOT_FOUND)
      last["previous_bytes"] = d.previousBytes;
  }
  appendSnapshot(last["before"].to<JsonObject>(), d.before);
  appendSnapshot(last["after"].to<JsonObject>(), d.after);
}
inline void failureText(const Diagnostic &d, bool english, char *out, size_t capacity) {
  char stats[200], previous[24];
  if (d.previousReadAttempted && (d.previousReadError == ESP_OK || d.previousReadError == ESP_ERR_NVS_NOT_FOUND))
    std::snprintf(previous, sizeof(previous), "%u", unsigned(d.previousBytes));
  else
    std::snprintf(previous, sizeof(previous), "%s", english ? "unknown" : "unbekannt");
  if (d.after.error == ESP_OK)
    std::snprintf(stats, sizeof(stats), "NVS entries used/free/total: %u/%u/%u; namespaces: %u.",
        unsigned(d.after.entries.used_entries), unsigned(d.after.entries.free_entries),
        unsigned(d.after.entries.total_entries), unsigned(d.after.entries.namespace_count));
  else
    std::snprintf(stats, sizeof(stats), "nvs_get_stats: %s (%d).", esp_err_to_name(d.after.error), int(d.after.error));
  std::snprintf(out, capacity, "%s NVS %s: %s (0x%X / %d). flightwall/setProfiles; bytes previous/requested: %s/%u. %s",
      english ? "Profile write failed; active profiles retained." : "Profil konnte nicht gespeichert werden; aktive Profile bleiben erhalten.",
      d.step, esp_err_to_name(d.error), unsigned(d.error), int(d.error),
      previous, unsigned(d.requestedBytes), stats);
}
} // namespace SettingsProfileNvs
