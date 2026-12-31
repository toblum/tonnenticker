#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "platform.h"
#include "request_parser.h"

namespace tonnenticker {

// A small web server on plain sockets, the same on the board and on the PC. It never blocks and
// needs no task of its own: whoever owns it calls poll() all the time. Slow, silent and hostile
// clients only cost one of its few connections, and that not for long.
class WebServer {
public:
    // Listens at this IPv4 address only, for devices in the same /24 network. The latter matters
    // on the board: it accepts packets for any of its addresses from any of its networks. Port 0
    // picks a free one. Null if the address is not available.
    static std::unique_ptr<WebServer> open(const char* address, int port);
    ~WebServer();
    WebServer(const WebServer&) = delete;
    WebServer& operator=(const WebServer&) = delete;

    int port() const { return port_; }

    // `now_ms` as in Platform::uptime_ms()
    void poll(uint32_t now_ms, const WebHandler& handler);

private:
    struct Connection {
        int socket;
        uint32_t active_at_ms;
        std::string received = {};  // not used yet: the beginning of the next request
        RequestParser parser = {};
        // While answering
        bool answering = false;
        WebResponse response = {};
        std::string head = {};
        size_t sent = 0;
        bool last = false;
    };

    WebServer(int listener, uint32_t network, int port);
    void accept_new(uint32_t now_ms);
    // False when the connection is over.
    bool serve(Connection& connection, uint32_t now_ms, const WebHandler& handler);
    bool receive(Connection& connection, uint32_t now_ms);
    void answer(Connection& connection, const WebHandler& handler);
    bool send(Connection& connection, uint32_t now_ms);

    const int listener_;
    const uint32_t network_;
    const int port_;
    std::vector<Connection> connections_;
};

}  // namespace tonnenticker
