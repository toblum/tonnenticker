#pragma once

#include <Preferences.h>
#include <esp_random.h>

#include <optional>
#include <string>
#include <utility>

#include "board.h"
#include "https_request.h"
#include "network_clock.h"
#include "platform.h"
#include "wifi_connection.h"

namespace tonnenticker {

class DevicePlatform : public Platform {
public:
    void begin();

    uint32_t uptime_ms() override;
    std::optional<std::time_t> utc_time() override { return NetworkClock::utc_time(); }
    bool load(const char* key, const Receiver& receiver) override;
    bool save(const char* key, std::string_view value) override;
    uint32_t random() override { return esp_random(); }
    bool online() override { return wifi_.online(); }
    void start_wifi_scan() override { wifi_.start_scan(); }
    std::optional<std::vector<WifiNetwork>> poll_wifi_scan() override { return wifi_.poll_scan(); }
    void start_wifi(const std::string& ssid, const std::string& password) override {
        wifi_.start_attempt(ssid, password);
    }
    std::optional<WifiResult> poll_wifi() override { return wifi_.poll_attempt(); }
    std::string wifi_ssid() override { return wifi_.ssid(); }
    bool start_http(const HttpRequest& request) override { return http_.start(request); }
    std::optional<HttpResult> poll_http(const Receiver& receiver) override {
        return http_.poll(receiver);
    }
    std::optional<Point> touch() override;
    void draw(const Area& area, const uint16_t* pixels) override;
    void set_led(Color color) override;
    std::string read_usb() override;
    void write_usb(std::string_view data) override;

    // Raw reading of the light sensor, 0 to 4095. Lower means brighter.
    int light();

    WifiConnection& wifi() { return wifi_; }

#ifdef TONNENTICKER_DEV
    Display& display() { return display_; }
    // What the LED pins put out right now.
    Color led();
    bool https_running() const { return http_.running(); }
    uint32_t https_stack_reserve() const { return http_.stack_reserve(); }
    // Reads a screen row back from the display memory.
    void read_row(int y, uint16_t* pixels);
    // The line belongs to the app. This is what it has read since the last call.
    std::string usb_copy() { return std::exchange(usb_copy_, {}); }
    // Reports where real touches are over USB. Off at the start, because with the keyboard on the
    // screen this would give away a password.
    void report_touches(bool on) { report_touches_ = on; }
    // Replaces the real touch until called with nothing.
    void simulate_touch(std::optional<Point> point) { simulated_touch_ = point; }
#endif

private:
    Display display_;
    Preferences storage_;
    WifiConnection wifi_;
    HttpsRequest http_;
#ifdef TONNENTICKER_DEV
    std::string usb_copy_;
    std::optional<Point> simulated_touch_;
    bool was_touched_ = false;
    bool report_touches_ = false;
#endif
};

}  // namespace tonnenticker
