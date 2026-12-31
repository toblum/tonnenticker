#include "phone_setup.h"

#include <string_view>

namespace tonnenticker {

namespace {

// Without i, l, o, 0 and 1. The length makes guessing hopeless also for somebody who has recorded
// a phone joining.
constexpr std::string_view kPasswordCharacters{"abcdefghjkmnpqrstuvwxyz23456789"};
constexpr int kPasswordLength = 10;

// The page asks every few seconds, but the phone may be away while the radio changes its channel.
constexpr uint32_t kInUseMs = 15000;
constexpr uint32_t kLongestGoodbyeMs = 60000;  // until a page has shown the end
constexpr uint32_t kGoodbyeMs = 3000;          // afterwards, for other phones and the last answer
constexpr uint32_t kServersStartMs = 2000;

constexpr std::string_view kToThePage =
    "Location: http://4.3.2.1/\r\n"  // kHotspotAddress
    "Cache-Control: no-store\r\n";

std::string load_password(Platform& platform) {
    std::string password;
    platform.load("hotspot", [&](std::string_view piece) { password += piece; });
    if (!password.empty()) return password;
    for (int i = 0; i < kPasswordLength; ++i) {
        password += kPasswordCharacters[platform.random() % kPasswordCharacters.size()];
    }
    platform.save("hotspot", password);
    return password;
}

}  // namespace

PhoneSetup::PhoneSetup(Platform& platform, Setup& setup)
    : platform_(platform), setup_(setup), web_(setup, platform) {}

void PhoneSetup::start() {
    if (password_.empty()) password_ = load_password(platform_);
    web_.start_session();
    on_ = true;
    serving_ = false;
    failed_ = !platform_.start_hotspot(kHotspotName, password_);
    served_at_ms_ = platform_.uptime_ms();
    asked_at_ms_.reset();
    entered_at_ms_.reset();
    finished_at_ms_.reset();
    told_at_ms_.reset();
}

void PhoneSetup::stop() {
    if (!on_) return;
    if (!failed_) platform_.stop_hotspot();
    on_ = failed_ = serving_ = false;
}

void PhoneSetup::update() {
    if (!on_) return;
    const uint32_t now_ms = platform_.uptime_ms();
    if (!failed_) {
        serving_ = platform_.serve_web([this](const WebRequest& request) { return answer(request); });
        if (serving_) {
            served_at_ms_ = now_ms;
        } else if (now_ms - served_at_ms_ > kServersStartMs) {
            platform_.stop_hotspot();  // nobody shall join a network that leads nowhere
            failed_ = true;
        }
    }
    if (setup_.step() != Setup::Step::kFinished) {
        finished_at_ms_.reset();
        told_at_ms_.reset();
        return;
    }
    if (!finished_at_ms_) finished_at_ms_ = now_ms;
    if (failed_ || (told_at_ms_ && now_ms - *told_at_ms_ > kGoodbyeMs) ||
        now_ms - *finished_at_ms_ > kLongestGoodbyeMs) {
        stop();
    }
}

bool PhoneSetup::in_use() const {
    return asked_at_ms_ && platform_.uptime_ms() - *asked_at_ms_ < kInUseMs;
}

bool PhoneSetup::being_filled_in() const {
    return entered_at_ms_ && platform_.uptime_ms() - *entered_at_ms_ < kInUseMs;
}

WebResponse PhoneSetup::answer(const WebRequest& request) {
    // Phones and computers look for a well-known page after joining. Being led elsewhere tells them
    // to show the page of the network. The same happens to any other page somebody opens.
    if (request.method == "GET" && request.host != kHotspotAddress) return {302, kToThePage};
    const WebResponse response = web_.answer(request, kHotspotAddress);
    if (response.status == 200) {
        asked_at_ms_ = platform_.uptime_ms();
        if (request.method == "POST") entered_at_ms_ = asked_at_ms_;
        if (setup_.step() == Setup::Step::kFinished && request.method == "POST" &&
            request.target == "/finished" && !told_at_ms_) {
            told_at_ms_ = asked_at_ms_;
        }
    }
    return response;
}

}  // namespace tonnenticker
