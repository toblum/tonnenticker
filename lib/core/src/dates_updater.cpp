#include "dates_updater.h"

#include <algorithm>
#include <charconv>
#include <string>
#include <string_view>
#include <utility>

#include "binable.h"
#include "calendar.h"

namespace tonnenticker {

namespace {

constexpr long long kDay = 24 * 3600;
constexpr long long kFirstRetry = 5 * 60;
constexpr long long kLongestRetry = 6 * 3600;
constexpr long long kRateLimitWait = 3600;  // if the server does not say how long
// Even if the server asks for more: a single broken header must not stop the updates for months.
constexpr long long kLongestWait = 7 * kDay;
constexpr long long kOutdatedAfter = 3 * kDay;

long long wait_after(int failures) {
    long long wait = kFirstRetry;
    for (int i = 1; i < failures && wait < kLongestRetry; ++i) wait *= 2;
    return std::min(wait, kLongestRetry);
}

bool has_date_from(const Schedule& schedule, Day day) {
    return std::any_of(schedule.pickups.begin(), schedule.pickups.end(),
                       [&](const Schedule::Pickup& pickup) { return pickup.day >= day; });
}

}  // namespace

DatesUpdater::DatesUpdater(Platform& platform, HttpClient& client)
    : platform_(platform), location_(load_location(platform)), request_(platform, client) {
    load_record();
}

std::optional<Schedule> DatesUpdater::update(std::optional<std::time_t> now,
                                             const Schedule* current, bool may_start) {
    if (request_.running()) {
        std::optional<DatesRequest::Result> result = request_.poll();
        if (!result || !now) return std::nullopt;
        return accept(std::move(*result), *now, current);
    }
    if (!location_ || !now || !may_start) return std::nullopt;
    if (!record_) create_record(*now);
    // The clock may have been wrong before.
    record_->updated_at = std::min<long long>(record_->updated_at, *now);
    if (record_->next_at > *now + kLongestWait) record_->next_at = *now;

    if (*now >= record_->next_at && platform_.online()) start(*now);
    return std::nullopt;
}

std::optional<Schedule> DatesUpdater::adopt(Schedule schedule, std::time_t now,
                                            const Schedule* current) {
    if (!record_) create_record(now);
    return accept({std::move(schedule), {}, {}}, now, current);
}

void DatesUpdater::create_record(std::time_t now) {
    record_ = {static_cast<long long>(platform_.random() % kDay), now, now, 0};
}

void DatesUpdater::start(std::time_t now) {
    if (!request_.start(*location_)) return;
    // Counts as a failure until it has succeeded. Otherwise a device that crashes during the
    // request would repeat it after every restart.
    ++record_->failures;
    record_->next_at = now + wait_after(record_->failures);
    save_record();
}

std::optional<Schedule> DatesUpdater::accept(DatesRequest::Result result, std::time_t now,
                                             const Schedule* current) {
    const Day today = local_time(now).day;
    key_rejected_ = !result.schedule && result.error == FetchError::kInvalidApiKey;
    // At the turn of the year there may be no new dates yet, which is no failure.
    if (!result.schedule && result.error == FetchError::kNoResult) result.schedule = Schedule{};
    const bool usable = result.schedule && (has_date_from(*result.schedule, today) || !current ||
                                            !has_date_from(*current, today));
    if (!usable) {
        long long wait = 0;
        if (result.wait_s) {
            wait = std::min<long long>(*result.wait_s, kLongestWait);
        } else if (!result.schedule && result.error == FetchError::kRateLimited) {
            wait = kRateLimitWait;
        }
        record_->next_at = std::max<long long>(record_->next_at, now + wait);
        save_record();
        return std::nullopt;
    }

    std::vector<Schedule::Pickup>& pickups = result.schedule->pickups;
    pickups.erase(std::remove_if(pickups.begin(), pickups.end(),
                                 [&](const Schedule::Pickup& pickup) { return pickup.day < today; }),
                  pickups.end());
    pickups.shrink_to_fit();
    // Not a success without this: after a restart the dates would be missing, so try again.
    if (!platform_.save("response", to_binable_response(*result.schedule))) {
        return std::move(result.schedule);
    }

    record_->updated_at = now;
    record_->failures = 0;
    record_->next_at = now - now % kDay + record_->second_of_day;
    if (record_->next_at <= now) record_->next_at += kDay;
    save_record();
    return std::move(result.schedule);
}

std::optional<std::time_t> DatesUpdater::outdated_since(std::optional<std::time_t> now) const {
    if (!record_ || !now || *now - record_->updated_at < kOutdatedAfter) return std::nullopt;
    return record_->updated_at;
}

void DatesUpdater::load_record() {
    std::string text;
    platform_.load("fetch", [&](std::string_view piece) { text += piece; });
    long long values[4];
    const char* next = text.data();
    const char* const end = next + text.size();
    for (long long& value : values) {
        const auto parsed = std::from_chars(next, end, value);
        if (parsed.ec != std::errc()) return;
        next = std::min(parsed.ptr + 1, end);  // after the space
    }
    record_ = {values[0], values[1], values[2], static_cast<int>(values[3])};
}

void DatesUpdater::save_record() {
    platform_.save("fetch", std::to_string(record_->second_of_day) + " " +
                                std::to_string(record_->updated_at) + " " +
                                std::to_string(record_->next_at) + " " +
                                std::to_string(record_->failures));
}

}  // namespace tonnenticker
