#pragma once

#include <array>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "platform.h"

namespace tonnenticker {

// A network in reach of the simulated device
struct PcNetwork {
    std::string ssid;
    std::string password;  // empty for an open network
    int signal = -50;
    bool hidden = false;
    bool broken = false;  // lets nobody in, whatever the password
};

// Platform for simulator and tests. Time only passes through advance(), so the
// caller decides whether it runs in real time or as fast as possible.
class PcPlatform : public Platform {
public:
    // Controls
    void advance(uint32_t ms) { uptime_ms_ += ms; }
    void set_utc_time(std::optional<std::time_t> time);
    void store(const std::string& key, const std::string& value) { stored_[key] = value; }
    void set_networks(std::vector<PcNetwork> networks) { networks_ = std::move(networks); }
    void store_wifi(const std::string& ssid) { stored_ssid_ = ssid; }
    // From now on nothing can be stored, as with a full or worn-out flash.
    void set_storage_broken(bool broken) { storage_broken_ = broken; }
    // The first `writes` still work, then none does until the next power_cycle(), as if the power had gone.
    void cut_power_after(int writes) { writes_left_ = writes; }
    // How often something has been stored
    int writes() const { return writes_; }
    // Only this one of the next writes fails, 0 is the first.
    void fail_write(int number) { failing_write_ = number; }
    // Where on the glass, which does not turn with the picture.
    void press(Point point) { touch_ = {Touch::Finger::kThere, point}; }
    void release() { touch_ = {}; }
    // The touch chip does not answer until the next press() or release().
    void lose_touch_chip() { touch_ = {Touch::Finger::kUnknown}; }

    // The internet. The server gets every request made while online; the answer takes a second
    // unless set otherwise.
    struct Answer {
        HttpResult result;
        std::string body = {};
    };
    using Server = std::function<Answer(const HttpRequest&)>;
    void set_server(Server server) { server_ = std::move(server); }
    void set_answer_time(uint32_t ms) { answer_time_ms_ = ms; }
    // What the sensor sees, see Platform::light().
    void set_light(int light) { light_ = light; }
    // Whatever networks there are
    void set_online(bool online) { online_ = online; }
    // Comes next, then others.
    void set_random(uint32_t number) { random_ = number; }
    // Whether the app has erased everything since the last call. Then it has to be restarted.
    bool take_reset() { return std::exchange(reset_, false); }
    // What a restart does to the platform: a running request and the hotspot are lost. Also what the boot
    // loader does: it starts a new firmware once, and again only if that has proven itself.
    void power_cycle() {
        writes_left_.reset();
        answer_.reset();
        stop_hotspot();
        start_firmware_slot();
    }

    // Whether the app wants to restart, once. The caller has to do it.
    bool take_restart() { return std::exchange(restart_wanted_, false); }
    // The flash of the free slot does not work from this byte on.
    void break_slot_after(size_t bytes) { slot_works_until_ = bytes; }
    // What arrives there is stored wrongly after the first bytes, as in a worn-out flash.
    void damage_slot(bool on) { slot_damages_ = on; }
    // What has been written to the free slot so far
    const std::string& free_slot() const { return free_slot_; }

    // The phone in the hotspot, or a browser in the network at home. Its request waits until the app
    // takes it, which it does only while there is one of both.
    struct Hotspot {
        std::string ssid;
        std::string password;
    };
    // Lets the start of the hotspot or of any server fail from now on.
    void set_hotspot_works(bool network, bool servers) {
        hotspot_works_ = network;
        servers_work_ = servers;
    }
    const std::optional<Hotspot>& hotspot() const { return hotspot_; }
    // Another browser takes a long answer slowly.
    void set_sends_much(bool on) { sends_much_ = on; }
    void send_web(WebRequest request) { web_request_ = std::move(request); }
    // A browser at home sends a file. It goes on as long as the device takes it, up to `stop_after`
    // bytes, and then the browser vanishes with hang_up().
    void send_file(WebRequest request, std::string file, size_t stop_after = SIZE_MAX);
    void hang_up();
    size_t file_sent() const { return file_sent_; }
    std::optional<WebResponse> receive_web() { return std::exchange(web_response_, std::nullopt); }

    Color led() const { return led_; }
    int looks_at_touch() const { return looks_at_touch_; }
    int backlight() const { return backlight_; }
    bool rotated() const { return rotated_; }
    // From the picture to the glass, or back
    Point on_glass(Point point) const {
        return rotated_ ? Point{kScreenWidth - 1 - point.x, kScreenHeight - 1 - point.y} : point;
    }

    // The other end of the USB cable
    void send_usb(const std::string& data) { usb_input_ += data; }
    std::string receive_usb() { return std::exchange(usb_output_, {}); }

    // Screen content, from the top left corner of the glass. A picture that is turned is upside down here.
    uint16_t pixel(int x, int y) const { return pixels_[y * kScreenWidth + x]; }
    uint32_t revision() const { return revision_; }  // changes with every draw
    std::string png() const;
    bool save_png(const std::string& path) const;

    // Platform
    uint32_t uptime_ms() override { return static_cast<uint32_t>(uptime_ms_); }
    std::optional<std::time_t> utc_time() override;
    bool load(const char* key, const Receiver& receiver) override;
    bool save(const char* key, std::string_view value) override;
    bool factory_reset() override;
    void set_led(Color color) override { led_ = color; }
    void set_rotated(bool rotated) override { rotated_ = rotated; }
    void set_backlight(int level) override { backlight_ = level; }
    int light() override { return light_; }
    uint32_t random() override { return std::exchange(random_, random_ * 1664525 + 1013904223); }
    bool online() override { return online_.value_or(find_network(stored_ssid_) != nullptr); }
    void start_wifi_scan() override { scan_ends_at_ms_ = uptime_ms_ + kScanMs; }
    std::optional<std::vector<WifiNetwork>> poll_wifi_scan() override;
    void start_wifi(const std::string& ssid, const std::string& password) override;
    std::optional<WifiResult> poll_wifi() override;
    std::string wifi_ssid() override { return stored_ssid_; }
    bool start_hotspot(const std::string& ssid, const std::string& password) override {
        if (hotspot_works_) hotspot_ = Hotspot{ssid, password};
        return hotspot_works_;
    }
    void stop_hotspot() override {
        hotspot_.reset();
        web_request_.reset();
    }
    bool serve_web(const WebHandler& handler) override;
    bool sends_much() override { return sends_much_; }
    std::optional<HomeAddress> home_address() override {
        if (hotspot_ || !online()) return std::nullopt;
        return HomeAddress{"tonnenticker.local", "192.0.2.17"};
    }
    bool start_http(const HttpRequest& request) override;
    std::optional<HttpResult> poll_http(const Receiver& receiver) override;
    Touch touch() override {
        ++looks_at_touch_;
        return {touch_.finger, on_glass(touch_.point)};
    }
    void draw(const Area& area, const uint16_t* pixels) override;
    Firmware firmware() override { return firmware_; }
    void confirm_firmware() override { firmware_.state = Firmware::State::kProven; }
    size_t firmware_limit() override { return 0x1F0000; }
    bool start_firmware(size_t size) override;
    bool write_firmware(std::string_view piece) override;
    FirmwareResult finish_firmware() override;
    void cancel_firmware() override { slot_open_ = false; }
    void restart() override { restart_wanted_ = true; }
    std::string read_usb() override { return std::exchange(usb_input_, {}); }
    void write_usb(std::string_view data) override { usb_output_ += data; }

private:
    static constexpr uint32_t kScanMs = 1500;
    static constexpr uint32_t kConnectMs = 2000;

    const PcNetwork* find_network(const std::string& ssid) const;
    void start_firmware_slot();
    void pass_file_on();

    // 64 bits, so that everything measured with it survives the wrap of uptime_ms()
    uint64_t uptime_ms_ = 0;
    uint64_t time_set_at_ms_ = 0;
    std::optional<std::time_t> time_;
    std::map<std::string, std::string> stored_;
    bool storage_broken_ = false;
    bool reset_ = false;
    std::optional<int> writes_left_;
    int failing_write_ = -1;
    int writes_ = 0;
    std::vector<PcNetwork> networks_;
    std::string stored_ssid_;
    std::optional<uint64_t> scan_ends_at_ms_;
    std::optional<uint64_t> attempt_ends_at_ms_;
    std::string attempted_ssid_;
    std::string attempted_password_;
    std::optional<bool> online_;  // otherwise the stored network decides
    Server server_;
    std::optional<Answer> answer_;  // of the running request
    uint32_t answer_time_ms_ = 1000;
    uint64_t answered_at_ms_ = 0;
    uint32_t random_ = 0;
    std::optional<Hotspot> hotspot_;
    bool hotspot_works_ = true;
    bool servers_work_ = true;
    bool sends_much_ = false;
    Firmware firmware_{"unreleased", Firmware::State::kProven};
    std::string proven_version_ = firmware_.version;
    std::string free_slot_;
    bool slot_open_ = false;
    bool switched_ = false;  // the free slot is the one to start next
    std::optional<size_t> slot_works_until_;
    bool slot_damages_ = false;
    bool restart_wanted_ = false;
    bool file_announced_ = false;  // by the request that waits for the app
    std::string file_;  // from the browser
    size_t file_sent_ = 0;
    size_t file_stop_ = 0;
    WebReceiver* file_receiver_ = nullptr;
    std::optional<WebRequest> web_request_;
    std::optional<WebResponse> web_response_;
    Touch touch_;
    int looks_at_touch_ = 0;
    bool rotated_ = false;
    int light_ = 0;
    int backlight_ = 0;
    std::string usb_input_;
    std::string usb_output_;
    Color led_{};
    uint32_t revision_ = 0;
    std::array<uint16_t, kScreenWidth * kScreenHeight> pixels_{};
};

}  // namespace tonnenticker
