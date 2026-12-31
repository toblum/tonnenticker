#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "platform.h"
#include "setup.h"

namespace tonnenticker {

// The WiFi part of the setup over USB, for the web flasher: https://www.improv-wifi.com/serial/
//
// Whoever is connected can see the networks in reach and choose another one, nothing else.
// Neither the password nor the name of the stored network ever goes out, nor does anything about
// the address.
class Improv {
public:
    Improv(Platform& platform, Setup& setup) : platform_(platform), setup_(setup) {}

    // Call continuously, after Setup::update(). `updating`: a new firmware arrives over the WiFi, so
    // until the restart nobody may change it or search for others.
    void update(bool updating);

private:
    void receive(char byte);
    void execute(int command, const std::string& data);
    void connect(const std::string& data);
    void ask_for_networks();
    void send_networks();
    void send_state();
    void send_result(int command, const std::vector<std::string>& strings);
    void send(int type, const std::string& data);
    void send_error(int error);

    Platform& platform_;
    Setup& setup_;
    std::string packet_;  // received so far
    uint32_t received_at_ms_ = 0;
    bool updating_ = false;
    bool connecting_ = false;  // on behalf of the browser
    bool networks_wanted_ = false;
    std::optional<uint32_t> networks_sent_at_ms_;
};

}  // namespace tonnenticker
