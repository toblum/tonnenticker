#pragma once

#include <initializer_list>
#include <string>
#include <vector>

#include "texts.h"

namespace tonnenticker {

struct TimeZone {
    const char* cities;  // tell the zones of a country apart, the same in every language
    const char* rule;    // as in Location::time_zone
};

struct Country {
    const char* code;  // ISO 3166-1 alpha-2
    const char* german;
    const char* english;
    // How to write a postal code: # stands for a digit. Null if there are letters in it.
    const char* zip_format;
    std::initializer_list<TimeZone> time_zones;  // at least one

    const char* name(Language language) const {
        return language == Language::kEnglish ? english : german;
    }
};

// All countries binable covers. The likely ones come first, the others by name.
std::vector<const Country*> list_countries(Language language);
constexpr size_t kLikelyCountries = 4;

const Country* find_country(const std::string& code);  // null if not covered

constexpr size_t kLongestZip = 10;  // for binable

// In the usual spelling of the country, whatever the user put between the digits. Text that
// cannot be a postal code there comes back empty.
std::string format_zip(const Country& country, const std::string& text);

// Digits to type, 0 if the postal code has letters.
int zip_digits(const Country& country);

}  // namespace tonnenticker
