#pragma once

#include <lvgl.h>

#include <optional>
#include <string>

#include "platform.h"
#include "setup.h"
#include "text_input.h"
#include "texts.h"

namespace tonnenticker {

// Leads through the setup at the display. Shows whatever state the setup is in and only keeps what
// is being entered.
class SetupScreen {
public:
    SetupScreen(lv_obj_t* parent, Setup& setup, Platform& platform);
    ~SetupScreen();
    SetupScreen(const SetupScreen&) = delete;
    SetupScreen& operator=(const SetupScreen&) = delete;

    // Cheap when nothing visible changes, so it can be called continuously.
    void show();

private:
    enum class Page {
        kLanguage,
        kNetworks,
        kSsid,  // of a hidden network
        kPassword,
        kConnecting,
        kFailure,
        kFinished,
    };

    // What a button does. The numbers from kFirstNetwork on choose a network from the list.
    enum Action : int {
        kNothing,
        kGerman,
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
    lv_obj_t* add_button(lv_obj_t* parent, const lv_area_t& area, Action action, const char* text,
                         uint32_t color = kLightButton);
    // Headline, network and explanation in front of the houses.
    void add_message(const char* title, const char* details);

    static constexpr uint32_t kLightButton = 0xF7F5F0;

    Setup& setup_;
    Platform& platform_;
    lv_obj_t* const root_;
    std::optional<TextInput> input_;
    Page entry_ = Page::kNetworks;  // while choosing: kNetworks, kSsid or kPassword
    std::string ssid_;
    std::string password_;
    bool ssid_typed_ = false;
    int tapped_ = kNothing;  // since the last call of show()
    std::optional<Page> shown_;
    uint32_t shown_revision_ = 0;
    bool shown_online_ = false;
};

}  // namespace tonnenticker
