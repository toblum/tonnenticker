#pragma once

#include <cstdint>
#include <optional>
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

// Reads "2027-01-31". Returns nothing if that is not an existing day.
std::optional<Day> parse_day(std::string_view text);

}  // namespace tonnenticker
