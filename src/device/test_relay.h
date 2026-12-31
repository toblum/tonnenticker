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

}  // namespace tonnenticker

#endif
