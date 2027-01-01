#pragma once

#include <optional>
#include <string>
#include <utility>

#include "firmware_update.h"
#include "platform.h"
#include "schedule.h"
#include "settings.h"
#include "setup.h"
#include "web_answers.h"
#include "web_login.h"

namespace tonnenticker {

// The web page in the network at home, for all settings. Only a login with the PIN from the display
// opens it. Without the token from there nobody learns more than the page itself and its texts.
//
//   GET  /            the page, see web/settings.html
//   GET  /hello       {"session":...,"updating":false,"version":"1.2.3","trial":false,"returned":false}:
//                     the first is random and new with each start of the device, the others are about
//                     its firmware. "updating" while a file arrives and until the restart
//   GET  /texts/de, /texts/en
//   POST /login       {"pin":"123456","language":"de"} -> {"token":...} or {"problem":...}
//
// While the device talks to another server, the memory is short. Until that is over, seconds later, the
// longer answers have to wait: the page, texts, settings and countries.
//
// With "Authorization: Bearer <token>", otherwise 401:
//
//   GET  /settings    everything there is to set, but of the API key only whether there is one
//   POST /settings    any part of it. Applies at once, or not at all if anything is wrong:
//                     reminder_start, reminder_end, led_brightness, auto_brightness, brightness,
//                     rotated, night_mode, night_start, night_end (see kNumberSettings),
//                     color_<type>, hidden_<type> or, alone, language
//   POST /address, /api-key    start a check, only success changes anything
//   POST /remove-api-key
//   POST /save-anyway {"attempt":"3"}, see WebSetup. Refused if that is not the latest check
//   GET  /state       how the latest check goes: its "attempt", whether it is still "checking", its
//                     "failure", and the latest attempt "saved"
//   GET  /countries, GET and POST /places, /streets, see WebAddress
//   POST /update      a new firmware as "application/octet-stream", see FirmwareUpdate. Until then or
//                     until the restart everything else that changes something is refused
//   POST /logout
class WebSettings {
public:
    WebSettings(Platform& platform, Setup& setup, WebLogin& login, Settings& settings,
                FirmwareUpdate& update);
    WebSettings(const WebSettings&) = delete;
    WebSettings& operator=(const WebSettings&) = delete;

    // What the page shows besides. The schedule may be null.
    struct Status {
        const Schedule* schedule;
        bool key_rejected;
        bool resetting;  // somebody at the display is about to erase everything
        bool asking;     // the device asks another server, or is about to
    };
    WebResponse answer(const WebRequest& request, const Status& status);

    // Whether settings or language have changed, once.
    bool take_change() { return std::exchange(changed_, false); }

private:
    WebResponse log_in(const WebRequest& request, const WebEntries& entries);
    WebResponse get(const std::string& target, const Status& status);
    WebResponse post(const std::string& target, const WebEntries& entries);
    WebResponse receive_firmware(const WebRequest& request, const Status& status);
    bool idle() const;
    std::string change(const WebEntries& entries);
    std::string check_api_key(const std::string& key);
    std::string settings(const Status& status) const;
    std::string state(const std::string& problem = "") const;
    const Texts& text() const { return texts(setup_.language()); }

    Platform& platform_;
    Setup& setup_;
    WebLogin& login_;
    Settings& settings_;
    FirmwareUpdate& update_;
    WebAddress address_;
    std::string session_;
    bool changed_ = false;
};

}  // namespace tonnenticker
