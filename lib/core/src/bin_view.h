#pragma once

#include <lvgl.h>

#include "schedule.h"

namespace tonnenticker {

constexpr int kHugeBinSize = 88;
constexpr int kLargeBinSize = 72;
constexpr int kSmallBinSize = 30;
constexpr int kBadgeSize = 15;

// An illustrated bin in the colour 0xRRGGBB, as wide and high as one of the three sizes above.
lv_obj_t* create_bin(lv_obj_t* parent, WasteType type, uint32_t color, int size);

// Only the symbol on a coloured square, for places too small for a bin.
lv_obj_t* create_badge(lv_obj_t* parent, WasteType type, uint32_t color);

}  // namespace tonnenticker
