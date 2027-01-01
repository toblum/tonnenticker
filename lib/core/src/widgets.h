#pragma once

// Building blocks shared by the views of the main screen.

#include <lvgl.h>

#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

#include "images/bin_images.h"
#include "schedule.h"
#include "texts.h"

namespace tonnenticker {

constexpr uint32_t kKerb = 0xB9C3CA;
constexpr uint32_t kStreet = 0x2B3743;
constexpr uint32_t kCard = 0xF7F5F0;
constexpr uint32_t kInk = 0x18222C;
constexpr uint32_t kSoftInk = 0x445664;
constexpr uint32_t kOnStreet = 0xFFFFFF;
constexpr uint32_t kSoftOnStreet = 0xB4C2CD;
constexpr uint32_t kDoneGreen = 0x1C8240;
constexpr uint32_t kWarningRed = 0xB3261E;  // for problems and what cannot be undone
constexpr uint32_t kSky = 0xDCE9F1;
constexpr uint32_t kHouses = 0x9DB7C6;

constexpr int kMargin = 4;
constexpr int kIconButtonSize = 46;
constexpr int kNamesHeight = 34;
constexpr size_t kMaxLargeBins = 4;

// x, y, width, height
lv_area_t area(int x, int y, int width, int height);

lv_obj_t* add_box(lv_obj_t* parent, const lv_area_t& area, uint32_t color, int radius = 0);

// A box to tap. Its clicks reach the parent, too.
lv_obj_t* add_button(lv_obj_t* parent, const lv_area_t& area, uint32_t color);

// One of the characters in icons.h, centred.
void add_icon_label(lv_obj_t* parent, const lv_area_t& box, const char* icon);

// Without a background, for the corners of the screen. The icon is its first child.
lv_obj_t* add_icon_button(lv_obj_t* parent, int x, int y, const char* icon);

// A small gear in the corner: a tap anywhere on the screen leads to the settings.
void add_settings_hint(lv_obj_t* parent);

// Stands on `bottom`.
void add_silhouette(lv_obj_t* parent, const image_layer_t& layer, int x, int bottom,
                    uint32_t color);

// The street with its kerb. Everything on the kerb stands on `top` - 1.
void add_street(lv_obj_t* parent, int top);

// The houses and the street in front of them, by day. The sky is the background of `parent`.
void add_scenery(lv_obj_t* parent, int street_top);

// Uses the first text that fits in one of the fonts, both best first, vertically centred.
void add_text(lv_obj_t* parent, const lv_area_t& box, std::initializer_list<const char*> texts,
              std::initializer_list<const lv_font_t*> fonts, uint32_t color,
              lv_text_align_t align = LV_TEXT_ALIGN_LEFT);

// The first font in which the text fits without breaking a word apart, or null.
const lv_font_t* best_font(const std::string& text, std::initializer_list<const lv_font_t*> fonts,
                           int width, int height);

BinName name_of(const Bin& bin, const Texts& text);

void add_badge_row(lv_obj_t* parent, const lv_area_t& box, const Bin& bin, const Texts& text);
void add_more_row(lv_obj_t* parent, const lv_area_t& box, size_t count, const Texts& text);

// The bins next to each other on the kerb with their names on the street below. More than
// kMaxLargeBins are listed instead, starting at `list_top`.
void add_bins(lv_obj_t* parent, const std::vector<Bin>& bins, int street_top, int bin_size,
              int list_top, const Texts& text);

void add_check(lv_obj_t* parent, const image_layer_t& check, int x, int y, uint32_t color);

// Lets a tap on the object mark the collection of that day as done or open again. The parent
// receives the click, see toggled_day().
void make_toggle(lv_obj_t* object, Day day);
std::optional<Day> toggled_day(lv_event_t* click);

}  // namespace tonnenticker
