#pragma once

#include <lvgl.h>

#include <optional>
#include <string>

#include "platform.h"
#include "setup.h"
#include "web_login.h"

namespace tonnenticker {

// The settings at the display: a plain list of what there is to know and to do. Most of it is done in
// the browser, so it says where to find the page and shows the PIN for it.
class SettingsScreen {
public:
    SettingsScreen(lv_obj_t* parent, Setup& setup, WebLogin& login, Platform& platform);
    ~SettingsScreen();
    SettingsScreen(const SettingsScreen&) = delete;
    SettingsScreen& operator=(const SettingsScreen&) = delete;

    // Call continuously.
    void show();

    // Call for each look at the finger, before LVGL passes it on. Not `known` if the touch chip did not
    // answer: LVGL then takes the finger to be where it was, which is no confirmation of anything.
    void look_at_finger(bool known) { finger_known_ = known; }

    // Whether the user has left the list, or its PIN has been used or has expired.
    bool closed() const { return closed_; }
    // Not the question whether to erase everything.
    bool shows_list() const { return page_ == Page::kList; }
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
    void add_info(lv_obj_t* list, int top, const char* name, const std::string& value);
    void build_reset();
    // The finger on the button that erases everything. It has to stay long enough and then be lifted
    // there.
    static void follow_finger(lv_event_t* event);
    void show_reset_progress();

    Setup& setup_;
    WebLogin& login_;
    Platform& platform_;
    lv_obj_t* const root_;
    int tapped_ = 0;  // since the last call of show()
    bool closed_ = false;
    bool wifi_wanted_ = false;
    Page page_ = Page::kList;
    std::optional<Page> shown_;
    std::optional<HomeAddress> shown_address_;  // in the list
    lv_obj_t* reset_button_ = nullptr;  // on the page kReset
    lv_obj_t* reset_progress_ = nullptr;
    lv_obj_t* hold_text_ = nullptr;
    lv_obj_t* let_go_text_ = nullptr;
    std::optional<Hold> hold_;
    bool finger_known_ = true;
    bool reset_confirmed_ = false;
};

}  // namespace tonnenticker
