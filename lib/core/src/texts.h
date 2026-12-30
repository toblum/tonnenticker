#pragma once

namespace tonnenticker {

enum class Language { kGerman, kEnglish };

// All texts the user can see. The languages are in texts.cpp.
struct Texts {
    const char* time_unknown;
    const char* other_language;
    const char* date_format;  // weekday, day, month, year
    const char* weekdays[7];  // starting on Sunday, like tm_wday
    const char* months[12];
};

const Texts& texts(Language language);

}  // namespace tonnenticker
