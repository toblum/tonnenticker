#include "text_input.h"

#include <utility>

#include "icons.h"
#include "platform.h"
#include "widgets.h"

namespace tonnenticker {

namespace {

constexpr int kHeaderHeight = kScreenHeight - Keyboard::kHeight;
constexpr uint32_t kProblemColor = 0xB3261E;
constexpr size_t kLongestText = 100;

lv_obj_t* create_field(lv_obj_t* parent, const TextInput::Options& options) {
    lv_obj_t* field = lv_textarea_create(parent);
    lv_obj_remove_style_all(field);
    lv_textarea_set_one_line(field, true);
    lv_obj_set_scrollbar_mode(field, LV_SCROLLBAR_MODE_OFF);
    const int right = options.secret ? kIconButtonSize : kMargin;
    lv_obj_set_pos(field, kIconButtonSize, 18);
    lv_obj_set_size(field, kScreenWidth - kIconButtonSize - right, 32);
    lv_obj_set_style_bg_opa(field, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(field, lv_color_hex(kCard), 0);
    lv_obj_set_style_radius(field, 6, 0);
    lv_obj_set_style_pad_hor(field, 7, 0);
    lv_obj_set_style_text_font(field, &font_condensed_22, 0);
    lv_obj_set_style_text_color(field, lv_color_hex(kInk), 0);
    lv_obj_set_style_border_side(field, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
    lv_obj_set_style_border_width(field, 2, LV_PART_CURSOR);
    lv_obj_set_style_border_color(field, lv_color_hex(kDoneGreen), LV_PART_CURSOR);
    lv_textarea_set_max_length(field, kLongestText);
    lv_textarea_set_text(field, options.text.c_str());
    lv_textarea_set_password_mode(field, options.secret);
    return field;
}

}  // namespace

TextInput::TextInput(lv_obj_t* parent, const Options& options, Language language, Actions actions)
    : caption_text_(options.caption),
      actions_(std::move(actions)),
      caption_(lv_label_create(parent)),
      field_(create_field(parent, options)),
      keyboard_(parent, kHeaderHeight, language, options.confirm,
                {[this](const char* character) {
                     lv_textarea_add_text(field_, character);
                     changed();
                 },
                 [this] {
                     lv_textarea_delete_char(field_);
                     changed();
                 },
                 [this] { actions_.confirm(); }}) {
    lv_obj_set_style_text_font(caption_, &font_condensed_14, 0);
    lv_obj_set_pos(caption_, kIconButtonSize + 2, 1);
    lv_obj_set_size(caption_, kScreenWidth - kIconButtonSize - 2 - kMargin,
                    lv_font_get_line_height(&font_condensed_14));
    lv_label_set_long_mode(caption_, LV_LABEL_LONG_MODE_DOTS);
    changed();

    lv_obj_t* back = add_icon_button(parent, 0, (kHeaderHeight - kIconButtonSize) / 2, kIconBack);
    lv_obj_add_event_cb(
        back,
        [](lv_event_t* event) {
            static_cast<TextInput*>(lv_event_get_user_data(event))->actions_.back();
        },
        LV_EVENT_CLICKED, this);
    if (!options.secret) return;
    lv_obj_t* button =
        add_icon_button(parent, kScreenWidth - kIconButtonSize, kHeaderHeight - kIconButtonSize,
                        kIconShow);
    eye_ = lv_obj_get_child(button, 0);
    lv_obj_add_event_cb(
        button,
        [](lv_event_t* event) {
            static_cast<TextInput*>(lv_event_get_user_data(event))->toggle_secret();
        },
        LV_EVENT_CLICKED, this);
}

void TextInput::changed() {
    lv_label_set_text(caption_, caption_text_.c_str());
    lv_obj_set_style_text_color(caption_, lv_color_hex(kInk), 0);
}

void TextInput::show_problem(const char* problem) {
    lv_label_set_text(caption_, problem);
    lv_obj_set_style_text_color(caption_, lv_color_hex(kProblemColor), 0);
}

void TextInput::toggle_secret() {
    const bool secret = !lv_textarea_get_password_mode(field_);
    lv_textarea_set_password_mode(field_, secret);
    lv_label_set_text(eye_, secret ? kIconShow : kIconHide);
}

}  // namespace tonnenticker
