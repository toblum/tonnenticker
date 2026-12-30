#pragma once

#include <cstdint>
#include <vector>

#include "platform.h"

namespace tonnenticker {

// Turns a colour made for the screen into one that an RGB LED shows as the same hue.
Color led_color(Color screen_color);

// The light at a moment: one soft pulse per colour, one after the other, forever.
Color led_pulse(const std::vector<Color>& colors, uint32_t elapsed_ms, int brightness_percent);

}  // namespace tonnenticker
