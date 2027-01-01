#pragma once

#include <ctime>
#include <optional>

namespace tonnenticker {

// The system clock, set over the internet (NTP) every few hours. Unknown after a power cut
// until the first answer arrives.
class NetworkClock {
public:
    // Keeps asking in the background. Call once the network interface exists.
    static void begin();

    // Current time in UTC. May be called from any task.
    static std::optional<std::time_t> utc_time();

#ifdef TONNENTICKER_DEV
    // Sets the clock and leaves it alone until the next restart. 0 makes the time unknown.
    static void set(std::time_t utc_time);
#endif
};

}  // namespace tonnenticker
