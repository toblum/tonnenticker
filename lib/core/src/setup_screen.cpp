#include "setup_screen.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "bin_view.h"
#include "icons.h"
#include "location.h"
#include "widgets.h"

namespace tonnenticker {

namespace {

constexpr uint32_t kSky = 0xDCE9F1;
constexpr uint32_t kHouses = 0x9DB7C6;
constexpr uint32_t kWeakBar = 0xC9CFD3;

constexpr int kStreetTop = 150;
constexpr int kButtonTop = 170;
constexpr int kButtonHeight = 56;
constexpr int kHalfWidth = (kScreenWidth - 3 * kMargin) / 2;
constexpr int kHeaderHeight = kIconButtonSize;
constexpr int kRowHeight = 46;

// Names of networks can hold any bytes. Shows what the font does not know as "?".
std::string printable(const std::string& text) {
    std::string result;
    for (size_t i = 0; i < text.size();) {
        const auto lead = static_cast<uint8_t>(text[i]);
        const size_t length = lead < 0x80 ? 1 : lead < 0xC0 ? 0 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        uint32_t letter = length == 1 ? lead : length ? lead & (0xFF >> (length + 1)) : 0;
        size_t end = i + 1;
        while (end < i + length && end < text.size() && (text[end] & 0xC0) == 0x80) {
            letter = letter << 6 | (text[end++] & 0x3F);
        }
        lv_font_glyph_dsc_t glyph;
        const bool known = end == i + length && letter >= ' ' &&
                           lv_font_get_glyph_dsc(&font_condensed_17, &glyph, letter, 0) &&
                           !glyph.is_placeholder;
        result += known ? text.substr(i, length) : "?";
        i = end;
    }
    return result;
}

int bars(int signal) { return signal >= -55 ? 4 : signal >= -67 ? 3 : signal >= -78 ? 2 : 1; }

// Four bars, the stronger the signal the more of them are dark.
void add_signal(lv_obj_t* parent, int x, int y, int signal) {
    lv_obj_t* object = add_box(parent, area(x, y, 22, 20), kCard);
    lv_obj_set_user_data(object, reinterpret_cast<void*>(static_cast<intptr_t>(bars(signal))));
    lv_obj_add_event_cb(
        object,
        [](lv_event_t* event) {
            lv_obj_t* self = lv_event_get_target_obj(event);
            const int strong = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(self)));
            lv_area_t box;
            lv_obj_get_coords(self, &box);
            lv_draw_rect_dsc_t rect;
            lv_draw_rect_dsc_init(&rect);
            for (int i = 0; i < 4; ++i) {
                const int height = 5 + 5 * i;
                rect.bg_color = lv_color_hex(i < strong ? kInk : kWeakBar);
                const lv_area_t bar = area(box.x1 + 6 * i, box.y2 + 1 - height, 4, height);
                lv_draw_rect(lv_event_get_layer(event), &rect, &bar);
            }
        },
        LV_EVENT_DRAW_MAIN_END, nullptr);
}

void add_scenery(lv_obj_t* parent) {
    add_silhouette(parent, houses_image, houses_image.x, kStreetTop - 5, kHouses);
    add_street(parent, kStreetTop);
}

const char* describe(InputProblem problem, const Texts& text) {
    switch (problem) {
        case InputProblem::kSsidMissing: return text.ssid_missing;
        case InputProblem::kSsidTooLong: return text.ssid_too_long;
        case InputProblem::kPasswordTooShort: return text.password_too_short;
        case InputProblem::kPasswordTooLong: return text.password_too_long;
        case InputProblem::kNone: break;
    }
    return "";
}

}  // namespace

SetupScreen::SetupScreen(lv_obj_t* parent, Setup& setup, Platform& platform)
    : setup_(setup),
      platform_(platform),
      root_(add_box(parent, area(0, 0, kScreenWidth, kScreenHeight), kSky)) {
    lv_obj_add_event_cb(
        root_,
        [](lv_event_t* event) {
            // The tapped object must not vanish during the event, so show() does the rest.
            lv_obj_t* object = lv_event_get_target_obj(event);
            const auto action = reinterpret_cast<intptr_t>(lv_obj_get_user_data(object));
            if (action == kNothing) return;
            static_cast<SetupScreen*>(lv_event_get_user_data(event))->tapped_ =
                static_cast<int>(action);
        },
        LV_EVENT_CLICKED, this);
}

SetupScreen::~SetupScreen() { lv_obj_delete(root_); }

SetupScreen::Page SetupScreen::page() const {
    if (setup_.step() == Setup::Step::kLanguage) return Page::kLanguage;
    if (setup_.connecting()) return Page::kConnecting;
    if (setup_.step() == Setup::Step::kFinished) return Page::kFinished;
    if (setup_.failure()) return Page::kFailure;
    return entry_;
}

void SetupScreen::show() {
    if (tapped_ != kNothing) {
        const int action = tapped_;
        tapped_ = kNothing;
        execute(action);
    }
    if (setup_.step() != Setup::Step::kWifi) {
        entry_ = Page::kNetworks;
        password_.clear();
    }
    const Page next = page();
    const bool online = platform_.online();
    if (shown_ == next) {
        if (input_) return;  // never disturbs the typing
        if (shown_revision_ == setup_.revision() && shown_online_ == online) return;
    }
    shown_ = next;
    shown_revision_ = setup_.revision();
    shown_online_ = online;
    build(next);
}

void SetupScreen::execute(int action) {
    switch (action) {
        case kNothing: break;
        case kGerman: setup_.choose_language(Language::kGerman); break;
        case kEnglish: setup_.choose_language(Language::kEnglish); break;
        case kBack:
            if (entry_ == Page::kNetworks) {
                setup_.go_back();
            } else {
                entry_ = entry_ == Page::kPassword && ssid_typed_ ? Page::kSsid : Page::kNetworks;
                password_.clear();
            }
            break;
        case kScan: setup_.scan(); break;
        case kOtherNetwork:
            ssid_.clear();
            password_.clear();
            ssid_typed_ = true;
            entry_ = Page::kSsid;
            break;
        case kSsidEntered: {
            const std::string ssid = input_->text();
            const InputProblem problem = setup_.check_ssid(ssid);
            if (problem != InputProblem::kNone) {
                input_->show_problem(describe(problem, texts(setup_.language())));
                break;
            }
            ssid_ = ssid;
            entry_ = Page::kPassword;
            break;
        }
        case kPasswordEntered:
            password_ = input_->text();
            connect();
            break;
        case kChangePassword:
            if (ssid_ != setup_.ssid()) {  // the attempt was not made here
                ssid_ = setup_.ssid();
                ssid_typed_ = false;
                password_.clear();
            }
            entry_ = Page::kPassword;
            setup_.dismiss_failure();
            break;
        case kRetry: setup_.retry(); break;
        case kChooseNetwork:
            entry_ = Page::kNetworks;
            password_.clear();
            setup_.dismiss_failure();
            setup_.scan();
            break;
        case kChangeWifi: setup_.change_wifi(); break;
        default: {
            const size_t index = static_cast<size_t>(action - kFirstNetwork);
            if (index < setup_.networks().size()) choose(setup_.networks()[index]);
        }
    }
}

void SetupScreen::choose(const WifiNetwork& network) {
    ssid_ = network.ssid;
    password_.clear();
    ssid_typed_ = false;
    if (network.secured) {
        entry_ = Page::kPassword;
    } else {
        connect();
    }
}

void SetupScreen::connect() {
    const InputProblem problem = setup_.connect(ssid_, password_);
    if (problem != InputProblem::kNone && input_) {
        input_->show_problem(describe(problem, texts(setup_.language())));
    }
}

void SetupScreen::build(Page page) {
    lv_obj_clean(root_);
    input_.reset();
    const Texts& text = texts(setup_.language());
    switch (page) {
        case Page::kLanguage: build_language(); break;
        case Page::kNetworks: build_networks(); break;
        case Page::kSsid:
            build_input(text.enter_ssid, ssid_, text.next, false, kSsidEntered);
            break;
        case Page::kPassword: {
            char caption[160];
            std::snprintf(caption, sizeof caption,
                          ssid_typed_ ? text.optional_password_format : text.password_format,
                          printable(ssid_).c_str());
            build_input(caption, password_, text.connect, true, kPasswordEntered);
            break;
        }
        case Page::kConnecting: build_connecting(); break;
        case Page::kFailure: build_failure(); break;
        case Page::kFinished: build_finished(); break;
    }
}

lv_obj_t* SetupScreen::add_button(lv_obj_t* parent, const lv_area_t& area, Action action,
                                  const char* text, uint32_t color) {
    lv_obj_t* button = tonnenticker::add_button(parent, area, color);
    lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<intptr_t>(action)));
    if (text) {
        constexpr int kLineHeight = 30;  // rather small than in two lines
        add_text(button, tonnenticker::area(4, (lv_area_get_height(&area) - kLineHeight) / 2,
                                            lv_area_get_width(&area) - 8, kLineHeight),
                 {text}, {&font_condensed_22, &font_condensed_17},
                 color == kDoneGreen ? kOnStreet : kInk, LV_TEXT_ALIGN_CENTER);
    }
    return button;
}

void SetupScreen::build_language() {
    add_scenery(root_);
    add_text(root_, area(0, 0, kScreenWidth, 46), {"Tonnenticker"}, {&font_headline}, kInk,
             LV_TEXT_ALIGN_CENTER);
    int x = 10;
    for (const WasteType type : {WasteType::kResidual, WasteType::kBio, WasteType::kPaper,
                                 WasteType::kReusable}) {
        lv_obj_set_pos(create_bin(root_, type, kLargeBinSize), x, kStreetTop - 1 - kLargeBinSize);
        x += 76;
    }
    add_button(root_, area(kMargin, kButtonTop, kHalfWidth, kButtonHeight), kGerman, "Deutsch");
    add_button(root_, area(2 * kMargin + kHalfWidth, kButtonTop, kHalfWidth, kButtonHeight),
               kEnglish, "English");
}

void SetupScreen::build_networks() {
    const Texts& text = texts(setup_.language());
    add_text(root_, area(kIconButtonSize + 4, 0, kScreenWidth - 2 * kIconButtonSize - 8,
                         kHeaderHeight),
             {text.choose_wifi}, {&font_condensed_22}, kInk, LV_TEXT_ALIGN_CENTER);
    const auto add_icon = [&](int x, const char* icon, Action action) {
        lv_obj_t* button = add_icon_button(root_, x, 0, icon);
        lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<intptr_t>(action)));
    };
    add_icon(0, kIconBack, kBack);
    if (!setup_.scanning()) add_icon(kScreenWidth - kIconButtonSize, kIconRefresh, kScan);

    lv_obj_t* list = add_box(
        root_, area(0, kHeaderHeight, kScreenWidth, kScreenHeight - kHeaderHeight), kStreet);
    lv_obj_set_clickable(list, true);
    lv_obj_set_event_bubble(list, true);  // for the rows on it
    lv_obj_set_scrollable(list, true);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_style_pad_bottom(list, kMargin, 0);
    lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(list, lv_color_hex(kSoftOnStreet), LV_PART_SCROLLBAR);

    // Rows go from top to bottom. "Per Handy einrichten" (#10) gets the first one.
    int top = kMargin;
    const auto add_row = [&](int action, const char* name) {
        lv_obj_t* row = add_button(
            list, area(kMargin, top, kScreenWidth - 3 * kMargin, kRowHeight - kMargin),
            static_cast<Action>(action), nullptr);
        add_text(row, area(42, 0, 230, kRowHeight - kMargin), {name},
                 {&font_condensed_17, &font_condensed_14}, kInk);
        top += kRowHeight;
        return row;
    };

    if (setup_.scanning() || setup_.networks().empty()) {
        add_text(list, area(16, top, kScreenWidth - 32, 100),
                 {setup_.scanning() ? text.scanning : text.no_networks}, {&font_condensed_17},
                 kOnStreet, LV_TEXT_ALIGN_CENTER);
        top += 100;
    } else {
        int action = kFirstNetwork;
        for (const WifiNetwork& network : setup_.networks()) {
            lv_obj_t* row = add_row(action++, printable(network.ssid).c_str());
            add_signal(row, 10, 10, network.signal);
            if (network.secured) add_icon_label(row, area(276, 0, 28, kRowHeight - kMargin), kIconLock);
        }
    }
    add_row(kOtherNetwork, text.other_network);
}

void SetupScreen::build_input(const char* caption, const std::string& text, const char* confirm,
                              bool secret, Action confirmed) {
    input_.emplace(root_, TextInput::Options{caption, text, confirm, secret}, setup_.language(),
                   TextInput::Actions{[this, confirmed] { tapped_ = confirmed; },
                                      [this] { tapped_ = kBack; }});
}

void SetupScreen::add_message(const char* title, const char* details) {
    add_scenery(root_);
    add_text(root_, area(10, 0, kScreenWidth - 20, 46), {title},
             {&font_headline, &font_condensed_22}, kInk);
    add_text(root_, area(10, 46, kScreenWidth - 20, 24), {printable(setup_.ssid()).c_str()},
             {&font_condensed_22, &font_condensed_17, &font_condensed_14}, kInk);
    add_text(root_, area(10, 72, kScreenWidth - 20, 42), {details},
             {&font_condensed_17, &font_condensed_14}, kInk);
}

void SetupScreen::build_connecting() {
    const Texts& text = texts(setup_.language());
    add_message(text.connecting, "");
    // Rolls along the street until there is a result.
    lv_obj_t* bin = create_bin(root_, WasteType::kPaper, kLargeBinSize);
    lv_obj_set_y(bin, kStreetTop - 1 - kLargeBinSize);
    lv_anim_t roll;
    lv_anim_init(&roll);
    lv_anim_set_var(&roll, bin);
    lv_anim_set_exec_cb(&roll, [](void* object, int32_t x) {
        lv_obj_set_x(static_cast<lv_obj_t*>(object), x);
    });
    lv_anim_set_values(&roll, -kLargeBinSize, kScreenWidth);
    lv_anim_set_duration(&roll, 4000);
    lv_anim_set_repeat_count(&roll, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&roll);
}

void SetupScreen::build_failure() {
    const Texts& text = texts(setup_.language());
    const bool password = *setup_.failure() == WifiResult::kWrongPassword;
    const bool missing = *setup_.failure() == WifiResult::kNotFound;
    const bool not_stored = *setup_.failure() == WifiResult::kNotStored;
    add_message(password  ? text.wrong_password
                : missing ? text.wifi_not_found
                : not_stored ? text.wifi_not_stored
                          : text.wifi_failed,
                password  ? text.wrong_password_hint
                : missing ? text.wifi_not_found_hint
                : not_stored ? text.wifi_not_stored_hint
                          : text.wifi_failed_hint);
    add_button(root_, area(kMargin, kButtonTop, kHalfWidth, kButtonHeight), kChooseNetwork,
               text.other_wifi);
    add_button(root_, area(2 * kMargin + kHalfWidth, kButtonTop, kHalfWidth, kButtonHeight),
               password ? kChangePassword : kRetry,
               password ? text.change_password : text.try_again, kDoneGreen);
}

// Until the address follows (#9)
void SetupScreen::build_finished() {
    const Texts& text = texts(setup_.language());
    const bool online = platform_.online();
    add_message(online ? text.wifi_connected : text.wifi_offline,
                !online                     ? text.wifi_offline_hint
                : load_location(platform_) ? ""  // the dates are on their way
                                           : text.address_missing);
    add_button(root_, area((kScreenWidth - 200) / 2, kButtonTop, 200, kButtonHeight), kChangeWifi,
               text.change_wifi);
}

}  // namespace tonnenticker
