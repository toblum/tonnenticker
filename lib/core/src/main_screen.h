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
    // it was so long ago that the user should know, `offline` whether the same is true of the WiFi.
    bool show(std::optional<std::time_t> utc_time,
              std::optional<std::time_t> outdated_since = std::nullopt, bool offline = false);

    // Call this instead while something else is on the screen, so that reminder() stays right. Returns
    // whether anything has changed.
    bool follow(std::optional<std::time_t> utc_time);

    // Makes room for another screen until the next call of show(). The dates remain.
    void hide();

    // Shows other settings or the other language from now on.
    void configure(Language language, const Settings& settings);
    void set_language(Language language);

    // Forgets the dates and what is done, for another address.
    void start_over();

    // What the user has asked for since the last call by tapping where nothing else happens, or on
    // the notice about the WiFi.
    enum class Wish { kNone, kSettings, kChangeWifi };
    Wish take_wish() { return std::exchange(wish_, Wish::kNone); }

    const Schedule& schedule() const { return schedule_; }
    void set_schedule(Schedule schedule);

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
    void add_wifi_notice(const lv_area_t& area);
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
    bool offline_ = false;
    lv_obj_t* wifi_notice_ = nullptr;
    Wish wish_ = Wish::kNone;
    Agenda agenda_;
    std::optional<Day> toggled_;  // tapped since the last call of show()
    std::optional<uint32_t> toggled_at_ms_;  // latest
};

}  // namespace tonnenticker
