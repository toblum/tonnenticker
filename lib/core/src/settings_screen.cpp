#include "settings_screen.h"

#include "icons.h"
#include "setup_pages.h"

namespace tonnenticker {

namespace {

// Long enough to carry the PIN to another room.
constexpr uint32_t kUntouchedMs = 2 * 60 * 1000;
constexpr int kInfoHeight = 30;

}  // namespace

SettingsScreen::SettingsScreen(lv_obj_t* parent, Setup& setup, WebLogin& login, Platform& platform)
    : setup_(setup), login_(login), platform_(platform), root_(create_pages(parent, &tapped_)),
      touched_at_ms_(platform.uptime_ms()) {
    login_.create_pin();
}

void SettingsScreen::show() {
    const uint32_t now_ms = platform_.uptime_ms();
    if (platform_.touch()) touched_at_ms_ = now_ms;
    if (tapped_ == kBack || login_.pin().empty() || now_ms - touched_at_ms_ > kUntouchedMs) {
        closed_ = true;
    }
    tapped_ = kNoAction;
    std::optional<HomeAddress> address = platform_.home_address();
    if (closed_ || (built_ && address == shown_address_)) return;
    shown_address_ = std::move(address);
    built_ = true;
    build();
}

void SettingsScreen::build() {
    const Texts& text = texts(setup_.language());
    lv_obj_clean(root_);
    add_header(root_, text.settings);
    add_header_button(root_, 0, kIconBack, kBack);
    list_ = add_list(root_);
    top_ = kMargin;
    if (shown_address_) {
        if (!shown_address_->name.empty()) {
            add_info(text.in_the_browser, "http://" + shown_address_->name);
        }
        add_info(shown_address_->name.empty() ? text.in_the_browser : text.or_address,
                 "http://" + shown_address_->ip);
        add_info(text.pin, login_.pin().substr(0, 3) + " " + login_.pin().substr(3));
    } else {
        add_info(text.wifi_offline, "");
    }
    add_info(text.version, platform_.firmware().version);
}

void SettingsScreen::add_info(const char* name, const std::string& value) {
    constexpr int kNameWidth = 84;
    constexpr int kLeft = 12;
    const int width = value.empty() ? kScreenWidth - 2 * kLeft : kNameWidth;
    add_text(list_, area(kLeft, top_, width, kInfoHeight), {name}, {&font_condensed_17},
             kSoftOnStreet);
    if (!value.empty()) {
        add_text(list_, area(kLeft + kNameWidth, top_, kScreenWidth - 2 * kLeft - kNameWidth, kInfoHeight),
                 {value.c_str()}, {&font_condensed_22, &font_condensed_17, &font_condensed_14},
                 kOnStreet);
    }
    top_ += kInfoHeight;
}

}  // namespace tonnenticker
