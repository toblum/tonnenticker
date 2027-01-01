#include "web_server.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <utility>

namespace tonnenticker {

namespace {

// A phone that takes its answers slowly occupies about 7 KB on the board. With more of them there is
// not enough memory left for HTTPS, see test/phone_test.py.
constexpr size_t kMostConnections = 2;
// Those who wait for their answer take hardly any memory and must not be in the way of the others.
constexpr size_t kMostWaiting = 2;
constexpr uint32_t kLongestWaitMs = 40000;  // more than the longest HTTPS request
constexpr size_t kMuch = 1024;
constexpr int kBacklog = 2;
constexpr uint32_t kRequestMs = 8000;  // until a request is complete
constexpr uint32_t kAnswerMs = 10000;  // until the client has taken the whole answer
constexpr uint32_t kIdleMs = 30000;
// While others wait
constexpr uint32_t kIdleWhileOthersWaitMs = 1000;
constexpr uint32_t kLongestTurnMs = 10000;  // for those who always send the next request ahead
constexpr size_t kPieceSize = 512;
// For a file
constexpr uint32_t kSilenceMs = 10000;       // the client has probably gone
constexpr uint32_t kWholeFileMs = 5 * 60000;  // several times what the slowest WiFi takes
constexpr uint32_t kUnwantedFileMs = 30000;  // three times what a whole firmware usually takes
constexpr size_t kPiecesAtOnce = 8;  // about as much as the network stack of the board holds
#ifdef ARDUINO
constexpr int kSendFlags = MSG_DONTWAIT;
#else
constexpr int kSendFlags = MSG_DONTWAIT | MSG_NOSIGNAL;
#endif

// Unlike an assignment of {}, after which a string keeps its memory for later.
template <typename T>
void release(T& value) {
    T empty{};
    std::swap(value, empty);
}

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

const char* reason(int status) {
    switch (status) {
        case 200: return "OK";
        case 302: return "Found";
        case 404: return "Not Found";
        default: return "Error";
    }
}

}  // namespace

std::unique_ptr<WebServer> WebServer::open(const char* address, int port,
                                           const char* netmask) {
    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) return nullptr;
    const int on = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    auto* const raw = reinterpret_cast<sockaddr*>(&local);
    socklen_t length = sizeof local;
    in_addr mask{};
    if (inet_pton(AF_INET, address, &local.sin_addr) != 1 ||
        inet_pton(AF_INET, netmask, &mask) != 1 || bind(listener, raw, length) != 0 ||
        listen(listener, kBacklog) != 0 || getsockname(listener, raw, &length) != 0 ||
        fcntl(listener, F_SETFL, O_NONBLOCK) < 0) {
        close(listener);
        return nullptr;
    }
    return std::unique_ptr<WebServer>(
        new WebServer(listener, local.sin_addr.s_addr, mask.s_addr, ntohs(local.sin_port)));
}

WebServer::WebServer(int listener, uint32_t address, uint32_t netmask, int port)
    : listener_(listener), address_(address), netmask_(netmask), port_(port) {}

WebServer::~WebServer() {
    for (Connection& connection : connections_) hang_up(connection);
    close(listener_);
}

void WebServer::poll(uint32_t now_ms, const WebHandler& handler) {
    accept_new(now_ms);
    for (size_t i = 0; i < connections_.size();) {
        if (serve(connections_[i], now_ms, handler)) {
            ++i;
        } else {
            hang_up(connections_[i]);
            connections_.erase(connections_.begin() + i);
        }
    }
}

void WebServer::hang_up(Connection& connection) {
    if (connection.receiver) connection.receiver->cancel();
    close(connection.socket);
}

int WebServer::answering() const {
    return std::count_if(connections_.begin(), connections_.end(),
                         [](const Connection& connection) { return connection.answering; });
}

bool WebServer::sends_much() const {
    return std::any_of(connections_.begin(), connections_.end(), [](const Connection& connection) {
        return connection.answering &&
               connection.head.size() + connection.response.file.size() > kMuch;
    });
}

bool WebServer::full() const {
    const size_t waiting = std::count_if(connections_.begin(), connections_.end(),
                                         [](const Connection& other) { return other.waiting; });
    return connections_.size() >= kMostConnections + std::min(waiting, kMostWaiting);
}

bool WebServer::somebody_waits() const { return full() && is_ready(listener_, false); }

// Reading the rest of an unwanted file is only a courtesy. Nobody needs a login for that, so only one at a
// time gets it, and only while there is room for others.
bool WebServer::in_the_way(const Connection& connection) const {
    const auto first = std::find_if(connections_.begin(), connections_.end(), [](const Connection& other) {
        return other.file_left && !other.receiver;
    });
    return &*first != &connection || somebody_waits();
}

void WebServer::accept_new(uint32_t now_ms) {
    if (full()) {
        // Browsers keep connections open just in case. The oldest of these makes room, but only if
        // somebody is waiting.
        if (!somebody_waits()) return;
        const auto idle = [&](const Connection& connection) -> uint32_t {
            const bool busy = connection.answering || connection.closing || connection.file_left ||
                              connection.waiting ||
                              !connection.received.empty() || is_ready(connection.socket, false);
            return busy ? 0 : now_ms - connection.active_at_ms;
        };
        const auto oldest = std::max_element(
            connections_.begin(), connections_.end(),
            [&](const Connection& a, const Connection& b) { return idle(a) < idle(b); });
        if (idle(*oldest) < kIdleWhileOthersWaitMs) return;
        hang_up(*oldest);
        connections_.erase(oldest);
    }
    sockaddr_in peer{};
    socklen_t length = sizeof peer;
    const int accepted = accept(listener_, reinterpret_cast<sockaddr*>(&peer), &length);
    if (accepted < 0) return;
    if (((peer.sin_addr.s_addr ^ address_) & netmask_) != 0 || fcntl(accepted, F_SETFL, O_NONBLOCK) < 0) {
        close(accepted);
        return;
    }
    const int on = 1;
    setsockopt(accepted, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
    connections_.push_back({accepted, peer.sin_addr.s_addr, now_ms, now_ms});
}

bool WebServer::serve(Connection& connection, uint32_t now_ms, const WebHandler& handler) {
    if (connection.closing) {
        if (connection.given_up && somebody_waits()) return false;
        // Hanging up earlier could cost the client the end of the answer.
        char unwanted[64];
        const ssize_t size = recv(connection.socket, unwanted, sizeof unwanted, MSG_DONTWAIT);
        return (size > 0 || (size < 0 && would_block())) &&
               now_ms - connection.active_at_ms < kAnswerMs;
    }
    if (connection.waiting) {
        char next;
        const ssize_t size = recv(connection.socket, &next, 1, MSG_PEEK | MSG_DONTWAIT);
        if (size == 0 || (size < 0 && !would_block())) return false;  // has gone
        if (now_ms - connection.active_at_ms > kLongestWaitMs) return false;
        answer(connection, now_ms, handler);
        if (connection.waiting) return true;
    }
    if (!connection.answering && !connection.receiver && !connection.file_left) {
        if (!receive(connection, now_ms)) return false;
        const RequestParser& parser = connection.parser;
        if (!parser.complete() && !parser.error()) {
            const uint32_t patience_ms = parser.started() ? kRequestMs : kIdleMs;
            return now_ms - connection.active_at_ms < patience_ms;
        }
        answer(connection, now_ms, handler);
        if (connection.waiting) return true;
    }
    if (connection.receiver || connection.file_left) {
        if (!receive_file(connection, now_ms)) return false;
        if (!connection.receiver && connection.file_left && in_the_way(connection)) {
            connection.file_left = 0;
            connection.given_up = true;
        }
        if (connection.receiver || connection.file_left) return true;
        start_sending(connection, now_ms);
    }
    if (!send(connection, now_ms)) return false;
    return !connection.answering || now_ms - connection.active_at_ms < kAnswerMs;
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

void WebServer::answer(Connection& connection, uint32_t now_ms, const WebHandler& handler) {
    const RequestParser& parser = connection.parser;
    connection.last = parser.error() || !parser.keep_alive();
    if (parser.error()) {
        connection.response = {parser.error()};
    } else {
        WebRequest request = parser.request();
        request.peer = connection.peer;
        connection.response = handler(request);
        connection.waiting = connection.response.later;
        if (connection.waiting) return;
        if (request.file_size) {
            connection.file_left = *request.file_size;
            connection.receiver = std::exchange(connection.response.receiver, nullptr);
            connection.file_since_ms = connection.active_at_ms = now_ms;
            connection.last = true;
            if (connection.receiver || connection.file_left) return;
        }
    }
    start_sending(connection, now_ms);
}

// The answer comes only after the file, even if nobody wants it: a browser that is still sending would
// report a broken connection instead of the answer.
bool WebServer::receive_file(Connection& connection, uint32_t now_ms) {
    if (now_ms - connection.active_at_ms > kSilenceMs) return false;
    const uint32_t patience_ms = connection.receiver ? kWholeFileMs : kUnwantedFileMs;
    if (now_ms - connection.file_since_ms > patience_ms) {
        // The unwanted rest of something huge. Maybe the browser notices the answer all the same.
        if (connection.receiver) return false;
        connection.file_left = 0;
        connection.given_up = true;
    }
    for (size_t i = 0; i < kPiecesAtOnce && connection.file_left > 0; ++i) {
        if (connection.receiver && !connection.receiver->ready()) {
            connection.active_at_ms = now_ms;
            return true;
        }
        char piece[kPieceSize];
        std::string_view data = connection.received;  // came together with the head
        if (data.empty()) {
            const ssize_t size = recv(connection.socket, piece, sizeof piece, MSG_DONTWAIT);
            if (size == 0) return false;
            if (size < 0) return would_block();
            data = {piece, static_cast<size_t>(size)};
        }
        data = data.substr(0, connection.file_left);
        connection.file_left -= data.size();
        connection.active_at_ms = now_ms;
        const bool wanted = !connection.receiver || connection.receiver->write(data);
        connection.received.clear();
        if (!wanted) {
            connection.response = std::exchange(connection.receiver, nullptr)->finish();
            connection.file_since_ms = now_ms;
        }
    }
    if (connection.file_left == 0 && connection.receiver) {
        connection.response = std::exchange(connection.receiver, nullptr)->finish();
    }
    return true;
}

void WebServer::start_sending(Connection& connection, uint32_t now_ms) {
    const RequestParser& parser = connection.parser;
    connection.active_at_ms = now_ms;
    connection.answering = true;
    connection.sent = 0;
    if (somebody_waits()) {
        // The client will come back, after those who wait. What it has sent already comes first.
        const bool more = !connection.received.empty() || is_ready(connection.socket, false);
        if (!more || now_ms - connection.accepted_at_ms > kLongestTurnMs) connection.last = true;
    }
    WebResponse& response = connection.response;
    const size_t size = response.file.empty() ? response.body.size() : response.file.size();
    std::string head = "HTTP/1.1 " + std::to_string(response.status) + " " +
                       reason(response.status) + "\r\n" + std::string(response.headers) +
                       "Content-Length: " + std::to_string(size) + "\r\n" +
                       (connection.last ? "Connection: close\r\n" : "") + "\r\n";
    if (parser.head_only()) {
        response.file = {};
        release(response.body);
    }
    // In one piece, so that a short answer fits into one packet. Exactly as long as necessary: a slow
    // client may leave it here for a while.
    connection.head.reserve(head.size() + response.body.size());
    connection.head.append(head).append(response.body);
    release(response.body);
    release(connection.parser);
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
        const ssize_t size = ::send(connection.socket, rest.data(),
                                    std::min(rest.size(), kPieceSize), kSendFlags);
        if (size < 0) return would_block();
        connection.sent += size;
    }
    connection.answering = false;
    release(connection.response);
    release(connection.head);
    if (connection.last) {
        connection.closing = true;
        return shutdown(connection.socket, SHUT_WR) == 0;
    }
    connection.active_at_ms = now_ms;
    return true;
}

}  // namespace tonnenticker
