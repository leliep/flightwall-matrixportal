#pragma once
#include <esp_heap_caps.h>
#include <cstddef>
#include <cstdint>
#include <new>

// Boot-time fixed-capacity storage. No internal-heap fallback, resizing or
// allocation on first access. Construct every record (including PsramText).
template<class T, size_t Capacity>
class PsramTable {
 public:
  PsramTable() = default;
  PsramTable(const PsramTable&) = delete;
  PsramTable &operator=(const PsramTable&) = delete;
  ~PsramTable() { release(); }
  bool allocate() {
    if (data_) return true;
    void *memory = heap_caps_malloc(sizeof(T) * Capacity,
                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!memory) { ++failures_; return false; }
    data_ = static_cast<T*>(memory);
    for (size_t i = 0; i < Capacity; ++i) new (data_ + i) T{};
    return true;
  }
  void release() {
    if (!data_) return;
    for (size_t i = 0; i < Capacity; ++i) data_[i].~T();
    heap_caps_free(data_);
    data_ = nullptr;
  }
  bool available() const { return data_ != nullptr; }
  size_t allocatedBytes() const { return data_ ? sizeof(T) * Capacity : 0; }
  uint32_t allocationFailures() const { return failures_; }
  T &operator[](size_t index) { return data_[index]; }
  const T &operator[](size_t index) const { return data_[index]; }
 private:
  T *data_ = nullptr;
  uint32_t failures_ = 0;
};
