#pragma once

#include <cstdint>
#include <ctime>
#include <functional>
#include <optional>
#include <string_view>

namespace tonnenticker {

// Landscape, origin at the top left.
constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 240;

struct Point {
    int x;
    int y;
};

struct Area {
    int x;
    int y;
    int width;
    int height;
};

// Everything the app core needs from the outside world. One implementation runs
// on the board, one on the PC. The core calls it only from within App::update(),
// and no call may block noticeably.
class Platform {
public:
    virtual ~Platform() = default;

    // Milliseconds since an arbitrary start. Never jumps, wraps after 49 days.
    virtual uint32_t uptime_ms() = 0;

    // Current time in UTC, or nothing while the clock has not been set.
    virtual std::optional<std::time_t> utc_time() = 0;

    // Passes a stored value on in one or more pieces, or returns false if there is none.
    // So far: "language" ("de" or "en") and "response", the provider's latest response.
    using Receiver = std::function<void(std::string_view piece)>;
    virtual bool load(const char* key, const Receiver& receiver) = 0;

    // Where the screen is being touched right now, or nothing.
    virtual std::optional<Point> touch() = 0;

    // Shows native-endian RGB565 pixels, row by row without padding.
    // The pixels are only valid during the call.
    virtual void draw(const Area& area, const uint16_t* pixels) = 0;
};

}  // namespace tonnenticker
