#pragma once

#include <cstdint>
#include <string>

#include "http_client.h"
#include "platform.h"
#include "texts.h"
#include "web_login.h"

namespace tonnenticker {

// Which firmware fits this device. Each image carries this name, and a device refuses every other.
// Change it for another board, and also if partitions.csv ever changes: an update over WiFi leaves the
// old partitions where they are.
constexpr char kFirmwareProject[] = "tonnenticker-2432S024C";

// Installs a new firmware that a browser sends, into the slot the running one does not use. Whatever
// goes wrong, the running one stays. Only a whole and proper image for this device gets started.
class FirmwareUpdate : public WebReceiver {
public:
    FirmwareUpdate(Platform& platform, const HttpClient& http, const WebLogin& login)
        : platform_(platform), http_(http), login_(login) {}

    // Prepares for a file of this size. Returns the problem, or null: then the file may come. The texts
    // have to last until the end. The update ends together with the login it belongs to, see
    // WebLogin::allows(). `id` is what the page calls this upload.
    const char* start(size_t size, const Texts& text, const std::string& authorization, const std::string& id);

    // From start() until the restart or the failure
    bool active() const { return state_ != State::kIdle; }
    // The device is about to restart with the new firmware.
    bool installed() const { return state_ == State::kInstalled; }
    // The same browser may send it again, even by itself, if the answer has got lost. Another file from there
    // has another id.
    bool installed_for(const std::string& authorization, const std::string& id) const {
        return installed() && authorization == authorization_ && !id.empty() && id == id_;
    }
    WebResponse installed_answer() const;
    int percent() const { return static_cast<int>(written_ * uint64_t{100} / size_); }
    // Of the new one, empty until it is known
    const std::string& version() const { return version_; }

    // Call continuously. Restarts the device after an update.
    void update();

    // WebReceiver
    bool ready() override;
    bool write(std::string_view piece) override;
    WebResponse finish() override;
    void cancel() override;

private:
    enum class State { kIdle, kReceiving, kInstalled };

    const char* check_head();
    bool fail(const char* problem);

    Platform& platform_;
    const HttpClient& http_;
    const WebLogin& login_;
    const Texts* text_ = nullptr;
    std::string authorization_;
    std::string id_;
    State state_ = State::kIdle;
    size_t size_ = 1;
    size_t written_ = 0;  // to the slot
    std::string head_;    // the beginning, until there is enough of it to judge the file
    std::string version_;
    const char* problem_ = nullptr;
    uint32_t installed_at_ms_ = 0;
};

// A new firmware has to prove itself, or the next restart leads back to the one before. It has done so
// as soon as the app has been running and could be updated again for a while.
class FirmwareTrial {
public:
    explicit FirmwareTrial(Platform& platform)
        : platform_(platform), since_ms_(platform.uptime_ms()),
          running_(platform.firmware().state == Firmware::State::kOnTrial) {}

    // Call continuously. `web_works`: the page can be reached, or there is no network anyway. This must
    // hold all the time. A single moment is not enough: without a page the device restarts at last, and
    // then the network is the first to go, while the app is still running.
    void update(bool web_works);

private:
    Platform& platform_;
    uint32_t since_ms_;
    bool running_;
};

}  // namespace tonnenticker
