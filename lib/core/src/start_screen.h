#pragma once

#include <lvgl.h>

#include <ctime>
#include <optional>

#include "texts.h"

namespace tonnenticker {

// Shows time and date and lets the user switch the language.
class StartScreen {
public:
    explicit StartScreen(lv_obj_t* parent);
    StartScreen(const StartScreen&) = delete;
    StartScreen& operator=(const StartScreen&) = delete;

    // Cheap when nothing visible changes, so it can be called continuously.
    void show(std::optional<std::time_t> utc_time);

private:
    void switch_language();
    void refresh();

    Language language_ = Language::kGerman;
    std::optional<std::time_t> minute_;
    lv_obj_t* time_;
    lv_obj_t* date_;
    lv_obj_t* other_language_;
};

}  // namespace tonnenticker
