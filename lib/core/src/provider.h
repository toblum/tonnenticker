#pragma once

#include <optional>
#include <string_view>

#include "schedule.h"

namespace tonnenticker {

// A service that knows the collections of an address. One object reads one response.
class Provider {
public:
    virtual ~Provider() = default;

    // Takes the response in pieces of any size, so it never has to be in memory as a whole.
    virtual void read(std::string_view piece) = 0;

    // Call after the last piece. Nothing if the response was damaged or incomplete.
    virtual std::optional<Schedule> finish() = 0;
};

}  // namespace tonnenticker
