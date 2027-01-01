#pragma once

#include <optional>

#include "platform.h"

namespace tonnenticker {

class HttpCall;

// Owns the one request the platform can run at a time. Lives as long as the app and always sees a
// request through to its end, so whoever has started it may vanish at any moment.
class HttpClient {
public:
    explicit HttpClient(Platform& platform) : platform_(platform) {}
    HttpClient(const HttpClient&) = delete;
    HttpClient& operator=(const HttpClient&) = delete;

    // Call continuously.
    void update();

    bool running() const { return running_; }
    // While this is on, nobody can start a request.
    void hold(bool on) { held_ = on; }
    // Somebody would like to start one but may not.
    bool wanted() const { return refused_ || refused_before_; }

private:
    friend class HttpCall;

    Platform& platform_;
    bool running_ = false;
    bool held_ = false;
    bool refused_ = false;         // since the latest update()
    bool refused_before_ = false;  // between the two before
    HttpCall* caller_ = nullptr;  // null if nobody waits for the answer any more
};

// The requests of one caller, one after the other.
class HttpCall {
public:
    explicit HttpCall(HttpClient& client) : client_(client) {}
    ~HttpCall() { abandon(); }
    HttpCall(const HttpCall&) = delete;
    HttpCall& operator=(const HttpCall&) = delete;

    // `receiver` gets the pieces of the answer. False while any request is running, also an
    // abandoned one, or none may start.
    bool start(const HttpRequest& request, Platform::Receiver receiver);

    // From the start until poll() has returned the result.
    bool running() const { return receiver_ != nullptr; }

    // The result, once, after the last piece.
    std::optional<HttpResult> poll();

    // The receiver is never called again.
    void abandon();

private:
    friend class HttpClient;

    HttpClient& client_;
    Platform::Receiver receiver_;
    std::optional<HttpResult> result_;
};

}  // namespace tonnenticker
