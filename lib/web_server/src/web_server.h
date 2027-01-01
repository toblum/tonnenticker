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
    // Listens at this IPv4 address only, for devices in the same network. The latter matters
    // on the board: it accepts packets for any of its addresses from any of its networks. Port 0
    // picks a free one. Null if the address is not available.
    static std::unique_ptr<WebServer> open(const char* address, int port,
                                           const char* netmask = "255.255.255.0");
    ~WebServer();
    WebServer(const WebServer&) = delete;
    WebServer& operator=(const WebServer&) = delete;

    int port() const { return port_; }

    int connections() const { return static_cast<int>(connections_.size()); }
    int answering() const;  // of these, still sending
    bool sends_much() const;  // something that takes kilobytes, see Platform

    // `now_ms` as in Platform::uptime_ms()
    void poll(uint32_t now_ms, const WebHandler& handler);

private:
    struct Connection {
        int socket;
        uint32_t peer;
        uint32_t accepted_at_ms;
        uint32_t active_at_ms;  // beginning of the current request or answer, or end of the latest
        std::string received = {};  // not used yet: the beginning of the next request
        RequestParser parser = {};
        // While a file arrives
        size_t file_left = 0;
        WebReceiver* receiver = nullptr;  // null if nobody wants it (any more)
        uint32_t file_since_ms = 0;
        bool given_up = false;  // the client may still be sending it
        bool waiting = false;  // for an answer that may only come later
        // While answering
        bool answering = false;
        WebResponse response = {};
        std::string head = {};
        size_t sent = 0;
        bool last = false;     // nothing is answered afterwards
        bool closing = false;  // all is sent, the client has to hang up
    };

    WebServer(int listener, uint32_t address, uint32_t netmask, int port);
    void accept_new(uint32_t now_ms);
    // False when the connection is over.
    bool serve(Connection& connection, uint32_t now_ms, const WebHandler& handler);
    bool receive(Connection& connection, uint32_t now_ms);
    bool full() const;
    bool somebody_waits() const;
    bool in_the_way(const Connection& connection) const;
    void answer(Connection& connection, uint32_t now_ms, const WebHandler& handler);
    // False when the connection is over.
    bool receive_file(Connection& connection, uint32_t now_ms);
    void start_sending(Connection& connection, uint32_t now_ms);
    static void hang_up(Connection& connection);
    bool send(Connection& connection, uint32_t now_ms);

    const int listener_;
    const uint32_t address_;  // both in network byte order
    const uint32_t netmask_;
    const int port_;
    std::vector<Connection> connections_;
};

}  // namespace tonnenticker
