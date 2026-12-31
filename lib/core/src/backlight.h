#pragma once

#include <cstdint>
#include <ctime>
#include <optional>

#include "platform.h"
#include "settings.h"

namespace tonnenticker {

// Whether display and LED are to be dark at this time. Never without the night mode, while the time is
// unknown, or if the night starts and ends at the same time.
bool is_night(const Settings& settings, std::optional<std::time_t> utc_time);

// The light behind the display: follows the light in the room or stays as chosen.
//
// The sensor also sees the pulsing LED, the display itself and whoever walks past. So the brightness
// only changes once every reading of some seconds asks for clearly more, or every one for clearly
// less, and then slowly. The display shining on the sensor makes brighter a little brighter still,
// but that settles.
class Backlight {
public:
    explicit Backlight(Platform& platform);
    Backlight(const Backlight&) = delete;
    Backlight& operator=(const Backlight&) = delete;

    // Call continuously.
    void update(const Settings& settings, bool dark);

private:
    void look_at_room();

    Platform& platform_;
    int room_level_;  // what suits the light in the room
    int least_;       // that any reading has asked for since window_since_ms_
    int most_;
    uint32_t window_since_ms_;
    uint32_t looked_at_ms_;
    uint32_t updated_at_ms_;
    std::optional<int> wanted_;  // other than the room wants it
    bool quick_ = false;         // on the way to what somebody wants to see now
    float level_ = 0;
    std::optional<int> shown_;
};

}  // namespace tonnenticker
