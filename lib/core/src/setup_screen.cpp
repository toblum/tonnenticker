#include "setup_screen.h"

#include <cstdio>
#include <utility>

#include "bin_view.h"
#include "icons.h"
#include "settings.h"
#include "setup_info.h"
#include "setup_pages.h"
#include "wifi_qr.h"

namespace tonnenticker {

namespace {

constexpr uint32_t kWeakBar = 0xC9CFD3;

// Four bars, the stronger the signal the more of them are dark.
void add_signal(lv_obj_t* parent, int x, int y, int signal) {
    lv_obj_t* object = add_box(parent, area(x, y, 22, 20), kCard);
    lv_obj_set_user_data(object, reinterpret_cast<void*>(static_cast<intptr_t>(signal_bars(signal))));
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

}  // namespace

SetupScreen::SetupScreen(lv_obj_t* parent, Setup& setup, PhoneSetup& phone, Platform& platform)
    : setup_(setup), phone_(phone), platform_(platform), root_(create_pages(parent, &tapped_)) {}

SetupScreen::~SetupScreen() {
    address_.reset();
    lv_obj_delete(root_);
}

SetupScreen::Page SetupScreen::page() const {
    if (setup_.step() == Setup::Step::kLanguage) return Page::kLanguage;
    if (phone_.on() && setup_.step() != Setup::Step::kFinished) {
        if (phone_.failed()) return Page::kPhoneFailure;
        const bool news = setup_.connecting() || setup_.checking() || setup_.failure() ||
                          setup_.address_failure();
        const bool code_wanted = code_wanted_at_ == setup_.revision();
        return !code_wanted && (news || phone_.in_use()) ? Page::kPhoneProgress : Page::kPhoneCode;
    }
    if (setup_.connecting()) return Page::kConnecting;
    if (setup_.step() == Setup::Step::kFinished) return Page::kFinished;
    if (setup_.failure()) return Page::kFailure;
    return entry_;
}

void SetupScreen::show() {
    if (tapped_ != kNoAction) {
        const int action = tapped_;
        tapped_ = kNoAction;
        execute(action);
    }
    if (setup_.step() != Setup::Step::kWifi) {
        entry_ = Page::kNetworks;
        password_.clear();
    }
    if (setup_.step() == Setup::Step::kAddress && !phone_.on()) {
        if (!address_) {
            lv_obj_clean(root_);
            input_.reset();
            shown_.reset();
            address_.emplace(root_, setup_);
        }
        address_->show();
        return;
    }
    address_.reset();
    const Page next = page();
    const bool online = platform_.online();
    const bool time_known = platform_.utc_time().has_value();
    if (shown_ == next) {
        if (input_) return;  // never disturbs the typing
        if (shown_revision_ == setup_.revision() && shown_online_ == online &&
            shown_time_known_ == time_known) {
            return;
        }
        if (finger_down()) return;
    }
    shown_ = next;
    shown_revision_ = setup_.revision();
    shown_online_ = online;
    shown_time_known_ = time_known;
    build(next);
}

void SetupScreen::execute(int action) {
    switch (action) {
        case kNoAction: break;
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
        case kChangeWifi:
            phone_.stop();
            setup_.change_wifi();
            break;
        case kChangeAddress:
            phone_.stop();
            setup_.change_address();
            break;
        case kSettings: settings_wanted_ = true; break;
        case kUsePhone:
            code_wanted_at_.reset();
            phone_.start();
            break;
        case kLeavePhone: phone_.stop(); break;
        case kShowCode: code_wanted_at_ = setup_.revision(); break;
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
        case Page::kPhoneCode: build_phone_code(); break;
        case Page::kPhoneProgress: build_phone_progress(); break;
        case Page::kPhoneFailure: build_phone_failure(); break;
    }
}

void SetupScreen::build_language() {
    add_scenery(root_, kStreetTop);
    add_text(root_, area(0, 0, kScreenWidth, 46), {"Tonnenticker"}, {&font_headline}, kInk,
             LV_TEXT_ALIGN_CENTER);
    int x = 10;
    for (const WasteType type : {WasteType::kResidual, WasteType::kBio, WasteType::kPaper,
                                 WasteType::kReusable}) {
        lv_obj_set_pos(create_bin(root_, type, kDefaultBinColors[static_cast<int>(type)], kLargeBinSize),
                       x, kStreetTop - 1 - kLargeBinSize);
        x += 76;
    }
    add_action_button(root_, area(kMargin, kButtonTop, kHalfWidth, kButtonHeight), kGerman, "Deutsch");
    add_action_button(root_, area(2 * kMargin + kHalfWidth, kButtonTop, kHalfWidth, kButtonHeight),
               kEnglish, "English");
}

void SetupScreen::build_networks() {
    const Texts& text = texts(setup_.language());
    add_header(root_, text.choose_wifi);
    add_header_button(root_, 0, kIconBack, kBack);
    if (!setup_.scanning()) {
        add_header_button(root_, kScreenWidth - kIconButtonSize, kIconRefresh, kScan);
    }
    lv_obj_t* list = add_list(root_);

    int top = kMargin;
    const auto add_row = [&](int action, const char* name) {
        lv_obj_t* row = add_list_row(list, top, action, name, 42);
        top += kRowHeight;
        return row;
    };

    add_icon_label(add_row(kUsePhone, text.set_up_by_phone), area(4, 0, 34, kRowHeight - kMargin),
                   kIconPhone);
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

void SetupScreen::build_connecting() {
    add_message(root_, texts(setup_.language()).connecting, setup_.ssid(), "");
    add_rolling_bin(root_);
}

void SetupScreen::build_failure() {
    const Texts& text = texts(setup_.language());
    const bool password = *setup_.failure() == WifiResult::kWrongPassword;
    const Explanation explanation = describe(*setup_.failure(), text);
    add_message(root_, explanation.title.c_str(), setup_.ssid(), explanation.hint.c_str());
    add_choice(root_, kChooseNetwork, text.other_wifi, password ? kChangePassword : kRetry,
               password ? text.change_password : text.try_again);
}

// The dates are on their way. Usually nobody sees this.
void SetupScreen::build_finished() {
    const Texts& text = texts(setup_.language());
    if (!shown_online_) {
        add_message(root_, text.wifi_offline, setup_.ssid(), text.wifi_offline_hint);
    } else {
        add_message(root_, text.almost_done, one_line(setup_.location().address),
                    shown_time_known_ ? text.waiting_for_dates : text.waiting_for_time);
    }
    constexpr int kWidth = (kScreenWidth - 4 * kMargin) / 3;
    int x = kMargin;
    for (const auto& [action, name] : {std::pair<int, const char*>{kChangeWifi, text.change_wifi},
                                       {kChangeAddress, text.change_address},
                                       {kSettings, text.settings}}) {
        add_action_button(root_, area(x, kButtonTop, kWidth, kButtonHeight), action, name);
        x += kWidth + kMargin;
    }
}

void SetupScreen::build_phone_code() {
    const Texts& text = texts(setup_.language());
    add_header(root_, text.set_up_by_phone);
    add_header_button(root_, 0, kIconBack, kLeavePhone);
    constexpr int kCodeSize = 188;
    constexpr int kLeft = kMargin + kCodeSize + 6;
    constexpr int kWidth = kScreenWidth - kLeft - kMargin;
    add_qr_code(root_, kMargin, kHeaderHeight + 2, kCodeSize,
                wifi_qr_text(kHotspotName, phone_.password()));
    add_text(root_, area(kLeft, kHeaderHeight, kWidth, 44), {text.scan_with_camera},
             {&font_condensed_17, &font_condensed_14}, kInk);
    int top = kHeaderHeight + 50;
    const auto add_value = [&](const char* name, const std::string& value) {
        add_text(root_, area(kLeft, top, kWidth, 18), {name}, {&font_condensed_14}, kSoftInk);
        add_text(root_, area(kLeft, top + 18, kWidth, 26), {value.c_str()},
                 {&font_condensed_22, &font_condensed_17}, kInk);
        top += 47;
    };
    add_value(text.network, kHotspotName);
    add_value(text.password, phone_.password());
    add_value(text.web_page, std::string("http://") + kHotspotAddress);
}

void SetupScreen::build_phone_progress() {
    const Texts& text = texts(setup_.language());
    if (setup_.connecting()) {
        add_message(root_, text.connecting, setup_.ssid(), "");
        add_rolling_bin(root_);
    } else if (setup_.checking()) {
        add_message(root_, text.checking_address, one_line(setup_.location().address), "");
        add_rolling_bin(root_);
    } else if (setup_.failure()) {
        const Explanation explanation = describe(*setup_.failure(), text);
        add_message(root_, explanation.title.c_str(), setup_.ssid(), explanation.hint.c_str());
    } else if (setup_.address_failure()) {
        const Explanation explanation = describe(*setup_.address_failure(), text);
        add_message(root_, explanation.title.c_str(), one_line(setup_.location().address),
                    explanation.hint.c_str());
    } else {
        add_message(root_, text.continue_on_phone,
                    setup_.step() == Setup::Step::kWifi ? text.step_wifi : text.step_address,
                    text.continue_on_phone_hint);
    }
    add_action_button(root_, area(kMargin, kButtonTop, kHalfWidth, kButtonHeight), kShowCode,
                      text.show_code);
    add_action_button(root_, area(2 * kMargin + kHalfWidth, kButtonTop, kHalfWidth, kButtonHeight),
                      kLeavePhone, text.continue_here);
}

void SetupScreen::build_phone_failure() {
    const Texts& text = texts(setup_.language());
    add_message(root_, text.hotspot_failed, "", text.hotspot_failed_hint);
    add_choice(root_, kLeavePhone, text.continue_here, kUsePhone, text.try_again);
}

}  // namespace tonnenticker
