#pragma once

#include <lvgl.h>

#include <optional>
#include <string>

#include "address_screen.h"
#include "phone_setup.h"
#include "platform.h"
#include "setup.h"
#include "text_input.h"
#include "texts.h"

namespace tonnenticker {

// Leads through the setup at the display. Shows whatever state the setup is in and only keeps what
// is being entered.
class SetupScreen {
public:
    SetupScreen(lv_obj_t* parent, Setup& setup, PhoneSetup& phone, Platform& platform);
    ~SetupScreen();
    SetupScreen(const SetupScreen&) = delete;
    SetupScreen& operator=(const SetupScreen&) = delete;

    // Cheap when nothing visible changes, so it can be called continuously.
    void show();

    // Whether the user wants the settings instead, which is possible once the setup is finished.
    bool settings_wanted() const { return settings_wanted_; }

private:
    enum class Page {
        kLanguage,
        kNetworks,
        kSsid,  // of a hidden network
        kPassword,
        kConnecting,
        kFailure,
        kFinished,
        kPhoneCode,
        kPhoneProgress,
        kPhoneFailure,
    };

    // What a button does. The numbers from kFirstNetwork on choose a network from the list.
    enum Action : int {
        kGerman = 1,
        kEnglish,
        kBack,
        kScan,
        kOtherNetwork,
        kSsidEntered,
        kPasswordEntered,
        kChangePassword,
        kRetry,
        kChooseNetwork,
        kChangeWifi,
        kChangeAddress,
        kSettings,
        kUsePhone,
        kLeavePhone,
        kShowCode,
        kFirstNetwork,
    };

    Page page() const;
    void execute(int action);
    void choose(const WifiNetwork& network);
    void connect();

    void build(Page page);
    void build_language();
    void build_networks();
    void build_input(const char* caption, const std::string& text, const char* confirm,
                     bool secret, Action confirmed);
    void build_connecting();
    void build_failure();
    void build_finished();
    void build_phone_code();
    void build_phone_progress();
    void build_phone_failure();

    Setup& setup_;
    PhoneSetup& phone_;
    Platform& platform_;
    lv_obj_t* const root_;
    std::optional<TextInput> input_;
    std::optional<AddressScreen> address_;  // during that step
    Page entry_ = Page::kNetworks;  // while choosing: kNetworks, kSsid or kPassword
    std::string ssid_;
    std::string password_;
    bool ssid_typed_ = false;
    std::optional<uint32_t> code_wanted_at_;  // revision of the setup, until something happens
    bool settings_wanted_ = false;
    int tapped_ = 0;  // since the last call of show()
    std::optional<Page> shown_;
    uint32_t shown_revision_ = 0;
    bool shown_online_ = false;
    bool shown_time_known_ = false;
};

}  // namespace tonnenticker
