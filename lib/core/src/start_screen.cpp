#include "start_screen.h"

#include <cstdio>

namespace tonnenticker {

StartScreen::StartScreen(lv_obj_t* parent, Language language) : language_(language) {
    lv_obj_t* title = lv_label_create(parent);
    lv_label_set_text(title, "Tonnenticker");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 16);

    time_ = lv_label_create(parent);
    lv_obj_set_style_text_font(time_, &font_28, 0);
    lv_obj_align(time_, LV_ALIGN_CENTER, 0, -30);

    date_ = lv_label_create(parent);
    lv_obj_align(date_, LV_ALIGN_CENTER, 0, 6);

    lv_obj_t* button = lv_button_create(parent);
    lv_obj_set_size(button, 160, 48);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_add_event_cb(
        button,
        [](lv_event_t* event) {
            static_cast<StartScreen*>(lv_event_get_user_data(event))->switch_language();
        },
        LV_EVENT_CLICKED, this);
    other_language_ = lv_label_create(button);
    lv_obj_center(other_language_);

    refresh();
}

void StartScreen::show(std::optional<std::time_t> utc_time) {
    std::optional<std::time_t> minute;
    if (utc_time) minute = *utc_time / 60;
    if (minute == minute_) return;
    minute_ = minute;
    refresh();
}

void StartScreen::switch_language() {
    language_ = language_ == Language::kGerman ? Language::kEnglish : Language::kGerman;
    refresh();
}

void StartScreen::refresh() {
    const Texts& text = texts(language_);
    lv_label_set_text(other_language_, text.other_language);

    if (!minute_) {
        lv_label_set_text(time_, "--:--");
        lv_label_set_text(date_, text.time_unknown);
        return;
    }

    const std::time_t utc_time = *minute_ * 60;
    std::tm local{};
    localtime_r(&utc_time, &local);
    lv_label_set_text_fmt(time_, "%02d:%02d", local.tm_hour, local.tm_min);
    char date[64];
    std::snprintf(date, sizeof date, text.date_format, text.weekdays[local.tm_wday], local.tm_mday,
                  text.months[local.tm_mon], local.tm_year + 1900);
    lv_label_set_text(date_, date);
}

}  // namespace tonnenticker
