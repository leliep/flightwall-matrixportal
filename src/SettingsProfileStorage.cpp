#include "SettingsProfileStorage.hpp"
#include "SettingsProfileNvs.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#if FLIGHTWALL_HAS_MATRIX
#include <FFat.h>
#define PROFILE_FS FFat
#else
#include <LittleFS.h>
#define PROFILE_FS LittleFS
#endif

namespace SettingsProfileStorage {
namespace {
constexpr const char *paths[] = {"/flightwall-profiles-0.bin", "/flightwall-profiles-1.bin"};
constexpr uint32_t recordMagic = 0x46575031, commitMagic = 0x46574331;
struct Header {
  uint32_t magic, version;
  uint64_t generation;
  uint32_t size, crc, headerCrc, reserved;
};
struct Footer { uint32_t magic, headerCrc, dataCrc, crc; };
static_assert(sizeof(Header) == 32 && sizeof(Footer) == 16, "Stable profile record layout");
struct Volume {
  bool opened;
  Volume() : opened(PROFILE_FS.begin(false,
#if FLIGHTWALL_HAS_MATRIX
      "/ffat",
#else
      "/littlefs",
#endif
      1)) {} // Single file at a time; never auto-format or initialize the volume.
  void close() { if (opened) { PROFILE_FS.end(); opened = false; } }
  ~Volume() { close(); }
};
enum class Scan { Missing, Loaded, Corrupt };
int activeSlot = -1;
uint64_t generation = 0;
bool ready = false, legacyFallback = false, migrationPending = false;
bool cleanupAttempted = false, legacyAbsent = false, lastWriteOk = false;
esp_err_t legacyError = ESP_OK, cleanupError = ESP_OK;
const char *legacyStep = "not_attempted", *cleanupStep = "not_attempted", *step = "not_attempted";
size_t storedBytes = 0, requestedBytes = 0;
SettingsProfileNvs::Snapshot cleanupBefore, cleanupAfter;

uint32_t checksum(const void *bytes, size_t length) {
  uint32_t crc = ~0U;
  const auto *p = static_cast<const uint8_t*>(bytes);
  while (length--) {
    crc ^= *p++;
    for (unsigned bit = 0; bit < 8; ++bit)
      crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
  }
  return ~crc;
}
bool readRecord(int slot, Header &h, SettingsProfiles &profiles) {
  File file = PROFILE_FS.open(paths[slot], FILE_READ);
  if (!file || file.readBytes(reinterpret_cast<char*>(&h), sizeof(h)) != sizeof(h) ||
      h.magic != recordMagic || h.version != 1 || !h.generation || h.reserved ||
      !h.size || h.size > 8192 || h.headerCrc != checksum(&h, 24) ||
      file.size() != sizeof(h) + h.size + sizeof(Footer)) return false;
  PsramBuffer bytes;
  if (!bytes.reserve(h.size) || file.readBytes(bytes.data(), h.size) != h.size) return false;
  Footer footer{};
  if (file.readBytes(reinterpret_cast<char*>(&footer), sizeof(footer)) != sizeof(footer)) return false;
  file.close();
  return footer.magic == commitMagic && footer.headerCrc == h.headerCrc &&
      footer.dataCrc == h.crc && footer.crc == checksum(&footer, 12) &&
      checksum(bytes.c_str(), h.size) == h.crc && profiles.decodeStorage(bytes.c_str(), h.size);
}
Scan scan(SettingsProfiles *out) {
  activeSlot = -1; generation = 0; storedBytes = 0;
  Header h[2]{};
  SettingsProfiles a, b;
  const bool present = PROFILE_FS.exists(paths[0]) || PROFILE_FS.exists(paths[1]);
  const bool valid0 = readRecord(0, h[0], a), valid1 = readRecord(1, h[1], b);
  if (valid0 && valid1 && h[0].generation == h[1].generation && h[0].crc != h[1].crc)
    return Scan::Corrupt; // Conflicting records must not be silently selected.
  if (valid0 || valid1) {
    activeSlot = valid1 && (!valid0 || h[1].generation > h[0].generation) ? 1 : 0;
    generation = h[activeSlot].generation; storedBytes = h[activeSlot].size;
    if (out) out->swap(activeSlot ? b : a);
    return Scan::Loaded;
  }
  return present ? Scan::Corrupt : Scan::Missing;
}
// Returns 1 for valid legacy data, 0 for absent, -1 for unreadable/invalid.
int readLegacy(SettingsProfiles &profiles) {
  nvs_handle_t handle = 0;
  legacyStep = "nvs_open_readonly";
  legacyError = nvs_open("flightwall", NVS_READONLY, &handle);
  if (legacyError == ESP_ERR_NVS_NOT_FOUND) return 0;
  if (legacyError != ESP_OK) return -1;
  legacyStep = "nvs_get_blob_size";
  size_t size = 0;
  legacyError = nvs_get_blob(handle, "setProfiles", nullptr, &size);
  if (legacyError == ESP_ERR_NVS_NOT_FOUND) { nvs_close(handle); return 0; }
  if (legacyError == ESP_OK && (!size || size > 8192)) legacyError = ESP_ERR_INVALID_SIZE;
  PsramBuffer bytes;
  if (legacyError == ESP_OK && !bytes.reserve(size)) legacyError = ESP_ERR_NO_MEM;
  if (legacyError == ESP_OK) {
    legacyStep = "nvs_get_blob";
    size_t read = size;
    legacyError = nvs_get_blob(handle, "setProfiles", bytes.data(), &read);
    if (legacyError == ESP_OK && (read != size || !profiles.decodeStorage(bytes.c_str(), size))) {
      legacyStep = "legacy_decode"; legacyError = ESP_FAIL;
    }
  }
  nvs_close(handle);
  if (legacyError != ESP_OK) return -1;
  legacyStep = "complete";
  return 1;
}
// Only after a complete filesystem record has survived unmount/remount/readback.
// Failure to remove the obsolete key does not invalidate the new profile record.
void cleanupLegacy() {
  if (legacyAbsent) return;
  cleanupAttempted = true; cleanupBefore = SettingsProfileNvs::snapshot();
  nvs_handle_t handle = 0;
  cleanupStep = "nvs_open";
  cleanupError = nvs_open("flightwall", NVS_READWRITE, &handle);
  if (cleanupError == ESP_OK) {
    cleanupStep = "nvs_erase_key";
    cleanupError = nvs_erase_key(handle, "setProfiles");
    if (cleanupError == ESP_ERR_NVS_NOT_FOUND) cleanupError = ESP_OK;
    else if (cleanupError == ESP_OK) { cleanupStep = "nvs_commit"; cleanupError = nvs_commit(handle); }
    nvs_close(handle);
  }
  if (cleanupError == ESP_OK) { legacyAbsent = true; cleanupStep = "complete"; }
  cleanupAfter = SettingsProfileNvs::snapshot();
}
}

bool save(const SettingsProfiles &profiles, bool restore) {
  lastWriteOk = false;
  const PsramBuffer bytes = profiles.encodeStorage();
  requestedBytes = bytes.length();
  step = "encode";
  if (bytes.failed() || !bytes.length()) return false;
  Volume volume;
  ready = volume.opened; step = "mount";
  if (!ready) return false;
  const Scan state = scan(nullptr);
  step = "read_slots";
  if (state == Scan::Corrupt && !restore) return false;
  step = "generation_limit";
  if (generation == std::numeric_limits<uint64_t>::max()) return false;
  const int target = activeSlot >= 0 ? 1 - activeSlot : (PROFILE_FS.exists(paths[0]) ? 1 : 0);
  Header h{recordMagic, 1, generation + 1, static_cast<uint32_t>(bytes.length()), checksum(bytes.c_str(), bytes.length()), 0, 0};
  h.headerCrc = checksum(&h, 24);
  step = "write_data";
  File file = PROFILE_FS.open(paths[target], FILE_WRITE);
  if (!file) return false;
  bool written = file.write(reinterpret_cast<const uint8_t*>(&h), sizeof(h)) == sizeof(h) &&
      file.write(reinterpret_cast<const uint8_t*>(bytes.c_str()), bytes.length()) == bytes.length();
  file.flush(); file.close();
  if (!written) return false;
  // Verify all data before adding the commit footer. A cut/short write before
  // the footer leaves an incomplete candidate and the prior slot authoritative.
  step = "verify_data";
  file = PROFILE_FS.open(paths[target], FILE_READ);
  if (!file || file.size() != sizeof(h) + bytes.length()) return false;
  Header read{};
  if (file.readBytes(reinterpret_cast<char*>(&read), sizeof(read)) != sizeof(read) || std::memcmp(&read, &h, sizeof(h))) return false;
  char chunk[256];
  for (size_t offset = 0; offset < bytes.length();) {
    const size_t count = std::min(sizeof(chunk), bytes.length() - offset);
    if (file.readBytes(chunk, count) != count || std::memcmp(chunk, bytes.c_str() + offset, count)) return false;
    offset += count;
  }
  file.close();
  Footer footer{commitMagic, h.headerCrc, h.crc, 0}; footer.crc = checksum(&footer, 12);
  step = "commit_footer";
  file = PROFILE_FS.open(paths[target], FILE_APPEND);
  if (!file) return false;
  written = file.write(reinterpret_cast<const uint8_t*>(&footer), sizeof(footer)) == sizeof(footer);
  file.flush(); file.close(); volume.close();
  if (!written) return false;
  step = "verify_committed";
  Volume verify;
  if (!verify.opened) return false;
  Header committed{}; SettingsProfiles checked;
  if (!readRecord(target, committed, checked) || std::memcmp(&committed, &h, sizeof(h))) return false;
  const PsramBuffer check = checked.encodeStorage();
  if (check.failed() || check.length() != bytes.length() || std::memcmp(check.c_str(), bytes.c_str(), bytes.length())) return false;
  verify.close();
  activeSlot = target; generation = h.generation; storedBytes = h.size;
  legacyFallback = false; migrationPending = false; lastWriteOk = true; step = "complete";
  cleanupLegacy();
  return true;
}

bool load(SettingsProfiles &profiles) {
  activeSlot = -1; generation = 0; storedBytes = 0;
  legacyAbsent = false; legacyFallback = false; migrationPending = false;
  cleanupAttempted = false; cleanupError = ESP_OK; cleanupStep = "not_attempted";
  legacyError = ESP_OK; legacyStep = "not_attempted"; requestedBytes = 0; lastWriteOk = false;
  Scan state = Scan::Missing;
  {
    Volume volume;
    ready = volume.opened;
    if (ready) state = scan(&profiles);
  }
  if (ready && state == Scan::Loaded) {
    step = "complete"; cleanupLegacy(); return true;
  }
  SettingsProfiles legacy;
  const int old = readLegacy(legacy);
  if (old == 1) {
    profiles.swap(legacy); legacyFallback = true; migrationPending = true;
    step = !ready ? "mount" : state == Scan::Corrupt ? "read_slots" : "legacy_fallback";
    // Never auto-format or replace corrupt filesystem records with a potentially
    // older NVS copy. Explicit configuration restore can repair corrupt slots.
    if (ready && state == Scan::Missing) save(profiles);
    return true; // Valid NVS data stays available even if migration fails.
  }
  if (old < 0) { step = "legacy_read"; return false; }
  if (!ready) { step = "mount"; return false; }
  if (state == Scan::Corrupt) { step = "read_slots"; return false; }
  SettingsProfiles empty; profiles.swap(empty);
  step = "empty"; return true;
}

void appendDiagnostic(JsonObject out) {
  out["backend"] = legacyFallback ? "nvs-legacy" : "filesystem";
  out["filesystem"] =
#if FLIGHTWALL_HAS_MATRIX
      "FFat";
#else
      "LittleFS";
#endif
  out["ready"] = ready; out["step"] = step;
  out["active_slot"] = activeSlot; out["generation"] = generation;
  out["stored_bytes"] = storedBytes; out["requested_bytes"] = requestedBytes;
  out["last_write_ok"] = lastWriteOk; out["migration_pending"] = migrationPending;
  out["legacy_read_step"] = legacyStep; out["legacy_read_error_code"] = legacyError;
  out["legacy_read_error_name"] = esp_err_to_name(legacyError);
  JsonObject cleanup = out["nvs_cleanup"].to<JsonObject>();
  cleanup["attempted"] = cleanupAttempted;
  cleanup["step"] = cleanupStep; cleanup["error_code"] = cleanupError;
  cleanup["error_name"] = esp_err_to_name(cleanupError);
  if (cleanupAttempted) {
    SettingsProfileNvs::appendSnapshot(cleanup["before"].to<JsonObject>(), cleanupBefore);
    SettingsProfileNvs::appendSnapshot(cleanup["after"].to<JsonObject>(), cleanupAfter);
  }
}
void failureText(bool english, char *out, size_t capacity) {
  std::snprintf(out, capacity, "%s Filesystem step: %s; bytes: %u. %s",
      english ? "Profile storage failed; active profiles retained." : "Profilspeicher fehlgeschlagen; aktive Profile bleiben erhalten.",
      step, unsigned(requestedBytes),
      english ? "Check the profile storage diagnostic. No automatic formatting." : "Bitte Profilspeicher-Diagnose prüfen. Keine automatische Formatierung.");
}
} // namespace SettingsProfileStorage
