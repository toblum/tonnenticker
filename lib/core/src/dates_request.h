#pragma once

#include <cstdint>
#include <ctime>
#include <optional>

#include "binable.h"
#include "http_client.h"
#include "location.h"
#include "platform.h"
#include "provider.h"
#include "schedule.h"

namespace tonnenticker {

// Asks the provider for the dates at a location, one request at a time. Used for the daily
// update and for checking an address before it is stored.
class DatesRequest {
public:
    struct Result {
        std::optional<Schedule> schedule;  // contains at least one date, possibly past
        FetchError error;                  // only if there is no schedule
        std::optional<uint32_t> wait_s;    // the server wants no further request before that
    };

    DatesRequest(Platform& platform, HttpClient& client) : platform_(platform), call_(client) {}

    // False while another request is running.
    bool start(const Location& location);
    bool running() const { return provider_.has_value(); }

    // Call continuously while running. Returns the result once.
    std::optional<Result> poll();

private:
    Platform& platform_;
    std::optional<Binable> provider_;  // while running
    HttpCall call_;
};

}  // namespace tonnenticker
