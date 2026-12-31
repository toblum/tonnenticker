#include "calendar.h"

#include <cstdio>

namespace tonnenticker {

// Both conversions count in years from March to February, so the leap day comes last.
// See https://howardhinnant.github.io/date_algorithms.html. Valid from the year 0.

Day to_day(const Date& date) {
    const int year = date.month <= 2 ? date.year - 1 : date.year;
    const int era = year / 400;
    const int year_of_era = year - era * 400;
    const int month = (date.month + 9) % 12;  // March is 0
    const int day_of_year = (153 * month + 2) / 5 + date.day - 1;
    const int day_of_era =
        year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + day_of_era - 719468;
}

Date to_date(Day day) {
    const int days = day + 719468;
    const int era = days / 146097;
    const int day_of_era = days - era * 146097;
    const int year_of_era =
        (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    const int day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    const int month = (5 * day_of_year + 2) / 153;  // March is 0
    Date date{};
    date.day = day_of_year - (153 * month + 2) / 5 + 1;
    date.month = month < 10 ? month + 3 : month - 9;
    date.year = year_of_era + era * 400 + (date.month <= 2 ? 1 : 0);
    return date;
}

int weekday(Day day) { return (day + 4) % 7; }

LocalTime local_time(std::time_t utc_time) {
    std::tm local{};
    localtime_r(&utc_time, &local);
    return {to_day({local.tm_year + 1900, local.tm_mon + 1, local.tm_mday}),
            local.tm_hour * 60 + local.tm_min};
}

std::string format_iso(Day day) {
    const Date date = to_date(day);
    char text[40];
    std::snprintf(text, sizeof text, "%04d-%02d-%02d", date.year, date.month, date.day);
    return text;
}

std::optional<Day> parse_day(std::string_view text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return std::nullopt;
    const auto number = [&](size_t start, size_t length) {
        int value = 0;
        for (const char c : text.substr(start, length)) {
            if (c < '0' || c > '9') return -1;
            value = value * 10 + (c - '0');
        }
        return value;
    };
    const Date date{number(0, 4), number(5, 2), number(8, 2)};
    if (date.year < 1970 || date.month < 1 || date.month > 12 || date.day < 1) return std::nullopt;
    const Day day = to_day(date);
    if (to_date(day).day != date.day) return std::nullopt;  // 30 February
    return day;
}

}  // namespace tonnenticker
