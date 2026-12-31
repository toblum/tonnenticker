#ifdef TONNENTICKER_DEV

#include "memory_probe.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#include <atomic>

namespace tonnenticker {

namespace {

constexpr uint32_t kUsable = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

std::atomic<size_t> lowest_free_memory{SIZE_MAX};
std::atomic<size_t> lowest_largest_block{SIZE_MAX};

// Without this loop a restart in between would be overwritten with an older value.
void lower(std::atomic<size_t>& lowest, size_t value) {
    size_t known = lowest;
    while (value < known && !lowest.compare_exchange_weak(known, value)) {
    }
}

void watch(void*) {
    for (;;) {
        lower(lowest_free_memory, free_memory());
        lower(lowest_largest_block, largest_free_block());
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

}  // namespace

size_t free_memory() { return heap_caps_get_free_size(kUsable); }
size_t largest_free_block() { return heap_caps_get_largest_free_block(kUsable); }

void MemoryProbe::restart() {
    // Static, so the measurement does not change what it measures
    static StackType_t stack[1536];
    static StaticTask_t task;
    static bool running = false;
    lowest_free_memory = SIZE_MAX;
    lowest_largest_block = SIZE_MAX;
    if (running) return;
    running = true;
    xTaskCreateStaticPinnedToCore(watch, "memory", sizeof stack, nullptr, 5, stack, &task, 0);
}

size_t MemoryProbe::lowest_free() { return lowest_free_memory; }
size_t MemoryProbe::lowest_block() { return lowest_largest_block; }

}  // namespace tonnenticker

#endif
