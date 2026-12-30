#include "device_platform.h"

#include <Arduino.h>

namespace tonnenticker {

namespace {

// The clock starts in 1970. Anything before this date means it was never set.
constexpr std::time_t kFirstPlausibleTime = 1767225600;  // 2026-01-01

}  // namespace

void DevicePlatform::begin() {
    display_.init();
    display_.setRotation(Display::kLandscape);
    display_.setBrightness(255);
}

uint32_t DevicePlatform::uptime_ms() { return millis(); }

std::optional<std::time_t> DevicePlatform::utc_time() {
    const std::time_t now = std::time(nullptr);
    if (now < kFirstPlausibleTime) return std::nullopt;
    return now;
}

// Nothing is stored on the board yet.
bool DevicePlatform::load(const char*, const Receiver&) { return false; }

std::optional<Point> DevicePlatform::touch() {
    int32_t x = 0;
    int32_t y = 0;
    if (!display_.getTouch(&x, &y)) return std::nullopt;
    return Point{constrain(static_cast<int>(x), 0, kScreenWidth - 1),
                 constrain(static_cast<int>(y), 0, kScreenHeight - 1)};
}

void DevicePlatform::draw(const Area& area, const uint16_t* pixels) {
    // rgb565_t is native-endian; LovyanGFX swaps the bytes for the panel.
    display_.pushImage(area.x, area.y, area.width, area.height,
                       reinterpret_cast<const lgfx::rgb565_t*>(pixels));
}

}  // namespace tonnenticker
