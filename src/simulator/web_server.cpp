#include "web_server.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <sstream>
#include <system_error>

namespace tonnenticker {

namespace {

constexpr size_t kMaxRequestSize = 16 * 1024;

void send_all(int fd, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const ssize_t count = send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (count <= 0) return;  // the browser went away
        sent += count;
    }
}

}  // namespace

WebServer::WebServer(int port, Handler handler) : handler_(std::move(handler)) {
    listener_ = socket(AF_INET, SOCK_STREAM, 0);
    const int on = 1;
    setsockopt(listener_, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    auto* raw_address = reinterpret_cast<sockaddr*>(&address);
    socklen_t length = sizeof address;
    if (bind(listener_, raw_address, length) != 0 || listen(listener_, 16) != 0 ||
        getsockname(listener_, raw_address, &length) != 0) {
        const int error = errno;
        close(listener_);
        throw std::system_error(error, std::generic_category(), "Port " + std::to_string(port));
    }
    port_ = ntohs(address.sin_port);
}

WebServer::~WebServer() {
    for (const Connection& connection : connections_) close(connection.fd);
    close(listener_);
}

void WebServer::poll(int timeout_ms) {
    std::vector<pollfd> fds{{listener_, POLLIN, 0}};
    for (const Connection& connection : connections_) fds.push_back({connection.fd, POLLIN, 0});
    if (::poll(fds.data(), fds.size(), timeout_ms) <= 0) return;

    std::vector<Connection> open;
    for (size_t i = 0; i < connections_.size(); ++i) {
        if (fds[i + 1].revents == 0 || serve(connections_[i])) {
            open.push_back(std::move(connections_[i]));
        } else {
            close(connections_[i].fd);
        }
    }
    connections_ = std::move(open);

    if (fds[0].revents != 0) {
        const int fd = accept(listener_, nullptr, nullptr);
        if (fd >= 0) connections_.push_back({fd, {}});
    }
}

bool WebServer::serve(Connection& connection) {
    char buffer[4096];
    const ssize_t count = recv(connection.fd, buffer, sizeof buffer, 0);
    if (count <= 0) return false;
    connection.received.append(buffer, count);
    if (connection.received.find("\r\n\r\n") == std::string::npos) {
        return connection.received.size() < kMaxRequestSize;
    }

    Request request;
    std::istringstream(connection.received) >> request.method >> request.target;
    const Response response = handler_(request);

    std::ostringstream out;
    out << "HTTP/1.1 " << response.status << " \r\n"
        << "Content-Type: " << response.content_type << "\r\n"
        << "Content-Length: " << response.body.size() << "\r\n"
        << "Cache-Control: no-store\r\n"
        << "Connection: close\r\n\r\n"
        << response.body;
    send_all(connection.fd, out.str());
    return false;
}

}  // namespace tonnenticker
