#pragma once

#include <lvgl.h>

#include <ctime>
#include <optional>
#include <string>
#include <utility>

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
    // Returns whether anything did, including reminder(). `outdated_since` is the last update if
    // it was so long ago that the user should know.
    bool show(std::optional<std::time_t> utc_time,
              std::optional<std::time_t> outdated_since = std::nullopt);

    // Call this instead while something else is on the screen, so that reminder() stays right. Returns
    // whether anything has changed.
    bool follow(std::optional<std::time_t> utc_time);

    const Schedule& schedule() const { return schedule_; }
    void set_schedule(Schedule schedule);

    // Forgets the dates and what is done, for another address.
    void start_over();

    // Shows other settings or the other language from now on.
    void configure(Language language, const Settings& settings);

    // Whether somebody has tapped on a free spot, once. That leads to the settings.
    bool take_settings_tap() { return std::exchange(settings_tapped_, false); }

    // Frees what is on the screen, so that something else can be there. The next show() brings it back.
    void hide();

    // The collection to be put out now, or null.
    const Collection* reminder() const {
        return agenda_.reminding ? &agenda_.entries[0].collection : nullptr;
    }

private:
    bool is_planned(std::optional<std::time_t> utc_time) const;
    bool plan_again(std::optional<std::time_t> utc_time);
    void toggle(Day day);
    void color_bins();
    void rebuild();
    void add_scenery();
    void add_message(const char* message, const char* hint);
    void add_headline(const Agenda::Entry& entry);
    void add_done_button(const Agenda::Entry& entry);
    std::string notice() const;
    void add_card(int index, const Agenda::Entry& entry);

    lv_obj_t* parent_;
    Schedule schedule_;
    const Texts* text_;
    Platform& platform_;
    Settings settings_;
    DoneCollections done_;
    bool built_ = false;
    bool planned_ = false;  // agenda_ fits the dates and settings, at the time of minute_
    std::optional<std::time_t> minute_;
    std::optional<Day> today_;
    std::optional<Day> outdated_since_;
    Agenda agenda_;
    bool settings_tapped_ = false;
    std::optional<Day> toggled_;  // tapped since the last call of show()
    std::optional<uint32_t> toggled_at_ms_;
};

}  // namespace tonnenticker
