#pragma once

#include <string>

#include "schedule.h"

namespace tonnenticker {

enum class Language { kGerman, kEnglish };

// The short name is for places where the full one does not fit. Both may wrap after a hyphen.
struct BinName {
    const char* full;
    const char* brief;
};

// All texts the user can see. The languages are in texts.cpp.
struct Texts {
    const char* time_unknown;
    const char* other_language;
    const char* date_format;        // weekday, day, month, year
    const char* day_format;         // day, month
    const char* short_date_format;  // short weekday, day, short month
    const char* weekdays[7];        // starting on Sunday, like tm_wday
    const char* short_weekdays[7];
    const char* months[12];
    const char* short_months[12];
    const char* today;
    const char* tomorrow;
    const char* in_days_format;  // number of days, at least 2
    const char* more_format;     // number of bins that did not fit
    const char* no_dates;
    const char* no_dates_hint;
    const char* no_further_dates;
    const char* updated_format;  // day and month
    const char* put_out_today;
    const char* collection_today_format;     // day
    const char* collection_tomorrow_format;  // day
    const char* mark_as_done;
    const char* done;
    const char* done_question;
    BinName bins[kWasteTypeCount - 1];  // by WasteType, kUnknown comes with its own name
};

const Texts& texts(Language language);

std::string format_day(Day day, const Texts& text);        // "Mi 6. Januar"
std::string format_short_day(Day day, const Texts& text);  // "Mi 6. Jan"

}  // namespace tonnenticker
