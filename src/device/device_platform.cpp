#include "device_platform.h"

#include <Arduino.h>
#include <esp_task_wdt.h>

#include <string>

#include "factory_reset.h"
#include "test_fault.h"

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
    firmware_.begin();

    display_.init();
    display_.setBrightness(0);  // the app turns it on, at night not brighter than necessary
    display_.setRotation(Display::kLandscape);
    display_.clear();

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

void DevicePlatform::restart() { esp_restart(); }

bool DevicePlatform::start_hotspot(const std::string& ssid, const std::string& password) {
    hotspot_ = wifi_.start_hotspot(ssid, password);
    return hotspot_;
}

void DevicePlatform::stop_hotspot() {
    close_servers();
#ifdef TONNENTICKER_DEV
    other_web_server_.reset();
    other_dns_.reset();
#endif
    wifi_.stop_hotspot();
    hotspot_ = false;
}

void DevicePlatform::close_servers() {
    web_server_.reset();
    dns_.reset();
    local_name_.reset();
    web_address_.clear();
}

// Here and not at the start, because the address may take a moment to be available. Never both for the
// hotspot and for the network at home: the connections of two web servers would need too much memory.
void DevicePlatform::open_servers() {
    const std::string address = hotspot_ ? kHotspotAddress : wifi_.address();
    if (address != web_address_) close_servers();
    if (address.empty()) return;
    web_address_ = address;
    const std::string netmask = hotspot_ ? "255.255.255.0" : wifi_.netmask();
    if (!web_server_) web_server_ = WebServer::open(address.c_str(), kWebPort, netmask.c_str());
    if (hotspot_) {
        if (!dns_) dns_ = HotspotDns::open(address.c_str(), kDnsPort);
        return;
    }
    if (local_name_) return;
    if (local_number_ == 0) {
        local_number_ = 1;
        load("local_number", [this](std::string_view digit) { local_number_ = digit[0] - '0'; });
    }
    local_name_ = LocalName::open(address, netmask, local_number_);
}

bool DevicePlatform::serve_web(const WebHandler& handler) {
#ifdef TONNENTICKER_DEV
    if (has_fault(Fault::kNoWebServer)) return false;
#endif
    open_servers();
    if (web_server_) web_server_->poll(millis(), handler);
    if (dns_) dns_->poll();
    if (local_name_) {
        local_name_->poll(millis());
        // Kept, so that two devices do not swap their names after a power cut.
        if (!local_name_->name().empty() && local_name_->number() != local_number_) {
            local_number_ = local_name_->number();
            save("local_number", std::to_string(local_number_));
        }
    }
#ifdef TONNENTICKER_DEV
    if (other_web_server_) other_web_server_->poll(millis(), handler);
    if (other_dns_) other_dns_->poll();
#endif
    return web_server_ && (dns_ || !hotspot_);
}

std::optional<HomeAddress> DevicePlatform::home_address() {
    if (hotspot_ || web_address_.empty()) return std::nullopt;
    return HomeAddress{local_name_ ? local_name_->name() : "", web_address_};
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

Touch DevicePlatform::touch() {
#ifdef TONNENTICKER_DEV
    if (simulated_touch_) {
        // Through the same conversion as the touch chip, which counts in portrait
        lgfx::touch_point_t raw;
        raw.x = kScreenHeight - 1 - simulated_touch_->point.y;
        raw.y = simulated_touch_->point.x;
        display_.convertRawXY(&raw);
        return {simulated_touch_->finger, {raw.x, raw.y}};
    }
#endif
    int32_t x = 0;
    int32_t y = 0;
    const bool touched = display_.getTouch(&x, &y);
    if (!touched) {
        // The driver also says so when it could not ask. Only a count of zero means that the finger
        // has left, unless the chip has been silent for long.
        const bool unknown = touched_ && millis() - touched_at_ms_ < kLongestSilenceMs &&
                             display_.count_fingers() != 0;
        if (unknown) return {Touch::Finger::kUnknown};
        touched_ = false;
        return {};
    }
#ifdef TONNENTICKER_DEV
    if (report_touches_ && !touched_) Serial.printf("Touch: %ld %ld\n", x, y);
#endif
    touched_at_ms_ = millis();
    touched_ = true;
    return {Touch::Finger::kThere, {constrain(static_cast<int>(x), 0, kScreenWidth - 1),
                                    constrain(static_cast<int>(y), 0, kScreenHeight - 1)}};
}

void DevicePlatform::draw(const Area& area, const uint16_t* pixels) {
    // rgb565_t is native-endian; LovyanGFX swaps the bytes for the panel.
    display_.pushImage(area.x, area.y, area.width, area.height,
                       reinterpret_cast<const lgfx::rgb565_t*>(pixels));
}

void DevicePlatform::set_rotated(bool rotated) {
    display_.setRotation(rotated ? (Display::kLandscape + 2) % 4 : Display::kLandscape);
}

void DevicePlatform::set_backlight(int level) { display_.setBrightness(level); }

int DevicePlatform::light() {
#ifdef TONNENTICKER_DEV
    if (simulated_light_) return *simulated_light_;
#endif
    // Single readings are noisy.
    constexpr int kReadings = 8;
    int sum = 0;
    for (int i = 0; i < kReadings; ++i) sum += analogRead(kLightSensorPin);
    return sum / kReadings;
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

int DevicePlatform::backlight() { return (ledcRead(kBacklightPin) * 255 + 256) / 512; }

void DevicePlatform::read_row(int y, uint16_t* pixels) {
    const int rotation = display_.getRotation();
    display_.setRotation(Display::kLandscape);
    display_.readRect(0, y, kScreenWidth, 1, reinterpret_cast<lgfx::rgb565_t*>(pixels));
    display_.setRotation(rotation);
}
#endif

}  // namespace tonnenticker
