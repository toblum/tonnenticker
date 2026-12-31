#pragma once

#include <lvgl.h>

#include "schedule.h"

namespace tonnenticker {

constexpr int kHugeBinSize = 88;
constexpr int kLargeBinSize = 72;
constexpr int kSmallBinSize = 30;
constexpr int kBadgeSize = 15;

lv_color_t default_color(WasteType type);

// An illustrated bin, as wide and high as one of the three sizes above.
lv_obj_t* create_bin(lv_obj_t* parent, WasteType type, int size);

// Only the symbol on a coloured square, for places too small for a bin.
lv_obj_t* create_badge(lv_obj_t* parent, WasteType type);

}  // namespace tonnenticker
