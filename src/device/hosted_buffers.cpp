#include "hosted_buffers.h"

#include <Arduino.h>
#include <atomic>
#include <esp_heap_caps.h>

extern "C" {
#include "esp_hosted_os_abstraction.h"
}

namespace {

// The chip queues at most 20 packets of 1536 bytes for one burst, 30,720 in
// all; the driver rounds that up to whole 512-byte blocks.
constexpr size_t kSlabBytes = 32 * 1024;
constexpr size_t kAlign = 64;
// Smaller requests are the driver's own packet pool and registers: left alone.
constexpr size_t kSmallest = 4096;
constexpr int kSlabs = 2;

uint8_t* s_slab[kSlabs] = {};
volatile bool s_taken[kSlabs] = {};
void* (*s_malloc_align)(size_t, size_t) = nullptr;
void (*s_free_align)(void*) = nullptr;
volatile uint32_t s_largest = 0;
volatile uint32_t s_overflows = 0;

// One packet as the driver holds it. Its packet pool grows a block at a time
// from the heap and aborts the panel if the heap has none at that instant
// (seen in the field: a burst arriving beside a TLS handshake). These are kept
// back for exactly then, and never handed out while the heap can still give.
constexpr size_t kPacketBytes = 1536;
constexpr int kSpare = 16;
uint8_t* s_spare = nullptr;
std::atomic<bool> s_spare_taken[kSpare];
volatile uint32_t s_spare_used = 0;

void* take_spare(size_t size, size_t align) {
  if (s_spare == nullptr || size > kPacketBytes || align > kAlign) return nullptr;
  for (int i = 0; i < kSpare; ++i) {
    if (!s_spare_taken[i].exchange(true)) {
      ++s_spare_used;
      return s_spare + i * kPacketBytes;
    }
  }
  return nullptr;
}

bool give_spare(void* ptr) {
  const uint8_t* at = static_cast<const uint8_t*>(ptr);
  if (s_spare == nullptr || at < s_spare || at >= s_spare + kSpare * kPacketBytes) return false;
  s_spare_taken[(at - s_spare) / kPacketBytes] = false;
  return true;
}

void* take(size_t size, size_t align) {
  if (size > s_largest) s_largest = static_cast<uint32_t>(size);
  if (size >= kSmallest && size <= kSlabBytes && align <= kAlign) {
    for (int i = 0; i < kSlabs; ++i) {
      if (!s_taken[i]) {
        s_taken[i] = true;
        return s_slab[i];
      }
    }
  }
  if (size > kSlabBytes) ++s_overflows;
  // Everything else is the heap's. If it has nothing to give at this instant:
  // a spare packet, and failing that patience, rather than the driver's abort.
  for (int tries = 0; tries < 40; ++tries) {
    void* got = s_malloc_align(size, align);
    if (got == nullptr) got = take_spare(size, align);
    if (got != nullptr) return got;
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  return nullptr;
}

void give(void* ptr) {
  if (ptr != nullptr && give_spare(ptr)) return;
  for (int i = 0; i < kSlabs; ++i) {
    if (ptr != nullptr && ptr == s_slab[i]) {
      s_taken[i] = false;
      return;
    }
  }
  s_free_align(ptr);
}

}  // namespace

void hosted_buffers_begin() {
  if (s_malloc_align != nullptr) return;
  for (int i = 0; i < kSlabs; ++i) {
    s_slab[i] = static_cast<uint8_t*>(heap_caps_aligned_alloc(
        kAlign, kSlabBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT));
    if (s_slab[i] == nullptr) {
      // Not at start, surely; but then leave the driver as it was.
      for (int j = 0; j < i; ++j) heap_caps_free(s_slab[j]);
      Serial.println("[hosted] no room for fixed buffers; the driver keeps its own");
      return;
    }
  }
  // Without these the panel still runs; it is only less sure in a squeeze.
  s_spare = static_cast<uint8_t*>(heap_caps_aligned_alloc(
      kAlign, kSpare * kPacketBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT));
  s_malloc_align = g_hosted_osi_funcs._h_malloc_align;
  s_free_align = g_hosted_osi_funcs._h_free_align;
  g_hosted_osi_funcs._h_malloc_align = take;
  g_hosted_osi_funcs._h_free_align = give;
  Serial.printf("[hosted] %d fixed receive buffers of %u B\n", kSlabs, static_cast<unsigned>(kSlabBytes));
}

uint32_t hosted_buffers_largest() { return s_largest; }
uint32_t hosted_buffers_overflows() { return s_overflows; }
uint32_t hosted_buffers_spare_used() { return s_spare_used; }
