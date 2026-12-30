#pragma once

#include <lvgl.h>

#include <ctime>
#include <optional>

#include "agenda.h"
#include "platform.h"
#include "schedule.h"
#include "settings.h"
#include "texts.h"

namespace tonnenticker {

// Shows the next collection large in front of the houses, the three after it as cards.
// During its reminder window the next collection takes over, see reminder_view.h.
class MainScreen {
public:
    MainScreen(lv_obj_t* parent, Schedule schedule, Language language, Platform& platform,
               const Settings& settings);
    MainScreen(const MainScreen&) = delete;
    MainScreen& operator=(const MainScreen&) = delete;

    // Cheap when nothing visible changes, so it can be called continuously.
    // Returns whether anything did, including reminder().
    bool show(std::optional<std::time_t> utc_time);

    // The collection to be put out now, or null.
    const Collection* reminder() const {
        return agenda_.reminding ? &agenda_.entries[0].collection : nullptr;
    }

private:
    void toggle(Day day);
    void rebuild();
    void add_scenery();
    void add_message(const char* message, const char* hint);
    void add_headline(const Agenda::Entry& entry);
    void add_done_button(const Agenda::Entry& entry);
    void add_card(int index, const Agenda::Entry& entry);

    lv_obj_t* parent_;
    const Schedule schedule_;
    const Texts& text_;
    Platform& platform_;
    const Settings settings_;
    DoneCollections done_;
    bool built_ = false;
    std::optional<std::time_t> minute_;
    std::optional<Day> today_;
    Agenda agenda_;
    std::optional<Day> toggled_;  // tapped since the last call of show()
};

}  // namespace tonnenticker
