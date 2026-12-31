#include "text_input.h"

#include <algorithm>

#include "icons.h"
#include "platform.h"
#include "widgets.h"

namespace tonnenticker {

namespace {

constexpr int kHeaderHeight = 52;
constexpr int kSuggestionsHeight = 36;
constexpr uint32_t kSuggestionColor = 0xDCE9F1;
constexpr uint32_t kProblemColor = 0xB3261E;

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
    lv_textarea_set_max_length(field, options.max_length);
    lv_textarea_set_text(field, options.text.c_str());
    lv_textarea_set_password_mode(field, options.secret);
    return field;
}

}  // namespace

TextInput::TextInput(lv_obj_t* parent, const Options& options, Language language,
                     const Actions& actions)
    : caption_text_(options.caption),
      actions_(actions),
      caption_(lv_label_create(parent)),
      field_(create_field(parent, options)),
      keyboard_(parent, kHeaderHeight + (options.suggestions ? kSuggestionsHeight : 0), language,
                options.layout == Keyboard::Layout::kName && !options.text.empty()
                    ? Keyboard::Layout::kText
                    : options.layout,
                options.confirm,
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
    reset_caption();
    if (options.suggestions) {
        suggestions_ = add_box(
            parent, area(0, kHeaderHeight, kScreenWidth, kSuggestionsHeight), kStreet);
        lv_obj_add_event_cb(
            suggestions_,
            [](lv_event_t* event) {
                const auto index =
                    reinterpret_cast<intptr_t>(lv_obj_get_user_data(lv_event_get_target_obj(event)));
                static_cast<TextInput*>(lv_event_get_user_data(event))
                    ->actions_.suggestion(static_cast<int>(index));
            },
            LV_EVENT_CLICKED, this);
    }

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
    reset_caption();
    actions_.change();
}

void TextInput::reset_caption() {
    lv_label_set_text(caption_, caption_text_.c_str());
    lv_obj_set_style_text_color(caption_, lv_color_hex(kInk), 0);
}

void TextInput::show_problem(const char* problem) {
    lv_label_set_text(caption_, problem);
    lv_obj_set_style_text_color(caption_, lv_color_hex(kProblemColor), 0);
}

void TextInput::show_suggestions(const std::vector<std::string>& suggestions) {
    lv_obj_clean(suggestions_);
    constexpr int kMoreWidth = 46;
    constexpr int kHeight = kSuggestionsHeight - 2;
    const auto add = [&](int x, int width, int index, const char* text) {
        lv_obj_t* button = add_button(suggestions_, area(x, 2, width, kHeight), kSuggestionColor);
        lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<intptr_t>(index)));
        add_text(button, area(4, 0, width - 8, kHeight), {text},
                 {&font_condensed_17, &font_condensed_14, &font_condensed_12}, kInk,
                 LV_TEXT_ALIGN_CENTER);
    };
    const int shown = std::min<int>(suggestions.size(), 2);
    if (shown == 0) return;
    const int others = static_cast<int>(suggestions.size()) - shown;
    const int right = kScreenWidth - 1 - (others > 0 ? kMoreWidth + 2 : 0);
    const int width = (right - 1 - (shown - 1) * 2) / shown;
    for (int i = 0; i < shown; ++i) add(1 + i * (width + 2), width, i, suggestions[i].c_str());
    if (others > 0) {
        add(right + 2, kMoreWidth, kMore, ("+" + std::to_string(others)).c_str());
    }
}

void TextInput::show_hint(const char* hint) {
    lv_obj_clean(suggestions_);
    add_text(suggestions_, area(8, 0, kScreenWidth - 16, kSuggestionsHeight), {hint},
             {&font_condensed_14}, kSoftOnStreet, LV_TEXT_ALIGN_CENTER);
}

void TextInput::toggle_secret() {
    const bool secret = !lv_textarea_get_password_mode(field_);
    lv_textarea_set_password_mode(field_, secret);
    lv_label_set_text(eye_, secret ? kIconShow : kIconHide);
}

}  // namespace tonnenticker
