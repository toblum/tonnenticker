#pragma once

#include <functional>
#include <string>
#include <vector>

namespace tonnenticker {

struct Request {
    std::string method;
    std::string target;  // path and query
};

struct Response {
    int status = 200;
    std::string content_type = "text/plain";
    std::string body;
};

// Just enough HTTP for the simulator page. Reachable from this computer only.
class WebServer {
public:
    using Handler = std::function<Response(const Request&)>;

    // Port 0 picks a free one. Throws std::system_error if the port is taken.
    WebServer(int port, Handler handler);
    ~WebServer();
    WebServer(const WebServer&) = delete;
    WebServer& operator=(const WebServer&) = delete;

    int port() const { return port_; }

    // Answers pending requests, waiting at most timeout_ms for one.
    void poll(int timeout_ms);

private:
    struct Connection {
        int fd;
        std::string received;
    };

    // Returns false once the connection is finished.
    bool serve(Connection& connection);

    Handler handler_;
    int listener_;
    int port_;
    std::vector<Connection> connections_;
};

}  // namespace tonnenticker
