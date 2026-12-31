#include "web_server.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>

namespace tonnenticker {

namespace {

// A phone that takes its answers slowly occupies about 7 KB on the board. With more of them there is
// not enough memory left for HTTPS, see test/phone_test.py.
constexpr size_t kMostConnections = 3;
constexpr int kBacklog = 2;
// Until a request is complete or some more of an answer is sent
constexpr uint32_t kPatienceMs = 8000;
constexpr uint32_t kIdleMs = 30000;
constexpr uint32_t kIdleWhileOthersWaitMs = 1000;
constexpr size_t kPieceSize = 512;
#ifdef ARDUINO
constexpr int kSendFlags = MSG_DONTWAIT;
#else
constexpr int kSendFlags = MSG_DONTWAIT | MSG_NOSIGNAL;
#endif

bool would_block() { return errno == EAGAIN || errno == EWOULDBLOCK; }

// Whether something is waiting there (or whether there is much room for sending).
bool is_ready(int socket, bool for_sending) {
    fd_set sockets;
    FD_ZERO(&sockets);
    FD_SET(socket, &sockets);
    timeval no_time{};
    return select(socket + 1, for_sending ? nullptr : &sockets, for_sending ? &sockets : nullptr,
                  nullptr, &no_time) > 0;
}

uint32_t network_of(const in_addr& address) { return ntohl(address.s_addr) >> 8; }

const char* reason(int status) {
    switch (status) {
        case 200: return "OK";
        case 302: return "Found";
        case 404: return "Not Found";
        default: return "Error";
    }
}

}  // namespace

std::unique_ptr<WebServer> WebServer::open(const char* address, int port) {
    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) return nullptr;
    const int on = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    auto* const raw = reinterpret_cast<sockaddr*>(&local);
    socklen_t length = sizeof local;
    if (inet_pton(AF_INET, address, &local.sin_addr) != 1 || bind(listener, raw, length) != 0 ||
        listen(listener, kBacklog) != 0 || getsockname(listener, raw, &length) != 0 ||
        fcntl(listener, F_SETFL, O_NONBLOCK) < 0) {
        close(listener);
        return nullptr;
    }
    return std::unique_ptr<WebServer>(
        new WebServer(listener, network_of(local.sin_addr), ntohs(local.sin_port)));
}

WebServer::WebServer(int listener, uint32_t network, int port)
    : listener_(listener), network_(network), port_(port) {}

WebServer::~WebServer() {
    for (const Connection& connection : connections_) close(connection.socket);
    close(listener_);
}

void WebServer::poll(uint32_t now_ms, const WebHandler& handler) {
    accept_new(now_ms);
    for (size_t i = 0; i < connections_.size();) {
        if (serve(connections_[i], now_ms, handler)) {
            ++i;
        } else {
            close(connections_[i].socket);
            connections_.erase(connections_.begin() + i);
        }
    }
}

void WebServer::accept_new(uint32_t now_ms) {
    if (connections_.size() == kMostConnections) {
        // Browsers keep connections open just in case. The oldest of these makes room, but only if
        // somebody is waiting.
        if (!is_ready(listener_, false)) return;
        const auto oldest = std::max_element(
            connections_.begin(), connections_.end(), [&](const Connection& a, const Connection& b) {
                const auto idle = [&](const Connection& connection) {
                    return connection.answering ? 0 : now_ms - connection.active_at_ms + 1;
                };
                return idle(a) < idle(b);
            });
        if (oldest->answering || now_ms - oldest->active_at_ms < kIdleWhileOthersWaitMs) return;
        close(oldest->socket);
        connections_.erase(oldest);
    }
    sockaddr_in peer{};
    socklen_t length = sizeof peer;
    const int accepted = accept(listener_, reinterpret_cast<sockaddr*>(&peer), &length);
    if (accepted < 0) return;
    if (network_of(peer.sin_addr) != network_ || fcntl(accepted, F_SETFL, O_NONBLOCK) < 0) {
        close(accepted);
        return;
    }
    const int on = 1;
    setsockopt(accepted, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
    connections_.push_back({accepted, now_ms});
}

bool WebServer::serve(Connection& connection, uint32_t now_ms, const WebHandler& handler) {
    if (!connection.answering) {
        if (!receive(connection, now_ms)) return false;
        const RequestParser& parser = connection.parser;
        if (!parser.complete() && !parser.error()) {
            const uint32_t patience_ms = parser.started() ? kPatienceMs : kIdleMs;
            return now_ms - connection.active_at_ms < patience_ms;
        }
        answer(connection, handler);
        connection.active_at_ms = now_ms;
    }
    if (!send(connection, now_ms)) return false;
    return !connection.answering || now_ms - connection.active_at_ms < kPatienceMs;
}

bool WebServer::receive(Connection& connection, uint32_t now_ms) {
    char piece[kPieceSize];
    std::string& received = connection.received;
    if (received.empty()) {
        const ssize_t size = recv(connection.socket, piece, sizeof piece, MSG_DONTWAIT);
        if (size == 0) return false;
        if (size < 0) return would_block();
        received.assign(piece, size);
    }
    // The time counts from the first byte, so that nobody can go on forever byte by byte.
    if (!connection.parser.started()) connection.active_at_ms = now_ms;
    received.erase(0, connection.parser.read(received));
    return true;
}

void WebServer::answer(Connection& connection, const WebHandler& handler) {
    const RequestParser& parser = connection.parser;
    connection.answering = true;
    connection.sent = 0;
    connection.last = parser.error() || !parser.keep_alive();
    connection.response = parser.error() ? WebResponse{parser.error()} : handler(parser.request());
    WebResponse& response = connection.response;
    const size_t size = response.file.empty() ? response.body.size() : response.file.size();
    connection.head = "HTTP/1.1 " + std::to_string(response.status) + " " +
                      reason(response.status) + "\r\n" + std::string(response.headers) +
                      "Content-Length: " + std::to_string(size) + "\r\n" +
                      (connection.last ? "Connection: close\r\n" : "") + "\r\n";
    if (parser.head_only()) {
        response.file = {};
    } else {
        connection.head += response.body;  // so that a short answer fits into one packet
    }
    response.body = {};
}

bool WebServer::send(Connection& connection, uint32_t now_ms) {
    const std::string& head = connection.head;
    const std::string_view body = connection.response.file;
    while (connection.sent < head.size() + body.size()) {
        // The network stack of the board says no as soon as half of its 6 KB for this connection is in
        // use. In small pieces it hardly gets beyond that.
        if (!is_ready(connection.socket, true)) return true;
        const std::string_view rest = connection.sent < head.size()
                                          ? std::string_view(head).substr(connection.sent)
                                          : body.substr(connection.sent - head.size());
        const ssize_t size = ::send(connection.socket, rest.data(), std::min(rest.size(), kPieceSize), kSendFlags);
        if (size < 0) return would_block();
        connection.sent += size;
        connection.active_at_ms = now_ms;
    }
    if (connection.last) return false;
    connection.answering = false;
    connection.response = {};
    connection.head = {};
    connection.parser = {};
    return true;
}

}  // namespace tonnenticker
