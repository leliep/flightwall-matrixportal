#pragma once
#include "SettingsProfiles.hpp"

// Same existing FFat/LittleFS volume as lookups, separate files, no formatting.
// Two self-contained records; no active-file pointer or profile payload in NVS.
namespace SettingsProfileStorage {
bool load(SettingsProfiles &profiles);
bool save(const SettingsProfiles &profiles, bool restore = false);
void appendDiagnostic(JsonObject out);
void failureText(bool english, char *out, size_t capacity);
}
