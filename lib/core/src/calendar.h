#pragma once

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <string_view>

namespace tonnenticker {

// A calendar day, counted from 1 January 1970. Independent of time zones and clock
// changes, so days can simply be subtracted.
using Day = int32_t;

struct Date {
    int year;
    int month;  // 1 to 12
    int day;
};

Day to_day(const Date& date);
Date to_date(Day day);
int weekday(Day day);  // 0 is Sunday, like tm_wday

struct LocalTime {
    Day day;
    int minute;  // since midnight
};

// In the time zone of the location.
LocalTime local_time(std::time_t utc_time);

// Returns "2027-01-31".
std::string format_iso(Day day);

// Reads "2027-01-31". Returns nothing if that is not an existing day.
std::optional<Day> parse_day(std::string_view text);

}  // namespace tonnenticker
