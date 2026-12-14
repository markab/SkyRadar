#include "hosted_buffers.h"

#include <Arduino.h>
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
  // Larger than expected, or both in use: the heap, and patience rather than
  // the driver's abort if it has nothing to give at this instant.
  for (int tries = 0; tries < 40; ++tries) {
    void* got = s_malloc_align(size, align);
    if (got != nullptr || size < kSmallest) return got;
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  return nullptr;
}

void give(void* ptr) {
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
  s_malloc_align = g_hosted_osi_funcs._h_malloc_align;
  s_free_align = g_hosted_osi_funcs._h_free_align;
  g_hosted_osi_funcs._h_malloc_align = take;
  g_hosted_osi_funcs._h_free_align = give;
  Serial.printf("[hosted] %d fixed receive buffers of %u B\n", kSlabs, static_cast<unsigned>(kSlabBytes));
}

uint32_t hosted_buffers_largest() { return s_largest; }
uint32_t hosted_buffers_overflows() { return s_overflows; }
