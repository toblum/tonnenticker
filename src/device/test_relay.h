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

// Asks the web server of the hotspot over USB, which needs no network and is the only way for
// credentials. The network stack does not let the board call its own address in the hotspot, so
// DevicePlatform::serve_also_at() has to open the servers at 127.0.0.1, too.
class UsbPhone {
public:
    // Sends one request as it is.
    static bool ask(const std::string& request);
    // What has come back since the last call.
    static std::string answer();
    static void hang_up();
};

}  // namespace tonnenticker

#endif
