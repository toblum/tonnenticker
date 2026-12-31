#include "backlight.h"

#include <algorithm>
#include <cmath>

#include "calendar.h"

namespace tonnenticker {

namespace {

constexpr int kFull = 255;
// Still readable in a room that only seems dark to the sensor
constexpr int kDimmest = 32;
// Readings of the sensor, a smaller one means more light. Measured: 0 in daylight and near a lamp, 50
// to 90 in a lit room. In a dim room mostly the display itself counts: 390 at full brightness, 790 at
// the dimmest. Calculated from that, a dark room gives 530 at first and 1700 once the display is dim.
constexpr int kLitRoom = 100;
constexpr int kDarkRoom = 1500;

constexpr uint32_t kLookMs = 100;
// Longer than a pulse of the LED
constexpr uint32_t kWindowMs = 4000;

// From dark to full
constexpr float kSlowMs = 5000;
constexpr float kQuickMs = 400;

int level_for(int light) {
    const float darkness = std::log(static_cast<float>(std::clamp(light, kLitRoom, kDarkRoom)) / kLitRoom) /
                           std::log(static_cast<float>(kDarkRoom) / kLitRoom);
    return static_cast<int>(std::lround(kFull - darkness * (kFull - kDimmest)));
}

}  // namespace

bool is_night(const Settings& settings, std::optional<std::time_t> utc_time) {
    if (!settings.night_mode || !utc_time) return false;
    const int minute = local_time(*utc_time).minute;
    const int start = settings.night_start;
    const int end = settings.night_end;
    return start <= end ? start <= minute && minute < end : minute >= start || minute < end;
}

Backlight::Backlight(Platform& platform)
    : platform_(platform), room_level_(level_for(platform.light())), least_(kFull), most_(0),
      window_since_ms_(platform.uptime_ms()), looked_at_ms_(window_since_ms_),
      updated_at_ms_(window_since_ms_) {}

void Backlight::look_at_room() {
    const uint32_t now_ms = platform_.uptime_ms();
    if (now_ms - looked_at_ms_ < kLookMs) return;
    looked_at_ms_ = now_ms;
    const int level = level_for(platform_.light());
    least_ = std::min(least_, level);
    most_ = std::max(most_, level);
    if (now_ms - window_since_ms_ < kWindowMs) return;
    const int tolerance = room_level_ / 8;
    if (least_ > room_level_ + tolerance) room_level_ = least_;
    if (most_ < room_level_ - tolerance) room_level_ = most_;
    least_ = kFull;
    most_ = 0;
    window_since_ms_ = now_ms;
}

void Backlight::update(const Settings& settings, bool dark) {
    look_at_room();
    std::optional<int> wanted;
    if (dark) {
        wanted = 0;
    } else if (!settings.auto_brightness) {
        wanted = kFull * settings.brightness / 100;
    }
    if (wanted != wanted_) quick_ = true;
    wanted_ = wanted;

    const float goal = wanted.value_or(room_level_);
    const uint32_t passed_ms = platform_.uptime_ms() - updated_at_ms_;
    updated_at_ms_ += passed_ms;
    const float step = kFull * passed_ms / (quick_ ? kQuickMs : kSlowMs);
    level_ = shown_ ? std::clamp(goal, level_ - step, level_ + step) : goal;
    if (level_ == goal) quick_ = false;
    const int level = static_cast<int>(std::lround(level_));
    if (level == shown_) return;
    shown_ = level;
    platform_.set_backlight(level);
}

}  // namespace tonnenticker
