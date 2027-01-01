#pragma once

#include <cstdint>
#include <ctime>
#include <optional>

#include "dates_request.h"
#include "location.h"
#include "platform.h"
#include "schedule.h"

namespace tonnenticker {

// Keeps the stored dates up to date: one request a day at a time that differs between devices.
// After a failure it waits longer and longer, or as long as the server says. What it knows about
// earlier requests survives a restart.
class DatesUpdater {
public:
    // Does nothing without a stored location. Create a new one after the location has changed.
    DatesUpdater(Platform& platform, HttpClient& client);

    // Call continuously. Returns new dates without those in the past, and fetches them again soon if they could not be stored.
    // `current` are the dates known so far, or null. Future ones are never given up for none.
    // Without `may_start` it only completes a request that is already running.
    std::optional<Schedule> update(std::optional<std::time_t> now, const Schedule* current,
                                   bool may_start = true);

    // Whether there was a stored location at the beginning.
    bool has_location() const { return location_.has_value(); }

    // The same for dates that somebody else has just fetched for this location. `current` are those
    // known so far there.
    std::optional<Schedule> adopt(Schedule schedule, std::time_t now, const Schedule* current);

    // When the dates were last updated, if that is at least three days ago.
    std::optional<std::time_t> outdated_since(std::optional<std::time_t> now) const;

    // Whether the provider has refused the API key in the latest request.
    bool key_rejected() const { return key_rejected_; }

private:
    // Stored under "fetch"
    struct Record {
        long long second_of_day;  // of the daily request, in UTC
        long long updated_at;
        long long next_at;
        int failures;  // in a row, including a request that is still running
    };

    void create_record(std::time_t now);
    void load_record();
    void save_record();
    void start(std::time_t now);
    std::optional<Schedule> accept(DatesRequest::Result result, std::time_t now,
                                   const Schedule* current);

    Platform& platform_;
    std::optional<Location> location_;
    std::optional<Record> record_;  // missing until the first request
    DatesRequest request_;
    bool key_rejected_ = false;
};

}  // namespace tonnenticker
