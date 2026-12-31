#pragma once

#include <array>
#include <functional>
#include <map>
#include <string>
#include <utility>

#include "platform.h"

namespace tonnenticker {

// Platform for simulator and tests. Time only passes through advance(), so the
// caller decides whether it runs in real time or as fast as possible.
class PcPlatform : public Platform {
public:
    // Controls
    void advance(uint32_t ms) { uptime_ms_ += ms; }
    void set_utc_time(std::optional<std::time_t> time);
    void store(const std::string& key, const std::string& value) { stored_[key] = value; }
    void press(Point point) { touch_ = point; }
    void release() { touch_.reset(); }

    // The internet. The server gets every request made while online; the answer takes a second.
    struct Answer {
        HttpResult result;
        std::string body = {};
    };
    using Server = std::function<Answer(const HttpRequest&)>;
    void set_server(Server server) { server_ = std::move(server); }
    void set_online(bool online) { online_ = online; }
    void set_random(uint32_t number) { random_ = number; }
    // What a restart does to the platform: a running request is lost.
    void restart() { answer_.reset(); }

    Color led() const { return led_; }

    // Screen content
    uint16_t pixel(int x, int y) const { return pixels_[y * kScreenWidth + x]; }
    uint32_t revision() const { return revision_; }  // changes with every draw
    std::string png() const;
    bool save_png(const std::string& path) const;

    // Platform
    uint32_t uptime_ms() override { return uptime_ms_; }
    std::optional<std::time_t> utc_time() override;
    bool load(const char* key, const Receiver& receiver) override;
    void save(const char* key, std::string_view value) override { stored_[key] = value; }
    void set_led(Color color) override { led_ = color; }
    uint32_t random() override { return random_; }
    bool online() override { return online_; }
    bool start_http(const HttpRequest& request) override;
    std::optional<HttpResult> poll_http(const Receiver& receiver) override;
    std::optional<Point> touch() override { return touch_; }
    void draw(const Area& area, const uint16_t* pixels) override;

private:
    uint32_t uptime_ms_ = 0;
    uint32_t time_set_at_ms_ = 0;
    std::optional<std::time_t> time_;
    std::map<std::string, std::string> stored_;
    bool online_ = false;
    Server server_;
    std::optional<Answer> answer_;  // of the running request
    uint32_t answered_at_ms_ = 0;
    uint32_t random_ = 0;
    std::optional<Point> touch_;
    Color led_{};
    uint32_t revision_ = 0;
    std::array<uint16_t, kScreenWidth * kScreenHeight> pixels_{};
};

}  // namespace tonnenticker
