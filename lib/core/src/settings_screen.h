#pragma once

#include <lvgl.h>

#include <optional>
#include <string>

#include "platform.h"
#include "setup.h"

namespace tonnenticker {

// What can be changed at the display once the device is set up: a plain list, one row for each.
class SettingsScreen {
public:
    SettingsScreen(lv_obj_t* parent, Setup& setup, Platform& platform);
    ~SettingsScreen();
    SettingsScreen(const SettingsScreen&) = delete;
    SettingsScreen& operator=(const SettingsScreen&) = delete;

    // Call continuously.
    void show();

    // Whether the user has left the list.
    bool closed() const { return closed_; }
    // Whether they want another network. The setup is at that step then.
    bool wifi_wanted() const { return wifi_wanted_; }

private:
    enum class Page { kList, kReset, kResetFailed };
    struct Hold {
        uint32_t since_ms;
        uint32_t seen_ms;  // latest
        bool is_long_enough() const;
    };
    enum Action : int { kClose = 1, kChangeWifi, kAskReset, kBackToList };

    void execute(int action);
    void build();
    void build_list();
    void build_reset();
    // The finger on the button that erases everything. It has to stay long enough and then be lifted
    // there.
    static void follow_finger(lv_event_t* event);
    void show_reset_progress();

    Setup& setup_;
    Platform& platform_;
    lv_obj_t* const root_;
    int tapped_ = 0;  // since the last call of show()
    bool closed_ = false;
    bool wifi_wanted_ = false;
    Page page_ = Page::kList;
    std::optional<Page> shown_;
    lv_obj_t* reset_button_ = nullptr;  // on the page kReset
    lv_obj_t* reset_progress_ = nullptr;
    lv_obj_t* hold_text_ = nullptr;
    lv_obj_t* let_go_text_ = nullptr;
    std::optional<Hold> hold_;
    bool reset_confirmed_ = false;
};

}  // namespace tonnenticker
