#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/stream_buffer.h>

#include <atomic>
#include <mutex>
#include <optional>

#include "platform.h"

namespace tonnenticker {

// One HTTPS request at a time, in a task of its own so that the app keeps running.
//
// The response is never in memory as a whole: the task waits until the app has fetched the
// previous pieces with poll(). Server certificates are checked against the root certificates
// built into the framework, so a server may change its certificate or its CA. Whether they have
// expired is only checked while the clock is known.
//
// A response that is too large or takes too long in total counts as incomplete.
class HttpsRequest {
public:
    HttpsRequest();

    // See Platform::start_http() and Platform::poll_http(). Call both from the same task.
    bool start(const HttpRequest& request);
    std::optional<HttpResult> poll(const Platform::Receiver& receiver);

#ifdef TONNENTICKER_DEV
    bool running() const { return active_; }
    // Least free stack of the latest request in bytes.
    uint32_t stack_reserve() const { return stack_reserve_; }
#endif

private:
    static void run(void* self);
    HttpResult perform();
    void set_socket(int socket);

    HttpRequest request_;
    StreamBufferHandle_t pieces_;
    bool active_ = false;             // only used by the app
    std::atomic<bool> finished_{false};  // set by the task as the last thing it does
    HttpResult result_{0};
    uint32_t started_at_ms_ = 0;
    std::atomic<bool> too_late_{false};
    std::mutex socket_mutex_;  // so that poll() never closes a socket that is no longer ours
    int socket_ = -1;          // while a response may arrive
#ifdef TONNENTICKER_DEV
    std::atomic<uint32_t> stack_reserve_{0};
#endif
};

}  // namespace tonnenticker
