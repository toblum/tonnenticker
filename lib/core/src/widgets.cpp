#include "widgets.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "bin_view.h"
#include "icons.h"
#include "platform.h"

namespace tonnenticker {

namespace {

lv_point_t text_size(const std::string& text, const lv_font_t* font, int max_width) {
    lv_point_t size;
    lv_text_get_size(&size, text.c_str(), font, 0, 0, max_width, LV_TEXT_FLAG_NONE);
    return size;
}

// Whether the text fits into the area without breaking a word apart.
bool fits(const std::string& text, const lv_font_t* font, int width, int height) {
    if (text_size(text, font, width).y > height) return false;
    for (size_t start = 0; start < text.size();) {
        const size_t end = std::min(text.find_first_of(" -", start), text.size());
        // The hyphen stays on the line, a space does not.
        const size_t length = end - start + (end < text.size() && text[end] == '-' ? 1 : 0);
        if (text_size(text.substr(start, length), font, LV_COORD_MAX).x > width) return false;
        start = end + 1;
    }
    return true;
}

// Too many to line up along the kerb. There is room for all known types.
void add_list(lv_obj_t* parent, const std::vector<Bin>& bins, int top, const Texts& text) {
    constexpr int kColumns = 3;
    constexpr int kRows = 5;
    constexpr int kRowHeight = 19;
    const size_t count = bins.size();
    lv_obj_t* panel =
        add_box(parent, area(kMargin, top, kScreenWidth - 2 * kMargin, kRows * kRowHeight + 6),
                kCard, 8);
    const size_t shown = count <= kColumns * kRows ? count : kColumns * kRows - 1;
    const auto cell = [](size_t index) {
        const int column = static_cast<int>(index) % kColumns;
        const int row = static_cast<int>(index) / kColumns;
        return area(6 + column * 101, 3 + row * kRowHeight, 97, kRowHeight);
    };
    for (size_t i = 0; i < shown; ++i) add_badge_row(panel, cell(i), bins[i], text);
    if (shown < count) add_more_row(panel, cell(shown), count - shown, text);
}

}  // namespace

lv_area_t area(int x, int y, int width, int height) {
    return {x, y, x + width - 1, y + height - 1};
}

lv_obj_t* add_box(lv_obj_t* parent, const lv_area_t& area, uint32_t color, int radius) {
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_clickable(box, false);
    lv_obj_set_scrollable(box, false);
    lv_obj_set_pos(box, area.x1, area.y1);
    lv_obj_set_size(box, lv_area_get_width(&area), lv_area_get_height(&area));
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(box, lv_color_hex(color), 0);
    lv_obj_set_style_radius(box, radius, 0);
    return box;
}

lv_obj_t* add_button(lv_obj_t* parent, const lv_area_t& area, uint32_t color) {
    lv_obj_t* button = add_box(parent, area, color, 8);
    lv_obj_set_clickable(button, true);
    lv_obj_set_event_bubble(button, true);
    lv_obj_set_style_bg_color(button, lv_color_hex(kSoftOnStreet), LV_STATE_PRESSED);
    return button;
}

void add_icon_label(lv_obj_t* parent, const lv_area_t& box, const char* icon) {
    lv_obj_t* label = lv_label_create(parent);
    const int line_height = lv_font_get_line_height(&font_icons);
    lv_obj_set_style_text_font(label, &font_icons, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(kInk), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(label, box.x1, box.y1 + (lv_area_get_height(&box) - line_height) / 2);
    lv_obj_set_size(label, lv_area_get_width(&box), line_height);
    lv_label_set_text(label, icon);
}

lv_obj_t* add_icon_button(lv_obj_t* parent, int x, int y, const char* icon) {
    lv_obj_t* button = add_button(parent, area(x, y, kIconButtonSize, kIconButtonSize), kCard);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
    add_icon_label(button, area(0, 0, kIconButtonSize, kIconButtonSize), icon);
    return button;
}

void add_settings_hint(lv_obj_t* parent) {
    add_icon_label(parent, area(kScreenWidth - 24, 1, 20, 20), kIconSettings);
}

void add_silhouette(lv_obj_t* parent, const image_layer_t& layer, int x, int bottom,
                    uint32_t color) {
    lv_obj_t* image = lv_image_create(parent);
    lv_image_set_src(image, layer.image);
    lv_obj_set_style_image_recolor(image, lv_color_hex(color), 0);
    lv_obj_set_pos(image, x, bottom - static_cast<int>(layer.image->header.h));
}

void add_street(lv_obj_t* parent, int top) {
    constexpr int kKerbHeight = 5;
    add_box(parent, area(0, top - kKerbHeight, kScreenWidth, kKerbHeight), kKerb);
    add_box(parent, area(0, top, kScreenWidth, kScreenHeight - top), kStreet);
}

void add_scenery(lv_obj_t* parent, int street_top) {
    lv_obj_set_style_bg_color(parent, lv_color_hex(kSky), 0);
    add_silhouette(parent, houses_image, houses_image.x, street_top - 5, kHouses);
    add_street(parent, street_top);
}

const lv_font_t* best_font(const std::string& text, std::initializer_list<const lv_font_t*> fonts,
                           int width, int height) {
    for (const lv_font_t* font : fonts) {
        if (fits(text, font, width, height)) return font;
    }
    return nullptr;
}

void add_text(lv_obj_t* parent, const lv_area_t& box, std::initializer_list<const char*> texts,
              std::initializer_list<const lv_font_t*> fonts, uint32_t color,
              lv_text_align_t align) {
    const int width = lv_area_get_width(&box);
    const int height = lv_area_get_height(&box);
    const char* text = nullptr;
    const lv_font_t* font = nullptr;
    for (const char* candidate : texts) {
        font = best_font(candidate, fonts, width, height);
        if (font) {
            text = candidate;
            break;
        }
    }

    lv_obj_t* label = lv_label_create(parent);
    int text_height;
    if (text) {
        text_height = text_size(text, font, width).y;
    } else {  // only possible with unknown names from the provider
        text = *(texts.end() - 1);
        font = *(fonts.end() - 1);
        const int line_height = lv_font_get_line_height(font);
        text_height =
            std::min<int>(text_size(text, font, width).y,
                          std::max(1, height / line_height) * line_height);
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    }
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_obj_set_pos(label, box.x1, box.y1 + (height - text_height) / 2);
    lv_obj_set_size(label, width, text_height);
    lv_label_set_text(label, text);
}

BinName name_of(const Bin& bin, const Texts& text) {
    if (bin.type == WasteType::kUnknown) return {bin.name.c_str(), bin.name.c_str()};
    return text.bins[static_cast<int>(bin.type)];
}

void add_badge_row(lv_obj_t* parent, const lv_area_t& box, const Bin& bin, const Texts& text) {
    lv_obj_t* badge = create_badge(parent, bin.type, bin.color);
    lv_obj_set_pos(badge, box.x1, box.y1 + (lv_area_get_height(&box) - kBadgeSize) / 2);
    lv_area_t name_box = box;
    name_box.x1 += kBadgeSize + 4;
    const BinName name = name_of(bin, text);
    add_text(parent, name_box, {name.full, name.brief}, {&font_condensed_14, &font_condensed_12},
             kInk);
}

void add_more_row(lv_obj_t* parent, const lv_area_t& box, size_t count, const Texts& text) {
    char more[32];
    std::snprintf(more, sizeof more, text.more_format, static_cast<int>(count));
    lv_area_t text_box = box;
    text_box.x1 += kBadgeSize + 4;
    add_text(parent, text_box, {more}, {&font_condensed_14, &font_condensed_12}, kSoftInk);
}

void add_bins(lv_obj_t* parent, const std::vector<Bin>& bins, int street_top, int bin_size,
              int list_top, const Texts& text) {
    if (bins.size() > kMaxLargeBins) {
        add_list(parent, bins, list_top, text);
        return;
    }
    const int width = (kScreenWidth - 2 * kMargin) / static_cast<int>(bins.size());
    int x = kMargin;
    for (const Bin& bin : bins) {
        lv_obj_t* view = create_bin(parent, bin.type, bin.color, bin_size);
        lv_obj_set_pos(view, x + (width - bin_size) / 2, street_top - 1 - bin_size);
        const BinName name = name_of(bin, text);
        add_text(parent, area(x + 2, street_top, width - 4, kNamesHeight), {name.full, name.brief},
                 {&font_condensed_22, &font_condensed_17, &font_condensed_14}, kOnStreet,
                 LV_TEXT_ALIGN_CENTER);
        x += width;
    }
}

void add_check(lv_obj_t* parent, const image_layer_t& check, int x, int y, uint32_t color) {
    add_silhouette(parent, check, x, y + static_cast<int>(check.image->header.h), color);
}

void make_toggle(lv_obj_t* object, Day day) {
    lv_obj_set_clickable(object, true);
    lv_obj_set_event_bubble(object, true);
    lv_obj_set_user_data(object, reinterpret_cast<void*>(static_cast<intptr_t>(day)));
}

std::optional<Day> toggled_day(lv_event_t* click) {
    lv_obj_t* object = lv_event_get_target_obj(click);
    if (object == lv_event_get_current_target_obj(click)) return std::nullopt;
    return static_cast<Day>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(object)));
}

}  // namespace tonnenticker
