#pragma once

#ifdef TONNENTICKER_DEV

#include <string>

namespace tonnenticker {

// Lets a test server on the developer's computer answer the board even if a firewall blocks
// connections to that computer: the computer connects to kPort on the board, and the board's
// HTTPS request to 127.0.0.1:kPort is passed on through this connection. The relay only sees
// encrypted data. One request at a time.
class TestRelay {
public:
    static constexpr int kPort = 8443;

    // Runs until the next restart. False if the port is not available.
    static bool start();
};

// Lets the developer's computer reach web and name server of the hotspot without joining it:
// kWebPort on the board leads to port 80, kDnsPort (UDP) to port 53. The network stack does not let
// the board call its own address in the hotspot, so DevicePlatform::serve_inside() has to open the
// same servers for connections within the board. Runs until the next restart.
class HotspotRelay {
public:
    static constexpr int kWebPort = 8080;
    static constexpr int kDnsPort = 8053;

    static bool start();

    // The same over USB, which needs no network and is the only way for credentials: sends one
    // request as it is, then returns what has come back since the last call.
    static bool ask(const std::string& request);
    static std::string answer();
};

}  // namespace tonnenticker

#endif
