#include "setup_pages.h"

#include "bin_view.h"

namespace tonnenticker {

namespace {

constexpr uint32_t kSky = 0xDCE9F1;
constexpr uint32_t kHouses = 0x9DB7C6;

void set_action(lv_obj_t* button, int action) {
    lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<intptr_t>(action)));
}

}  // namespace

lv_obj_t* create_pages(lv_obj_t* parent, int* tapped) {
    lv_obj_t* root = add_box(parent, area(0, 0, kScreenWidth, kScreenHeight), kSky);
    lv_obj_add_event_cb(
        root,
        [](lv_event_t* event) {
            lv_obj_t* object = lv_event_get_target_obj(event);
            const auto action = reinterpret_cast<intptr_t>(lv_obj_get_user_data(object));
            if (action == kNoAction) return;
            *static_cast<int*>(lv_event_get_user_data(event)) = static_cast<int>(action);
        },
        LV_EVENT_CLICKED, tapped);
    return root;
}

lv_obj_t* add_action_button(lv_obj_t* parent, const lv_area_t& area, int action, const char* text,
                            uint32_t color) {
    lv_obj_t* button = add_button(parent, area, color);
    set_action(button, action);
    if (text) {
        constexpr int kLineHeight = 30;  // rather small than in two lines
        add_text(button, tonnenticker::area(4, (lv_area_get_height(&area) - kLineHeight) / 2,
                                            lv_area_get_width(&area) - 8, kLineHeight),
                 {text}, {&font_condensed_22, &font_condensed_17, &font_condensed_14},
                 color == kDoneGreen ? kOnStreet : kInk, LV_TEXT_ALIGN_CENTER);
    }
    return button;
}

void add_header(lv_obj_t* root, const char* title) {
    add_text(root, area(kIconButtonSize + 4, 0, kScreenWidth - 2 * kIconButtonSize - 8,
                        kHeaderHeight),
             {title}, {&font_condensed_22}, kInk, LV_TEXT_ALIGN_CENTER);
}

void add_header_button(lv_obj_t* root, int x, const char* icon, int action) {
    set_action(add_icon_button(root, x, 0, icon), action);
}

lv_obj_t* add_list(lv_obj_t* root) {
    lv_obj_t* list = add_box(
        root, area(0, kHeaderHeight, kScreenWidth, kScreenHeight - kHeaderHeight), kStreet);
    lv_obj_set_clickable(list, true);
    lv_obj_set_event_bubble(list, true);  // for the rows on it
    lv_obj_set_scrollable(list, true);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_style_pad_bottom(list, kMargin, 0);
    lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(list, lv_color_hex(kSoftOnStreet), LV_PART_SCROLLBAR);
    return list;
}

lv_obj_t* add_list_row(lv_obj_t* list, int top, int action, const char* text, int text_left) {
    lv_obj_t* row = add_action_button(
        list, area(kMargin, top, kScreenWidth - 3 * kMargin, kRowHeight - kMargin), action,
        nullptr);
    add_text(row, area(text_left, 0, 272 - text_left, kRowHeight - kMargin), {text},
             {&font_condensed_17, &font_condensed_14}, kInk);
    return row;
}

void add_scenery(lv_obj_t* root) {
    add_silhouette(root, houses_image, houses_image.x, kStreetTop - 5, kHouses);
    add_street(root, kStreetTop);
}

void add_message(lv_obj_t* root, const char* title, const std::string& subject,
                 const char* details) {
    add_scenery(root);
    add_text(root, area(10, 0, kScreenWidth - 20, 46), {title},
             {&font_headline, &font_condensed_22}, kInk);
    add_text(root, area(10, 46, kScreenWidth - 20, 24), {printable(subject).c_str()},
             {&font_condensed_22, &font_condensed_17, &font_condensed_14}, kInk);
    add_text(root, area(10, 72, kScreenWidth - 20, 42), {details},
             {&font_condensed_17, &font_condensed_14}, kInk);
}

void add_choice(lv_obj_t* root, int left_action, const char* left, int right_action,
                const char* right) {
    add_action_button(root, area(kMargin, kButtonTop, kHalfWidth, kButtonHeight), left_action,
                      left);
    add_action_button(root, area(2 * kMargin + kHalfWidth, kButtonTop, kHalfWidth, kButtonHeight),
                      right_action, right, kDoneGreen);
}

void add_rolling_bin(lv_obj_t* root) {
    lv_obj_t* bin = create_bin(root, WasteType::kPaper, kLargeBinSize);
    lv_obj_set_y(bin, kStreetTop - 1 - kLargeBinSize);
    lv_anim_t roll;
    lv_anim_init(&roll);
    lv_anim_set_var(&roll, bin);
    lv_anim_set_exec_cb(&roll, [](void* object, int32_t x) {
        lv_obj_set_x(static_cast<lv_obj_t*>(object), x);
    });
    lv_anim_set_values(&roll, -kLargeBinSize, kScreenWidth);
    lv_anim_set_duration(&roll, 4000);
    lv_anim_set_repeat_count(&roll, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&roll);
}

const char* describe(InputProblem problem, const Texts& text) {
    switch (problem) {
        case InputProblem::kSsidMissing: return text.ssid_missing;
        case InputProblem::kSsidTooLong: return text.ssid_too_long;
        case InputProblem::kPasswordTooShort: return text.password_too_short;
        case InputProblem::kPasswordTooLong: return text.password_too_long;
        case InputProblem::kZipInvalid: return text.zip_invalid;
        case InputProblem::kCityMissing: return text.city_missing;
        case InputProblem::kCityTooLong: return text.city_too_long;
        case InputProblem::kStreetMissing: return text.street_missing;
        case InputProblem::kStreetTooLong: return text.street_too_long;
        case InputProblem::kHouseNumberTooLong: return text.house_number_too_long;
        case InputProblem::kNone: break;
    }
    return "";
}

// Names of networks can hold any bytes.
std::string printable(const std::string& text) {
    std::string result;
    for (size_t i = 0; i < text.size();) {
        const auto lead = static_cast<uint8_t>(text[i]);
        const size_t length = lead < 0x80 ? 1 : lead < 0xC0 ? 0 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        uint32_t letter = length == 1 ? lead : length ? lead & (0xFF >> (length + 1)) : 0;
        size_t end = i + 1;
        while (end < i + length && end < text.size() && (text[end] & 0xC0) == 0x80) {
            letter = letter << 6 | (text[end++] & 0x3F);
        }
        lv_font_glyph_dsc_t glyph;
        const bool known = end == i + length && letter >= ' ' &&
                           lv_font_get_glyph_dsc(&font_condensed_17, &glyph, letter, 0) &&
                           !glyph.is_placeholder;
        result += known ? text.substr(i, length) : "?";
        i = end;
    }
    return result;
}

}  // namespace tonnenticker
