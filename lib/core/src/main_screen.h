#pragma once

#include <lvgl.h>

#include <ctime>
#include <optional>

#include "schedule.h"
#include "texts.h"

namespace tonnenticker {

// Shows the next collection large in front of the houses, the three after it as cards.
class MainScreen {
public:
    MainScreen(lv_obj_t* parent, Schedule schedule, Language language);
    MainScreen(const MainScreen&) = delete;
    MainScreen& operator=(const MainScreen&) = delete;

    // Cheap when nothing visible changes, so it can be called continuously.
    void show(std::optional<std::time_t> utc_time);

private:
    void rebuild();
    void add_scenery();
    void add_message(const char* message, const char* hint);
    void add_headline(Day day);
    void add_next(const Collection& collection);
    void add_card(int index, const Collection& collection);

    lv_obj_t* parent_;
    const Schedule schedule_;
    const Texts& text_;
    bool built_ = false;
    std::optional<std::time_t> minute_;
    std::optional<Day> today_;
};

}  // namespace tonnenticker
