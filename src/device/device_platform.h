#pragma once

#include <Preferences.h>

#include "board.h"
#include "platform.h"

namespace tonnenticker {

class DevicePlatform : public Platform {
public:
    void begin();

    uint32_t uptime_ms() override;
    std::optional<std::time_t> utc_time() override;
    bool load(const char* key, const Receiver& receiver) override;
    void save(const char* key, std::string_view value) override;
    std::optional<Point> touch() override;
    void draw(const Area& area, const uint16_t* pixels) override;
    void set_led(Color color) override;

    // Raw reading of the light sensor, 0 to 4095. Lower means brighter.
    int light();

#ifdef TONNENTICKER_DEV
    Display& display() { return display_; }
    // What the LED pins put out right now.
    Color led();
    // Reads a screen row back from the display memory.
    void read_row(int y, uint16_t* pixels);
    // Replaces the real touch until called with nothing.
    void simulate_touch(std::optional<Point> point) { simulated_touch_ = point; }
#endif

private:
    Display display_;
    Preferences storage_;
#ifdef TONNENTICKER_DEV
    std::optional<Point> simulated_touch_;
    bool was_touched_ = false;
#endif
};

}  // namespace tonnenticker
