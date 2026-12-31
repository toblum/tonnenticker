#include "web_login.h"

#include <algorithm>
#include <cstdio>

namespace tonnenticker {

namespace {

constexpr uint32_t kPinMs = 10 * 60 * 1000;
constexpr uint32_t kSessionMs = 60 * 60 * 1000;
constexpr size_t kMostSessions = 2;  // for example a phone and a computer
constexpr uint32_t kLongestWaitS = 60;
// With all of them guessing all the time, about 500 of the million PINs are tried before one expires.
constexpr size_t kMostPeers = 32;
constexpr std::string_view kScheme = "Bearer ";

// 2, 4, 8, ... seconds
uint32_t wait_after(int mistakes) {
    return mistakes > 5 ? kLongestWaitS : 1u << mistakes;
}

// Takes the same time wherever the difference is.
bool same_secret(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    unsigned difference = 0;
    for (size_t i = 0; i < a.size(); ++i) difference |= static_cast<unsigned char>(a[i] ^ b[i]);
    return difference == 0;
}

bool belongs_to(const std::string& authorization, const std::string& token) {
    return authorization.compare(0, kScheme.size(), kScheme) == 0 &&
           same_secret(std::string_view(authorization).substr(kScheme.size()), token);
}

}  // namespace

std::string random_token(Platform& platform) {
    std::string token;
    for (int i = 0; i < 4; ++i) {
        char part[9];
        std::snprintf(part, sizeof part, "%08lx", static_cast<unsigned long>(platform.random()));
        token += part;
    }
    return token;
}

void WebLogin::update() {
    const uint32_t now_ms = platform_.uptime_ms();
    if (!pin_.empty() && now_ms - pin_since_ms_ > kPinMs) pin_.clear();
    while (!sessions_.empty() && now_ms - sessions_.front().since_ms > kSessionMs) {
        sessions_.erase(sessions_.begin());
    }
}

void WebLogin::create_pin() {
    char pin[7];
    std::snprintf(pin, sizeof pin, "%06lu",
                  static_cast<unsigned long>(platform_.random() % 1000000));
    pin_ = pin;
    pin_since_ms_ = platform_.uptime_ms();
    mistakes_.clear();
}

WebLogin::Result WebLogin::log_in(uint32_t peer, std::string_view pin) {
    if (pin_.empty()) return {};
    const uint32_t now_ms = platform_.uptime_ms();
    auto mistakes = std::find_if(mistakes_.begin(), mistakes_.end(),
                                 [&](const Mistakes& other) { return other.peer == peer; });
    if (mistakes != mistakes_.end()) {
        const uint32_t wait_ms = wait_after(mistakes->count) * 1000;
        const uint32_t waited_ms = now_ms - mistakes->at_ms;
        if (waited_ms < wait_ms) return {"", (wait_ms - waited_ms + 999) / 1000};
    } else if (mistakes_.size() == kMostPeers) {
        return {"", kLongestWaitS};
    }
    if (!same_secret(pin, pin_)) {
        if (mistakes == mistakes_.end()) {
            mistakes_.push_back({peer, 0, 0});
            mistakes = mistakes_.end() - 1;
        }
        ++mistakes->count;
        mistakes->at_ms = now_ms;
        return {"", wait_after(mistakes->count)};
    }
    pin_.clear();
    mistakes_ = {};
    if (sessions_.size() == kMostSessions) sessions_.erase(sessions_.begin());
    sessions_.push_back({random_token(platform_), now_ms});
    return {sessions_.back().token, 0};
}

bool WebLogin::allows(const std::string& authorization) const {
    return std::any_of(sessions_.begin(), sessions_.end(), [&](const Session& session) {
        return belongs_to(authorization, session.token);
    });
}

void WebLogin::log_out(const std::string& authorization) {
    sessions_.erase(std::remove_if(sessions_.begin(), sessions_.end(),
                                   [&](const Session& session) {
                                       return belongs_to(authorization, session.token);
                                   }),
                    sessions_.end());
}

}  // namespace tonnenticker
