#include "dates_request.h"

#include <charconv>
#include <string>
#include <string_view>

#include "calendar.h"

namespace tonnenticker {

namespace {

// Tells a number of seconds from a point in time.
constexpr int64_t kFirstTimestamp = 1000000000;

// Reads digits at the start. Nothing if there are none or too many.
std::optional<int64_t> number_at_start(std::string_view text) {
    int64_t number = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), number);
    if (parsed.ec != std::errc() || number < 0) return std::nullopt;
    return number;
}

// Reads "Mon, 04 Jan 2027 16:00:00 GMT". All parts have a fixed place.
std::optional<int64_t> parse_http_date(std::string_view text) {
    constexpr std::string_view kMonths = "JanFebMarAprMayJunJulAugSepOctNovDec";
    if (text.size() != 29) return std::nullopt;
    const size_t month = kMonths.find(text.substr(8, 3));
    int64_t parts[5];  // day, year, hour, minute, second
    constexpr size_t kPlaces[5][2] = {{5, 2}, {12, 4}, {17, 2}, {20, 2}, {23, 2}};
    for (size_t i = 0; i < 5; ++i) {
        const auto part = number_at_start(text.substr(kPlaces[i][0], kPlaces[i][1]));
        if (!part || month == std::string_view::npos) return std::nullopt;
        parts[i] = *part;
    }
    const Day day = to_day({static_cast<int>(parts[1]), static_cast<int>(month / 3) + 1,
                            static_cast<int>(parts[0])});
    return int64_t{day} * 86400 + parts[2] * 3600 + parts[3] * 60 + parts[4];
}

std::optional<uint32_t> seconds_to_wait(const HttpResult& result,
                                        std::optional<std::time_t> now) {
    const std::string& text =
        result.retry_after.empty() ? result.x_ratelimit_reset : result.retry_after;
    int64_t value = number_at_start(text).value_or(parse_http_date(text).value_or(0));
    if (value >= kFirstTimestamp) value = now ? value - *now : 0;
    if (value <= 0 || value > UINT32_MAX) return std::nullopt;
    return static_cast<uint32_t>(value);
}

}  // namespace

bool DatesRequest::start(const Location& location) {
    if (running()) return false;
    provider_.emplace();
    if (call_.start(provider_->request(location),
                    [this](std::string_view piece) { provider_->read(piece); })) {
        return true;
    }
    provider_.reset();
    return false;
}

std::optional<DatesRequest::Result> DatesRequest::poll() {
    if (!running()) return std::nullopt;
    const std::optional<HttpResult> http = call_.poll();
    if (!http) return std::nullopt;

    Result result{};
    if (http->status == 200) {
        result.schedule = provider_->finish();
        result.error = FetchError::kProviderFailed;
        if (result.schedule && result.schedule->pickups.empty()) {
            result.schedule.reset();
            result.error = FetchError::kNoResult;
        }
    } else {
        result.error = http->status == 0 ? FetchError::kOffline : provider_->error(http->status);
        // Every response of binable tells when its limit is over, so look only at errors that
        // are about waiting.
        if (http->status == 429 || http->status == 503) {
            result.wait_s = seconds_to_wait(*http, platform_.utc_time());
        }
    }
    provider_.reset();
    return result;
}

}  // namespace tonnenticker
