#include "device_platform.h"

#include <Arduino.h>
#include <esp_task_wdt.h>

#include <string>

#include "factory_reset.h"

namespace tonnenticker {

namespace {

constexpr int kLedFrequency = 5000;
constexpr int kWebPort = 80;
constexpr int kDnsPort = 53;
// A task that keeps a core busy for this long is stuck, and the board restarts. The default of 5 s is
// about what it takes to check certificates with elliptic curves, like those of OpenPLZ.
constexpr uint32_t kLongestWorkMs = 20000;
// After so long without an answer from the touch chip the finger counts as lifted.
constexpr uint32_t kLongestSilenceMs = 20000;

// Neither the settings nor the language can be read at this moment, and LVGL does not run yet.
void show_storage_failure(Display& display) {
    display.init();
    display.setRotation(Display::kLandscape);
    display.setBrightness(255);
    display.setTextDatum(textdatum_t::middle_center);
    display.setTextSize(2);
    int y = 60;
    for (const char* line : {"Speicher nicht lesbar", "Bitte Stecker ziehen", "und neu einstecken", "",
                             "Memory not readable", "Please unplug the", "device and try again"}) {
        display.drawString(line, kScreenWidth / 2, y);
        y += 22;
    }
}

}  // namespace

void DevicePlatform::begin() {
    carry_out_factory_reset([this] { show_storage_failure(display_); });
    const esp_task_wdt_config_t watchdog{kLongestWorkMs, /*idle_core_mask=*/1 << 0,
                                         /*trigger_panic=*/true};
    esp_task_wdt_reconfigure(&watchdog);
    for (const int pin : {kLedRedPin, kLedGreenPin, kLedBluePin}) {
        ledcAttach(pin, kLedFrequency, 8);
        ledcOutputInvert(pin, kLedActiveLow);
    }
    set_led({0, 0, 0});
    storage_.begin("tonnenticker");

    display_.init();
    display_.setRotation(Display::kLandscape);
    display_.setBrightness(255);

    wifi_.begin();
    NetworkClock::begin();
}

uint32_t DevicePlatform::uptime_ms() {
#ifdef TONNENTICKER_DEV
    return millis() + skipped_ms_;
#else
    return millis();
#endif
}

bool DevicePlatform::load(const char* key, const Receiver& receiver) {
    if (!storage_.isKey(key)) return false;
    std::string value(storage_.getBytesLength(key), '\0');
    storage_.getBytes(key, &value[0], value.size());
    receiver(value);
    return true;
}

bool DevicePlatform::save(const char* key, std::string_view value) {
    if (value.empty()) return !storage_.isKey(key) || storage_.remove(key);  // cannot be stored
    return storage_.putBytes(key, value.data(), value.size()) == value.size();
}

bool DevicePlatform::factory_reset() {
    if (!request_factory_reset()) return false;
    esp_restart();
}

bool DevicePlatform::start_hotspot(const std::string& ssid, const std::string& password) {
    hotspot_ = wifi_.start_hotspot(ssid, password);
    return hotspot_;
}

void DevicePlatform::stop_hotspot() {
    web_server_.reset();
    dns_.reset();
#ifdef TONNENTICKER_DEV
    other_web_server_.reset();
    other_dns_.reset();
#endif
    wifi_.stop_hotspot();
    hotspot_ = false;
}

bool DevicePlatform::serve_web(const WebHandler& handler) {
    if (!hotspot_) return false;
    // Here and not at the start, because the address may take a moment to be available.
    if (!web_server_) web_server_ = WebServer::open(kHotspotAddress, kWebPort);
    if (!dns_) dns_ = HotspotDns::open(kHotspotAddress, kDnsPort);
    if (web_server_) web_server_->poll(millis(), handler);
    if (dns_) dns_->poll();
#ifdef TONNENTICKER_DEV
    if (other_web_server_) other_web_server_->poll(millis(), handler);
    if (other_dns_) other_dns_->poll();
#endif
    return web_server_ && dns_;
}

bool DevicePlatform::start_http(const HttpRequest& request) {
#ifdef TONNENTICKER_DEV
    if (!stand_in_.empty()) {
        HttpRequest other = request;
        const size_t path = other.url.find('/', std::string("https://").size());
        other.url = stand_in_ + (path == std::string::npos ? "" : other.url.substr(path));
        return http_.start(other);
    }
#endif
    return http_.start(request);
}

std::optional<Point> DevicePlatform::touch() {
#ifdef TONNENTICKER_DEV
    if (simulated_touch_) return simulated_touch_;
#endif
    int32_t x = 0;
    int32_t y = 0;
    const bool touched = display_.getTouch(&x, &y);
    if (!touched) {
        // The driver also says so when it could not ask. Only an answer means that the finger has
        // left, unless the chip has been silent for long.
        const bool unknown = last_touch_ && millis() - touched_at_ms_ < kLongestSilenceMs &&
                             !display_.touch_chip_id();
        if (!unknown) last_touch_.reset();
        return last_touch_;
    }
#ifdef TONNENTICKER_DEV
    if (report_touches_ && !last_touch_) Serial.printf("Touch: %ld %ld\n", x, y);
#endif
    touched_at_ms_ = millis();
    last_touch_ = Point{constrain(static_cast<int>(x), 0, kScreenWidth - 1),
                        constrain(static_cast<int>(y), 0, kScreenHeight - 1)};
    return last_touch_;
}

void DevicePlatform::draw(const Area& area, const uint16_t* pixels) {
    // rgb565_t is native-endian; LovyanGFX swaps the bytes for the panel.
    display_.pushImage(area.x, area.y, area.width, area.height,
                       reinterpret_cast<const lgfx::rgb565_t*>(pixels));
}

void DevicePlatform::set_led(Color color) {
    ledcWrite(kLedRedPin, color.red);
    ledcWrite(kLedGreenPin, color.green);
    ledcWrite(kLedBluePin, color.blue);
}

std::string DevicePlatform::read_usb() {
    std::string data;
    while (Serial.available() > 0) data += static_cast<char>(Serial.read());
#ifdef TONNENTICKER_DEV
    usb_copy_ += data;
#endif
    return data;
}

void DevicePlatform::write_usb(std::string_view data) {
    Serial.write(reinterpret_cast<const uint8_t*>(data.data()), data.size());
}

int DevicePlatform::light() { return analogRead(kLightSensorPin); }

#ifdef TONNENTICKER_DEV
void DevicePlatform::serve_also_at(const std::string& address, int web_port, int dns_port) {
    other_web_server_.reset();
    other_dns_.reset();
    other_web_server_ = WebServer::open(address.c_str(), web_port);
    other_dns_ = HotspotDns::open(address.c_str(), dns_port);
}

Color DevicePlatform::led() {
    const auto read = [](int pin) { return static_cast<uint8_t>(ledcRead(pin)); };
    return {read(kLedRedPin), read(kLedGreenPin), read(kLedBluePin)};
}

void DevicePlatform::read_row(int y, uint16_t* pixels) {
    display_.readRect(0, y, kScreenWidth, 1, reinterpret_cast<lgfx::rgb565_t*>(pixels));
}
#endif

}  // namespace tonnenticker
