#pragma once
#include <cstddef>
#include <cstdint>

namespace CrashDiagnostics {
constexpr uint32_t Magic = 0x46574352; // FWCR
constexpr uint32_t Writing = 0x46574357;
constexpr uint32_t LiveMagic = 0x46574c56;
constexpr uint32_t Schema = 1;
constexpr size_t TraceLimit = 16;
struct Snapshot {
  char firmware[40], variant[32], elfSha256[65];
  uint32_t uptimeMs, epoch, freeInternal, largestInternal, minimumInternal, freePsram;
  uint32_t webStack, networkStack, mqttStack, displayStack;
  uint32_t networkPhase, displayPhase;
};
struct Live {
  uint32_t magic, sequence;
  Snapshot snapshot;
};
struct Frame { uint32_t pc, sp; };
struct Record {
  uint32_t magic, schema, size, resetReason;
  uint32_t kind, core, exception, cause, faultAddress, pc, ps, a0, sp;
  uint32_t snapshotValid, registersValid, traceCount, traceIncomplete;
  Snapshot snapshot;
  Frame trace[TraceLimit];
  uint32_t checksum;
};
static_assert(sizeof(Record) <= 512, "Bounded RTC and persistent crash record");
static_assert(offsetof(Record, checksum) + 4 == sizeof(Record), "Checksum must be last");

// Volatile byte access deliberately prevents calls to libc/flash from the panic path.
inline __attribute__((always_inline)) void zero(volatile void* destination, size_t size) {
  volatile uint8_t* out = static_cast<volatile uint8_t*>(destination);
  for (size_t i = 0; i < size; ++i) out[i] = 0;
}
inline __attribute__((always_inline)) void copy(volatile void* destination, const volatile void* source, size_t size) {
  volatile uint8_t* out = static_cast<volatile uint8_t*>(destination);
  const volatile uint8_t* in = static_cast<const volatile uint8_t*>(source);
  for (size_t i = 0; i < size; ++i) out[i] = in[i];
}
inline __attribute__((always_inline)) uint32_t checksum(const volatile Record& record) {
  const volatile uint8_t* bytes = reinterpret_cast<const volatile uint8_t*>(&record);
  uint32_t hash = 2166136261U;
  for (size_t i = sizeof(record.magic); i < offsetof(Record, checksum); ++i)
    hash = (hash ^ bytes[i]) * 16777619U;
  return hash;
}
inline __attribute__((always_inline)) bool valid(const volatile Record& record) {
  return record.magic == Magic && record.schema == Schema && record.size == sizeof(Record) &&
      record.traceCount <= TraceLimit && record.checksum == checksum(record);
}
inline __attribute__((always_inline)) void begin(volatile Record& record) {
  zero(&record, sizeof(record));
  record.magic = Writing; record.schema = Schema; record.size = sizeof(Record);
}
inline __attribute__((always_inline)) void seal(volatile Record& record) {
  record.checksum = checksum(record);
  __sync_synchronize();
  record.magic = Magic; // Commit last: interrupted captures are never served as valid.
}
inline __attribute__((always_inline)) bool copySnapshot(volatile Record& record, const volatile Live& live) {
  const uint32_t sequence = live.sequence;
  if (live.magic != LiveMagic || (sequence & 1U)) return false;
  copy(&record.snapshot, &live.snapshot, sizeof(Snapshot));
  __sync_synchronize();
  if (sequence != live.sequence) { zero(&record.snapshot, sizeof(Snapshot)); return false; }
  record.snapshotValid = 1;
  return true;
}

// Reader validates the internal stack range before touching memory. The walk is
// bounded even for corrupt/cyclic frames; external PSRAM stacks are never read.
template<class Reader>
inline __attribute__((always_inline)) void walk(volatile Record& record, uint32_t next, Reader reader) {
  uint32_t sp = record.sp;
  while (next && record.traceCount < TraceLimit) {
    uint32_t pc = 0, nextSp = 0, following = 0;
    if (!reader(sp, next, pc, nextSp, following) || nextSp <= sp) {
      record.traceIncomplete = 1; break;
    }
    const uint32_t index = record.traceCount;
    record.trace[index].pc = pc; record.trace[index].sp = nextSp;
    record.traceCount = index + 1;
    sp = nextSp; next = following;
  }
  if (next && record.traceCount == TraceLimit) record.traceIncomplete = 1;
}

// Single-key NVS replacement is atomic. Retain the RTC copy until read-back verifies it.
// A failed write/read never destroys the previous durable record or the pending capture.
template<class Store>
bool promote(volatile Record& pending, Record& saved, Store& store) {
  if (!valid(pending)) return false;
  Record candidate{};
  copy(&candidate, &pending, sizeof(candidate));
  if (store.write(candidate) && store.read(saved) && valid(saved) &&
      saved.checksum == candidate.checksum) {
    pending.magic = 0;
    return true;
  }
  copy(&saved, &pending, sizeof(saved));
  return false;
}
} // namespace CrashDiagnostics
