#pragma once

#include <lvgl.h>

#include <cstdint>
#include <optional>
#include <string>

#include "platform.h"
#include "setup.h"
#include "web_login.h"

namespace tonnenticker {

// The settings at the display: a list of what there is to know and to do. Most of it is done in the
// browser, so it says where to find the page and shows the PIN for it.
class SettingsScreen {
public:
    SettingsScreen(lv_obj_t* parent, Setup& setup, WebLogin& login, Platform& platform);
    ~SettingsScreen() { lv_obj_delete(root_); }
    SettingsScreen(const SettingsScreen&) = delete;
    SettingsScreen& operator=(const SettingsScreen&) = delete;

    // Cheap when nothing visible changes, so it can be called continuously.
    void show();

    // Left by the user or untouched for a while, or the PIN has been used or has expired.
    bool closed() const { return closed_; }

private:
    // What a button does.
    enum Action : int {
        kBack = 1,
    };

    void build();
    void add_info(const char* name, const std::string& value);

    Setup& setup_;
    WebLogin& login_;
    Platform& platform_;
    lv_obj_t* const root_;
    lv_obj_t* list_ = nullptr;
    int top_ = 0;  // where the next row of the list goes
    int tapped_ = 0;  // since the last call of show()
    bool closed_ = false;
    uint32_t touched_at_ms_;
    std::optional<HomeAddress> shown_address_;
    bool built_ = false;
};

}  // namespace tonnenticker
