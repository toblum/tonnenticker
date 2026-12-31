#pragma once

#include <lvgl.h>

#include <optional>
#include <string>

namespace tonnenticker {

// Where to tap for a label or key with exactly this text, for the tests and the developer version.
// The point may lie outside the screen if the user would have to scroll.
std::optional<lv_point_t> locate(const std::string& text);

}  // namespace tonnenticker
