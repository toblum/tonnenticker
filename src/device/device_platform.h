#pragma once

#include "board.h"
#include "platform.h"

namespace tonnenticker {

class DevicePlatform : public Platform {
public:
    void begin();

    uint32_t uptime_ms() override;
    std::optional<std::time_t> utc_time() override;
    bool load(const char* key, const Receiver& receiver) override;
    std::optional<Point> touch() override;
    void draw(const Area& area, const uint16_t* pixels) override;

    // 0 is off, 255 is full brightness.
    void set_led(uint8_t red, uint8_t green, uint8_t blue);

    // Raw reading of the light sensor, 0 to 4095. Lower means brighter.
    int light();

#ifdef TONNENTICKER_DEV
    Display& display() { return display_; }
    // Reads a screen row back from the display memory.
    void read_row(int y, uint16_t* pixels);
    // Replaces the real touch until called with nothing.
    void simulate_touch(std::optional<Point> point) { simulated_touch_ = point; }
#endif

private:
    Display display_;
#ifdef TONNENTICKER_DEV
    std::optional<Point> simulated_touch_;
    bool was_touched_ = false;
#endif
};

}  // namespace tonnenticker
