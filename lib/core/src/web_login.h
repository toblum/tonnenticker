#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "platform.h"

namespace tonnenticker {

// Who may use the web page at home. The display shows a PIN, and whoever knows it gets a token that
// goes with every request. Nothing of this is stored, a restart ends it all.
class WebLogin {
public:
    explicit WebLogin(Platform& platform) : platform_(platform) {}
    WebLogin(const WebLogin&) = delete;
    WebLogin& operator=(const WebLogin&) = delete;

    // Call continuously.
    void update();

    // Call whenever somebody at the display wants a PIN. It is good for one login within ten
    // minutes. Nobody has to wait for earlier mistakes any longer: they were about another PIN.
    void create_pin();
    // Six digits, or empty if there is none right now.
    const std::string& pin() const { return pin_; }

    struct Result {
        std::string token = {};  // empty if refused
        uint32_t wait_s = 0;     // this client gets no other try before that
        // Too many clients have guessed. Only another PIN helps, which only somebody at the display gets.
        bool exhausted = false;
    };
    // After a wrong PIN the client at this address has to wait, longer each time. The others do not,
    // or anybody could keep the owner out.
    Result log_in(uint32_t peer, std::string_view pin);

    // `authorization` as in WebRequest.
    bool allows(const std::string& authorization) const;
    void log_out(const std::string& authorization);

private:
    struct Mistakes {
        uint32_t peer;
        int count;
        uint32_t at_ms;  // the latest one
    };
    struct Session {
        std::string token;
        uint32_t since_ms;
    };

    Platform& platform_;
    std::string pin_;
    uint32_t pin_since_ms_ = 0;
    std::vector<Mistakes> mistakes_;
    std::vector<Session> sessions_;  // the oldest first
};

// 128 bits, in hexadecimal
std::string random_token(Platform& platform);

}  // namespace tonnenticker
