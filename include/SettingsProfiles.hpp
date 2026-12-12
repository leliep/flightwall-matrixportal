#pragma once
#include "TemporaryPsram.hpp"

// Only explicitly listed operating controls are eligible. No network credentials,
// source URLs, lookup data or hardware identity can enter a settings profile.
class SettingsProfiles {
 public:
  static constexpr size_t Limit = 8;
  static constexpr size_t MaxBytes = 24576;
  SettingsProfiles() : data_(&temporaryJsonAllocator()) { data_.to<JsonArray>(); }
  static void fieldNames(JsonArray names);
  static bool fieldValue(const char *field, JsonVariantConst value);
  static bool validValues(JsonVariantConst values);
  static bool valid(JsonVariantConst profiles);
  bool assign(JsonVariantConst profiles);
  bool decode(const char *json, size_t bytes);
  bool change(const char *action, int index, const char *name, JsonVariantConst values);
  JsonArrayConst profiles() const { return data_.as<JsonArrayConst>(); }
  PsramBuffer encode() const;
  PsramBuffer encodeStorage() const;
  bool decodeStorage(const char *json, size_t bytes);
  void swap(SettingsProfiles &other) { using std::swap; swap(data_, other.data_); }
 private:
  JsonDocument data_;
};
PsramBuffer settingsProfilesUi(bool english);
const char *settingsProfilesEditorScript();
