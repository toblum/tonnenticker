#pragma once

#ifdef TONNENTICKER_DEV

#include <cstddef>
#include <string>

namespace tonnenticker {

// Memory that any code can use. ESP.getFreeHeap() also counts memory that only takes whole words
// and therefore no buffers or objects.
size_t free_memory();
size_t largest_free_block();

// Watches the memory in the background, because the system only records the lowest free memory
// since the start, not the smallest largest block.
class MemoryProbe {
public:
    // Forgets the lowest values so far. The first call starts the measurement.
    static void restart();
    static size_t lowest_free();
    static size_t lowest_block();
};

// Occupies about as much memory as the setup will when it checks an address: access point, web
// server, DNS server, mDNS and a form with a keyboard. Runs until the next restart.
class SetupLoad {
public:
    // Returns what each part costs in bytes, also a list of 20 networks, which is removed again:
    // only one screen exists at a time.
    static std::string start();
    static void update();
};

}  // namespace tonnenticker

#endif
