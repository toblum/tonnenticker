#include "settings_screen.h"

#include <algorithm>
#include <utility>

#include "icons.h"
#include "setup_pages.h"

namespace tonnenticker {

namespace {

// No number of taps can do this by accident, wherever they hit.
constexpr uint32_t kHoldMs = 3000;
// Nobody waits so long before letting go. The touch chip is stuck, and what it says next is no
// decision.
constexpr uint32_t kLongestHoldMs = 15000;
// Between two looks at the finger. After more it may have been somewhere else in the meantime.
constexpr uint32_t kLongestGapMs = 300;

constexpr int kInfoHeight = 30;
constexpr uint32_t kDangerous = 0xB3261E;
constexpr uint32_t kProgress = 0x7A1610;

}  // namespace

SettingsScreen::SettingsScreen(lv_obj_t* parent, Setup& setup, WebLogin& login, Platform& platform)
    : setup_(setup), login_(login), platform_(platform), root_(create_pages(parent, &tapped_)) {
    login_.create_pin();
}

SettingsScreen::~SettingsScreen() { lv_obj_delete(root_); }

void SettingsScreen::show() {
    execute(std::exchange(tapped_, kNoAction));
    if (page_ == Page::kList && login_.pin().empty()) closed_ = true;
    if (closed_) return;
    // Not under a finger, whose tap would be lost. LVGL notices later than the platform that it has left.
    const bool touched = lv_indev_get_state(lv_indev_get_next(nullptr)) == LV_INDEV_STATE_PRESSED;
    const bool outdated = page_ == Page::kList && !touched &&
                          !(platform_.home_address() == shown_address_);
    if (shown_ != page_ || outdated) {
        build();
    }
    if (page_ != Page::kReset) return;
    if (!std::exchange(reset_confirmed_, false)) {
        show_reset_progress();
    } else if (!platform_.factory_reset()) {
        page_ = Page::kResetFailed;
    }
}

void SettingsScreen::execute(int action) {
    switch (action) {
        case kClose: closed_ = true; break;
        case kChangeWifi:
            setup_.change_wifi();
            wifi_wanted_ = true;
            break;
        case kAskReset: page_ = Page::kReset; break;
        case kBackToList:
            page_ = Page::kList;
            if (login_.pin().empty()) login_.create_pin();  // used in the meantime
            break;
        default: break;
    }
}

// Called for each look at the finger while it is on the button, and once when it leaves. The state
// of the button alone could be old: it only changes when somebody looks.
void SettingsScreen::follow_finger(lv_event_t* event) {
    auto* screen = static_cast<SettingsScreen*>(lv_event_get_user_data(event));
    std::optional<Hold>& hold = screen->hold_;
    const uint32_t now_ms = screen->platform_.uptime_ms();
    if (hold && now_ms - hold->seen_ms > kLongestGapMs) hold.reset();
    switch (lv_event_get_code(event)) {
        case LV_EVENT_PRESSED: hold = {now_ms, now_ms}; break;
        case LV_EVENT_PRESSING:
            if (!hold) hold = {now_ms, now_ms};
            hold->seen_ms = now_ms;
            break;
        case LV_EVENT_RELEASED:
            screen->reset_confirmed_ = hold && hold->is_long_enough();
            hold.reset();
            break;
        case LV_EVENT_PRESS_LOST: hold.reset(); break;  // slid off, which means no
        default: break;
    }
}

bool SettingsScreen::Hold::is_long_enough() const {
    const uint32_t held_ms = seen_ms - since_ms;
    return held_ms >= kHoldMs && held_ms <= kLongestHoldMs;
}

void SettingsScreen::show_reset_progress() {
    const uint32_t held_ms = hold_ ? hold_->seen_ms - hold_->since_ms : 0;
    const bool let_go = hold_ && hold_->is_long_enough();
    const uint32_t shown_ms = held_ms > kLongestHoldMs ? 0 : std::min(held_ms, kHoldMs);
    lv_obj_set_width(reset_progress_, static_cast<int>(kHalfWidth * shown_ms / kHoldMs));
    lv_obj_set_hidden(hold_text_, let_go);
    lv_obj_set_hidden(let_go_text_, !let_go);
}

void SettingsScreen::build() {
    shown_ = page_;
    lv_obj_clean(root_);
    hold_.reset();
    const Texts& text = texts(setup_.language());
    switch (page_) {
        case Page::kList: build_list(); break;
        case Page::kReset: build_reset(); break;
        case Page::kResetFailed:
            add_message(root_, text.reset_failed, "", text.reset_failed_hint);
            add_choice(root_, kBackToList, text.back, kAskReset, text.try_again);
            break;
    }
}

void SettingsScreen::build_list() {
    const Texts& text = texts(setup_.language());
    add_text(root_, area(kIconButtonSize + 4, 0, 150, kHeaderHeight), {text.settings},
             {&font_condensed_22}, kInk);
    add_text(root_, area(204, 0, kScreenWidth - 204 - 12, kHeaderHeight),
             {(text.version + (" " + platform_.firmware().version)).c_str()},
             {&font_condensed_17, &font_condensed_14}, kSoftInk, LV_TEXT_ALIGN_RIGHT);
    add_header_button(root_, 0, kIconBack, kClose);
    lv_obj_t* list = add_list(root_);
    int top = kMargin;
    shown_address_ = platform_.home_address();
    const auto add_info_row = [&](const char* name, const std::string& value) {
        add_info(list, top, name, value);
        top += kInfoHeight;
    };
    if (shown_address_) {
        const std::string& name = shown_address_->name;
        if (!name.empty()) add_info_row(text.in_the_browser, "http://" + name);
        add_info_row(name.empty() ? text.in_the_browser : text.or_address,
                     "http://" + shown_address_->ip);
        add_info_row(text.pin, login_.pin().substr(0, 3) + " " + login_.pin().substr(3));
    } else {
        add_info_row(text.wifi_offline, "");
    }
    // Always at the same place, also when the address appears while somebody is about to tap.
    top = kMargin + 3 * kInfoHeight;
    const auto add_row = [&](int action, const char* name, const std::string& value) {
        constexpr int kValueLeft = 150;
        lv_obj_t* row = add_list_row(list, top, action, name, 12, value.empty() ? 296 : kValueLeft);
        top += kRowHeight;
        if (value.empty()) return;
        add_text(row, area(kValueLeft, 0, 296 - kValueLeft, kRowHeight - kMargin),
                 {printable(value).c_str()}, {&font_condensed_17, &font_condensed_14}, kSoftInk,
                 LV_TEXT_ALIGN_RIGHT);
    };
    add_row(kChangeWifi, text.change_wifi, platform_.wifi_ssid());
    add_row(kAskReset, text.factory_reset, "");
}

void SettingsScreen::add_info(lv_obj_t* list, int top, const char* name, const std::string& value) {
    constexpr int kNameWidth = 84;
    constexpr int kLeft = 12;
    const int width = value.empty() ? kScreenWidth - 2 * kLeft : kNameWidth;
    add_text(list, area(kLeft, top, width, kInfoHeight), {name}, {&font_condensed_17},
             kSoftOnStreet);
    if (value.empty()) return;
    add_text(list, area(kLeft + kNameWidth, top, kScreenWidth - 2 * kLeft - kNameWidth, kInfoHeight),
             {value.c_str()}, {&font_condensed_22, &font_condensed_17, &font_condensed_14},
             kOnStreet);
}

void SettingsScreen::build_reset() {
    const Texts& text = texts(setup_.language());
    add_message(root_, text.reset_title, "", text.reset_hint);
    add_action_button(root_, area(kMargin, kButtonTop, kHalfWidth, kButtonHeight), kBackToList,
                      text.cancel);
    const lv_area_t box = area(2 * kMargin + kHalfWidth, kButtonTop, kHalfWidth, kButtonHeight);
    reset_button_ = add_button(root_, box, kDangerous);
    lv_obj_set_style_bg_color(reset_button_, lv_color_hex(kDangerous), LV_STATE_PRESSED);
    lv_obj_set_press_lock(reset_button_, false);  // sliding off means no
    reset_progress_ = add_box(reset_button_, area(0, 0, 1, kButtonHeight), kProgress, 8);
    for (const lv_event_code_t code :
         {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST}) {
        lv_obj_add_event_cb(reset_button_, follow_finger, code, this);
    }
    const auto add_label = [&](const char* label) {
        add_text(reset_button_, area(4, 0, kHalfWidth - 8, kButtonHeight), {label},
                 {&font_condensed_17, &font_condensed_14}, kOnStreet, LV_TEXT_ALIGN_CENTER);
        return lv_obj_get_child(reset_button_, -1);
    };
    hold_text_ = add_label(text.hold_to_reset);
    let_go_text_ = add_label(text.let_go_to_reset);
}

}  // namespace tonnenticker
