#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "location.h"
#include "platform.h"
#include "schedule.h"

namespace tonnenticker {

// Why there are no dates.
enum class FetchError {
    kOffline,         // no complete response, for example no internet or an invalid certificate
    kUnknownAddress,  // not understood, or nobody knows the dates there
    kNoResult,        // the address is covered, but there are no dates for it
    kRateLimited,     // too many requests
    kInvalidApiKey,
    kProviderFailed,  // any other error, or a damaged response
};

// A service that knows the collections of an address. One object reads one response.
class Provider {
public:
    virtual ~Provider() = default;

    virtual HttpRequest request(const Location& location) const = 0;

    // Takes the response in pieces of any size, so it never has to be in memory as a whole.
    virtual void read(std::string_view piece) = 0;

    // Call after the last piece. Nothing if the response was damaged or incomplete.
    virtual std::optional<Schedule> finish() = 0;

    // What an HTTP status other than 200 means.
    virtual FetchError error(int status) const = 0;
};

}  // namespace tonnenticker
