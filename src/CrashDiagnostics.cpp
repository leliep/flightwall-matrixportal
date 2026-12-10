#include <Arduino.h>
#include <esp_attr.h>
#include "CrashDiagnostics.hpp"
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_private/panic_internal.h>
#include <soc/soc_memory_types.h>
#include <soc/cpu.h>
#include <xtensa/xtensa_context.h>
#include <cstdio>

namespace CrashDiagnostics {
RTC_NOINIT_ATTR static volatile Record pending;
RTC_NOINIT_ATTR static volatile Live live;
static Record saved;
static bool stored = false, storeFailed = false;
static volatile bool panicActive = false;

static bool IRAM_ATTR internalRange(uintptr_t address, size_t size) {
  return address >= SOC_DRAM_LOW && address <= SOC_DRAM_HIGH - size;
}
static bool IRAM_ATTR stackSane(uint32_t sp) {
  return !(sp & 15U) && sp >= 16 && internalRange(sp - 16, 16);
}
// Xtensa windowed ABI base-save layout, matching ESP-IDF 4.4 debug_helpers.c.
struct StackReader {
  bool IRAM_ATTR operator()(uint32_t sp, uint32_t next, uint32_t& pc,
                            uint32_t& nextSp, uint32_t& following) const {
    if (!stackSane(sp)) return false;
    const volatile uint32_t* base = reinterpret_cast<const volatile uint32_t*>(sp);
    nextSp = base[-3]; following = base[-4]; pc = esp_cpu_process_stack_pc(next);
    return stackSane(nextSp) && esp_ptr_executable(reinterpret_cast<void*>(pc));
  }
};

// The SDK has already stopped the other core and prepared panic_info_t here.
// No allocation, locks, flash/NVS, Strings, console output or FreeRTOS calls.
void IRAM_ATTR capture(panic_info_t* info) {
  if (panicActive) return; // Preserve the first failure if SDK reporting itself panics.
  panicActive = true;
  begin(pending);
  pending.kind = 1; pending.core = UINT32_MAX; pending.traceIncomplete = 1;
  copySnapshot(pending, live);
  if (info && internalRange(reinterpret_cast<uintptr_t>(info), sizeof(*info))) {
    pending.core = info->core;
    pending.exception = g_panic_abort ? PANIC_EXCEPTION_ABORT : info->exception;
    const XtExcFrame* frame = static_cast<const XtExcFrame*>(info->frame);
    if (frame && internalRange(reinterpret_cast<uintptr_t>(frame), sizeof(*frame))) {
      pending.registersValid = 1; pending.traceIncomplete = 0;
      pending.cause = frame->exccause; pending.faultAddress = frame->excvaddr;
      pending.pc = frame->pc; pending.ps = frame->ps; pending.a0 = frame->a0; pending.sp = frame->a1;
      pending.trace[0].pc = frame->pc; pending.trace[0].sp = frame->a1; pending.traceCount = 1;
      walk(pending, frame->a0, StackReader{});
    }
  }
  seal(pending);
}

struct NvsStore {
  Preferences preferences;
  bool opened = false;
  bool read(Record& record) {
    return opened && preferences.getBytesLength("last") == sizeof(record) &&
        preferences.getBytes("last", &record, sizeof(record)) == sizeof(record);
  }
  bool write(const Record& record) {
    return opened && preferences.putBytes("last", &record, sizeof(record)) == sizeof(record);
  }
};
void initialize(const char* firmware, const char* variant) {
  panicActive = false;
  const esp_reset_reason_t reset = esp_reset_reason();
  NvsStore store;
  store.opened = store.preferences.begin("fwcrash", false);
  stored = store.read(saved) && valid(saved);
  const bool invalidStored = store.opened && store.preferences.getBytesLength("last") > 0 && !stored;
  if (!stored) zero(&saved, sizeof(saved));
  // RTC memory is not reliable after power loss/brownout. Never import stale bytes.
  if (reset == ESP_RST_POWERON || reset == ESP_RST_BROWNOUT) pending.magic = 0;
  const bool unexpected = reset == ESP_RST_PANIC || reset == ESP_RST_INT_WDT ||
      reset == ESP_RST_TASK_WDT || reset == ESP_RST_WDT || reset == ESP_RST_BROWNOUT;
  if (!valid(pending) && unexpected) {
    begin(pending); pending.kind = 2; // Reset-only fallback; no invented backtrace.
    if (reset != ESP_RST_BROWNOUT) copySnapshot(pending, live);
    pending.resetReason = reset; seal(pending);
  }
  if (valid(pending)) {
    if (!pending.resetReason) { pending.resetReason = reset; seal(pending); }
    stored = promote(pending, saved, store);
    storeFailed = !stored;
  } else storeFailed = !store.opened || invalidStored;
  if (store.opened) store.preferences.end();
  if (!valid(pending)) pending.magic = 0;
  zero(&live, sizeof(live));
  std::snprintf(const_cast<char*>(live.snapshot.firmware), sizeof(live.snapshot.firmware), "%s", firmware);
  std::snprintf(const_cast<char*>(live.snapshot.variant), sizeof(live.snapshot.variant), "%s", variant);
  const auto* app = esp_ota_get_app_description();
  for (size_t i = 0; i < 32; ++i)
    std::snprintf(const_cast<char*>(live.snapshot.elfSha256) + i * 2, 3, "%02x", app->app_elf_sha256[i]);
  live.magic = LiveMagic;
}
void sample(const Snapshot& snapshot) {
  ++live.sequence;
  __sync_synchronize();
  // Identity stays tied to the exact booted ELF, never a later OTA image.
  const size_t offset = offsetof(Snapshot, uptimeMs);
  copy(reinterpret_cast<volatile uint8_t*>(&live.snapshot) + offset,
       reinterpret_cast<const uint8_t*>(&snapshot) + offset, sizeof(snapshot) - offset);
  __sync_synchronize();
  ++live.sequence;
}
bool available() { return valid(saved); }
bool durable() { return stored; }
const Record& latest() { return saved; }
const char* reason() {
  if (!available()) return "No recorded crash";
  if (saved.kind == 2) return "Unexpected reset (no panic frame)";
  if (saved.exception == PANIC_EXCEPTION_ABORT) return "Abort/assertion";
  if (saved.exception == PANIC_EXCEPTION_IWDT) return "Interrupt watchdog";
  if (saved.exception == PANIC_EXCEPTION_TWDT) return "Task watchdog";
  if (!saved.registersValid) return "Panic (no exception frame)";
  switch (saved.cause) {
    case 0: return "IllegalInstruction";
    case 6: return "IntegerDivideByZero";
    case 9: return "LoadStoreAlignment";
    case 20: return "InstrFetchProhibited";
    case 28: return "LoadProhibited";
    case 29: return "StoreProhibited";
    default: return "Panic/exception";
  }
}
static void hex(PsramBuffer& out, uint32_t value) {
  char text[11]; std::snprintf(text, sizeof(text), "0x%08lx", static_cast<unsigned long>(value)); out += text;
}
PsramBuffer json(bool details) {
  PsramBuffer out("{\"format\":\"flightwall-crash-v1\",\"available\":");
  out += available() ? "true" : "false";
  out += ",\"durable\":"; out += durable() ? "true" : "false";
  out += ",\"storage_error\":"; out += storeFailed ? "true" : "false";
  if (!available()) { out += '}'; return out; }
  out += ",\"reason\":\""; out += reason(); out += "\",\"capture_kind\":\"";
  out += saved.kind == 1 ? "panic" : "reset_only";
  out += "\",\"reset_reason_code\":"; out += String(saved.resetReason);
  out += ",\"snapshot_valid\":"; out += saved.snapshotValid ? "true" : "false";
  out += ",\"firmware\":\""; out += saved.snapshotValid ? saved.snapshot.firmware : "unknown";
  out += "\",\"variant\":\""; out += saved.snapshotValid ? saved.snapshot.variant : "unknown";
  out += "\",\"elf_sha256\":\""; out += saved.snapshotValid ? saved.snapshot.elfSha256 : "";
  out += "\",\"last_sample_uptime_ms\":"; out += String(saved.snapshot.uptimeMs);
  out += ",\"last_sample_epoch\":"; out += String(saved.snapshot.epoch);
  out += ",\"core\":"; out += saved.kind == 1 && saved.core < 2 ? String(saved.core) : String("null");
  out += ",\"pc\":\""; hex(out, saved.pc); out += '"';
  if (details) {
    out += ",\"exception_code\":"; out += String(saved.exception);
    out += ",\"registers_valid\":"; out += saved.registersValid ? "true" : "false";
    out += ",\"exccause\":"; out += String(saved.cause);
    out += ",\"excvaddr\":\""; hex(out, saved.faultAddress);
    out += "\",\"ps\":\""; hex(out, saved.ps);
    out += "\",\"a0\":\""; hex(out, saved.a0);
    out += "\",\"sp\":\""; hex(out, saved.sp); out += '"';
    out += ",\"last_sample\":{\"free_internal_bytes\":"; out += String(saved.snapshot.freeInternal);
    out += ",\"largest_internal_block_bytes\":"; out += String(saved.snapshot.largestInternal);
    out += ",\"minimum_internal_bytes\":"; out += String(saved.snapshot.minimumInternal);
    out += ",\"free_psram_bytes\":"; out += String(saved.snapshot.freePsram);
    out += ",\"web_stack_free_bytes\":"; out += String(saved.snapshot.webStack);
    out += ",\"network_stack_free_bytes\":"; out += String(saved.snapshot.networkStack);
    out += ",\"mqtt_stack_free_bytes\":"; out += String(saved.snapshot.mqttStack);
    out += ",\"display_stack_free_bytes\":"; out += String(saved.snapshot.displayStack);
    out += ",\"network_phase_code\":"; out += String(saved.snapshot.networkPhase);
    out += ",\"display_phase_code\":"; out += String(saved.snapshot.displayPhase); out += '}';
    out += ",\"backtrace_incomplete\":"; out += saved.traceIncomplete ? "true" : "false";
    out += ",\"backtrace\":[";
    for (uint32_t i = 0; i < saved.traceCount; ++i) {
      if (i) out += ',';
      out += "{\"pc\":\""; hex(out, saved.trace[i].pc);
      out += "\",\"sp\":\""; hex(out, saved.trace[i].sp); out += "\"}";
    }
    out += ']';
  }
  out += '}'; return out;
}
} // namespace CrashDiagnostics

extern "C" void __real_esp_panic_handler(panic_info_t* info);
extern "C" void IRAM_ATTR __wrap_esp_panic_handler(panic_info_t* info) {
  CrashDiagnostics::capture(info);
  __real_esp_panic_handler(info); // Preserve SDK reporting, reset hints and restart behavior.
}
