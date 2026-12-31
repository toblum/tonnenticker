#include "led_signal.h"

#include <algorithm>
#include <cmath>

namespace tonnenticker {

namespace {

constexpr uint32_t kPulseMs = 3000;
constexpr float kPi = 3.14159265f;

// Green and blue look stronger than red at the same duty cycle.
constexpr float kGreenGain = 0.7f;
constexpr float kBlueGain = 0.85f;

uint8_t to_byte(float value) { return static_cast<uint8_t>(std::lround(value * 255)); }

}  // namespace

Color led_color(Color screen_color) {
    // Screen values are gamma-encoded, the duty cycle of an LED is not.
    const auto linear = [](uint8_t value) { return std::pow(value / 255.0f, 2.2f); };
    float red = linear(screen_color.red);
    float green = linear(screen_color.green);
    float blue = linear(screen_color.blue);

    const int strongest = std::max({screen_color.red, screen_color.green, screen_color.blue});
    const int weakest = std::min({screen_color.red, screen_color.green, screen_color.blue});
    const bool gray = (strongest - weakest) * 100 < strongest * 35;
    if (strongest < 64 || gray) {
        // An LED cannot be black or grey, so it shines white.
        red = green = blue = 1;
    } else {
        // The share of white that makes a colour pastel or brown would wash out the light.
        const float white = 0.7f * std::min({red, green, blue});
        const float peak = std::max({red, green, blue}) - white;
        red = (red - white) / peak;
        green = (green - white) / peak;
        blue = (blue - white) / peak;
    }
    return {to_byte(red), to_byte(green * kGreenGain), to_byte(blue * kBlueGain)};
}

Color led_pulse(const std::vector<Color>& colors, uint32_t elapsed_ms, int brightness_percent) {
    const Color& color = colors[elapsed_ms / kPulseMs % colors.size()];
    const float phase = static_cast<float>(elapsed_ms % kPulseMs) / kPulseMs;
    const float wave = (1 - std::cos(2 * kPi * phase)) / 2;
    // Squared, because the eye exaggerates differences in weak light.
    const float level = wave * wave * brightness_percent / 100;
    return {to_byte(color.red / 255.0f * level), to_byte(color.green / 255.0f * level),
            to_byte(color.blue / 255.0f * level)};
}

}  // namespace tonnenticker
