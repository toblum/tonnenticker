#pragma once

#include <Preferences.h>
#include <esp_random.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "board.h"
#include "firmware_slot.h"
#include "hotspot_dns.h"
#include "https_request.h"
#include "local_name.h"
#include "network_clock.h"
#include "platform.h"
#include "web_server.h"
#include "wifi_connection.h"

namespace tonnenticker {

class DevicePlatform : public Platform {
public:
    void begin();

    uint32_t uptime_ms() override;
    std::optional<std::time_t> utc_time() override { return NetworkClock::utc_time(); }
    bool load(const char* key, const Receiver& receiver) override;
    bool save(const char* key, std::string_view value) override;
    bool factory_reset() override;
    uint32_t random() override { return esp_random(); }
    bool online() override { return wifi_.online(); }
    void start_wifi_scan() override { wifi_.start_scan(); }
    std::optional<std::vector<WifiNetwork>> poll_wifi_scan() override { return wifi_.poll_scan(); }
    void start_wifi(const std::string& ssid, const std::string& password) override {
        wifi_.start_attempt(ssid, password);
    }
    std::optional<WifiResult> poll_wifi() override { return wifi_.poll_attempt(); }
    std::string wifi_ssid() override { return wifi_.ssid(); }
    bool start_hotspot(const std::string& ssid, const std::string& password) override;
    void stop_hotspot() override;
    bool serve_web(const WebHandler& handler) override;
    bool sends_much() override { return web_server_ && web_server_->sends_much(); }
    std::optional<HomeAddress> home_address() override;
    bool start_http(const HttpRequest& request) override;
    std::optional<HttpResult> poll_http(const Receiver& receiver) override {
        return http_.poll(receiver);
    }
    Touch touch() override;
    Firmware firmware() override { return firmware_.running(); }
    void confirm_firmware() override { firmware_.confirm(); }
    size_t firmware_limit() override { return firmware_.limit(); }
    bool start_firmware(size_t size) override { return firmware_.start(size); }
    bool write_firmware(std::string_view piece) override { return firmware_.write(piece); }
    FirmwareResult finish_firmware() override { return firmware_.finish(); }
    void cancel_firmware() override { firmware_.cancel(); }
    void restart() override;
    void draw(const Area& area, const uint16_t* pixels) override;
    void set_rotated(bool rotated) override;
    void set_led(Color color) override;
    void set_backlight(int level) override;
    int light() override;
    std::string read_usb() override;
    void write_usb(std::string_view data) override;

    WifiConnection& wifi() { return wifi_; }

#ifdef TONNENTICKER_DEV
    Display& display() { return display_; }
    // What the LED pins put out right now.
    Color led();
    bool https_running() const { return http_.running(); }
    uint32_t https_stack_reserve() const { return http_.stack_reserve(); }
    // What the pin of the backlight puts out right now, 0 to 255.
    int backlight();
    // Reads a row back from the display memory, as it is on the glass: a picture that is turned is
    // upside down.
    void read_row(int y, uint16_t* pixels);
    // Replaces the light sensor until called with nothing.
    void simulate_light(std::optional<int> light) { simulated_light_ = light; }
    // The line belongs to the app. This is what it has read since the last call.
    std::string usb_copy() { return std::exchange(usb_copy_, {}); }
    // Reports over USB where real touches are and how long they last. Off at the start, because with the keyboard on the
    // screen this would give away a password.
    void report_touches(bool on) { report_touches_ = on; }
    // Opens web and name server of the hotspot a second time at another address of the board.
    void serve_also_at(const std::string& address, int web_port, int dns_port);
    // The one opened by this, or null.
    const WebServer* other_web_server() const { return other_web_server_.get(); }
    // Whether both have been opened in the hotspot itself.
    bool hotspot_serves() const { return web_server_ && dns_; }
    const WebServer* web_server() const { return web_server_.get(); }
    // From now on another server gets all requests, for example "https://127.0.0.1:8443".
    void set_stand_in(const std::string& server) { stand_in_ = server; }
    // To the app it looks as if so much time had passed.
    void skip_time(uint32_t ms) { skipped_ms_ += ms; }
    // Replaces the real touch until called with nothing. The point is on the glass, like read_row().
    void simulate_touch(std::optional<Touch> touch) { simulated_touch_ = touch; }
#endif

private:
    void open_servers();
    void close_servers();

    Display display_;
    FirmwareSlot firmware_;
    Preferences storage_;
    WifiConnection wifi_;
    HttpsRequest http_;
    bool hotspot_ = false;
    std::string web_address_;  // where the servers below are, empty if there are none
    std::unique_ptr<WebServer> web_server_;
    std::unique_ptr<HotspotDns> dns_;        // in the hotspot
    std::unique_ptr<LocalName> local_name_;  // at home
    int local_number_ = 0;                   // stored
    bool touched_ = true;                    // until the touch chip has said that nobody does
#ifdef TONNENTICKER_DEV
    std::string usb_copy_;
    uint32_t skipped_ms_ = 0;
    std::string stand_in_;
    std::unique_ptr<WebServer> other_web_server_;
    std::unique_ptr<HotspotDns> other_dns_;
    std::optional<Touch> simulated_touch_;
    std::optional<int> simulated_light_;
    bool report_touches_ = false;
    uint32_t touched_at_ms_ = 0;
#endif
};

}  // namespace tonnenticker
