#include "device_platform.h"

#include <Arduino.h>

#include <string>

namespace tonnenticker {

namespace {

// The clock starts in 1970. Anything before this date means it was never set.
constexpr std::time_t kFirstPlausibleTime = 1767225600;  // 2026-01-01

constexpr int kLedFrequency = 5000;

}  // namespace

void DevicePlatform::begin() {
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
}

uint32_t DevicePlatform::uptime_ms() { return millis(); }

std::optional<std::time_t> DevicePlatform::utc_time() {
    const std::time_t now = std::time(nullptr);
    if (now < kFirstPlausibleTime) return std::nullopt;
    return now;
}

bool DevicePlatform::load(const char* key, const Receiver& receiver) {
    if (!storage_.isKey(key)) return false;
    std::string value(storage_.getBytesLength(key), '\0');
    storage_.getBytes(key, &value[0], value.size());
    receiver(value);
    return true;
}

void DevicePlatform::save(const char* key, std::string_view value) {
    if (value.empty()) {  // cannot be stored
        if (storage_.isKey(key)) storage_.remove(key);
        return;
    }
    storage_.putBytes(key, value.data(), value.size());
}

std::optional<Point> DevicePlatform::touch() {
#ifdef TONNENTICKER_DEV
    if (simulated_touch_) return simulated_touch_;
#endif
    int32_t x = 0;
    int32_t y = 0;
    const bool touched = display_.getTouch(&x, &y);
#ifdef TONNENTICKER_DEV
    if (touched && !was_touched_) Serial.printf("Touch: %ld %ld\n", x, y);
    was_touched_ = touched;
#endif
    if (!touched) return std::nullopt;
    return Point{constrain(static_cast<int>(x), 0, kScreenWidth - 1),
                 constrain(static_cast<int>(y), 0, kScreenHeight - 1)};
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

int DevicePlatform::light() { return analogRead(kLightSensorPin); }

#ifdef TONNENTICKER_DEV
Color DevicePlatform::led() {
    const auto read = [](int pin) { return static_cast<uint8_t>(ledcRead(pin)); };
    return {read(kLedRedPin), read(kLedGreenPin), read(kLedBluePin)};
}

void DevicePlatform::read_row(int y, uint16_t* pixels) {
    display_.readRect(0, y, kScreenWidth, 1, reinterpret_cast<lgfx::rgb565_t*>(pixels));
}
#endif

}  // namespace tonnenticker
