#pragma once

#include <cstdint>
#include <ctime>
#include <functional>
#include <optional>
#include <string>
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

struct Color {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
};

struct HttpRequest {
    std::string url;   // https:// only
    std::string json;  // sent as POST, or GET if empty
    std::string authorization = {};  // value of that header, left out if empty
};

struct HttpResult {
    int status;  // 0 if no complete response arrived
    // Headers of the same name, empty if missing
    std::string retry_after = {};
    std::string x_ratelimit_reset = {};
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
    // So far: "language" ("de" or "en"), "response", the latest dates as a response of binable,
    // "done", the collections that are done, "today", the latest known day, "fetch", when to fetch
    // next, and the values in location.h.
    using Receiver = std::function<void(std::string_view piece)>;
    virtual bool load(const char* key, const Receiver& receiver) = 0;

    // Stores a value so that it survives a restart. Keys have at most 15 characters.
    virtual void save(const char* key, std::string_view value) = 0;

    // A random number that differs between devices.
    virtual uint32_t random() = 0;

    // True while there is a network connection.
    virtual bool online() = 0;

    // Starts a request in the background. False if one is still running.
    virtual bool start_http(const HttpRequest& request) = 0;

    // Passes on what has arrived since the last call. Returns the result once, after the last
    // piece, and nothing before and afterwards. Pieces of a failed request must be discarded.
    virtual std::optional<HttpResult> poll_http(const Receiver& receiver) = 0;

    // Where the screen is being touched right now, or nothing.
    virtual std::optional<Point> touch() = 0;

    // Shows native-endian RGB565 pixels, row by row without padding.
    // The pixels are only valid during the call.
    virtual void draw(const Area& area, const uint16_t* pixels) = 0;

    // Light output of each colour, 0 is off. Called only when something changes.
    virtual void set_led(Color color) = 0;
};

}  // namespace tonnenticker
