#include "countries.h"

#include <algorithm>
#include <cstring>

#include "location.h"
#include "search_text.h"

namespace tonnenticker {

namespace {

constexpr char kWesternEurope[] = "WET0WEST,M3.5.0/1,M10.5.0";
constexpr char kEasternEurope[] = "EET-2EEST,M3.5.0/3,M10.5.0/4";
constexpr const char* kCentralEurope = kDefaultTimeZone;

constexpr size_t kLongestZip = 10;  // for binable

// Countries: https://binable.app/api/docs, time zones: the last lines of the files in the time
// zone database 2026f. Since 2026 several Canadian provinces no longer change their clocks.
const Country kCountries[] = {
    {"DE", "Deutschland", "Germany", "#####", {{"", kCentralEurope}}},
    {"AT", "Österreich", "Austria", "####", {{"", kCentralEurope}}},
    {"CH", "Schweiz", "Switzerland", "####", {{"", kCentralEurope}}},
    {"LI", "Liechtenstein", "Liechtenstein", "####", {{"", kCentralEurope}}},
    {"NL", "Niederlande", "Netherlands", nullptr, {{"", kCentralEurope}}},
    {"BE", "Belgien", "Belgium", "####", {{"", kCentralEurope}}},
    {"DK", "Dänemark", "Denmark", "####", {{"", kCentralEurope}}},
    {"SE", "Schweden", "Sweden", "### ##", {{"", kCentralEurope}}},
    {"NO", "Norwegen", "Norway", "####", {{"", kCentralEurope}}},
    {"FR", "Frankreich", "France", "#####", {{"", kCentralEurope}}},
    {"ES", "Spanien", "Spain", "#####",
     {{"Madrid, Barcelona, Palma", kCentralEurope}, {"Las Palmas, Santa Cruz", kWesternEurope}}},
    {"IT", "Italien", "Italy", "#####", {{"", kCentralEurope}}},
    {"PL", "Polen", "Poland", "##-###", {{"", kCentralEurope}}},
    {"GB", "Vereinigtes Königreich", "United Kingdom", nullptr, {{"", "GMT0BST,M3.5.0/1,M10.5.0"}}},
    {"IE", "Irland", "Ireland", nullptr, {{"", "GMT0IST,M3.5.0/1,M10.5.0"}}},
    {"CA", "Kanada", "Canada", nullptr,
     {{"Toronto, Ottawa, Montréal", "EST5EDT,M3.2.0,M11.1.0"},
      {"Vancouver, Victoria, Whitehorse", "MST7"},
      {"Calgary, Edmonton, Regina", "CST6"},
      {"Winnipeg", "EST5"},
      {"Halifax, Moncton", "AST4ADT,M3.2.0,M11.1.0"},
      {"Blanc-Sablon", "AST4"},
      {"Rankin Inlet, Resolute", "CST6CDT,M3.2.0,M11.1.0"},
      {"Cambridge Bay", "MST7MDT,M3.2.0,M11.1.0"},
      {"St. John’s", "NST3:30NDT,M3.2.0,M11.1.0"}}},
    {"US", "USA", "United States", "#####",
     {{"New York, Atlanta, Miami", "EST5EDT,M3.2.0,M11.1.0"},
      {"Chicago, Dallas, Houston", "CST6CDT,M3.2.0,M11.1.0"},
      {"Denver, Salt Lake City", "MST7MDT,M3.2.0,M11.1.0"},
      {"Phoenix, Tucson", "MST7"},
      {"Los Angeles, Seattle", "PST8PDT,M3.2.0,M11.1.0"},
      {"Anchorage, Juneau", "AKST9AKDT,M3.2.0,M11.1.0"},
      {"Honolulu", "HST10"},
      {"Adak", "HST10HDT,M3.2.0,M11.1.0"}}},
    {"BG", "Bulgarien", "Bulgaria", "####", {{"", kEasternEurope}}},
    {"HR", "Kroatien", "Croatia", "#####", {{"", kCentralEurope}}},
    {"CY", "Zypern", "Cyprus", "####", {{"", kEasternEurope}}},
    {"CZ", "Tschechien", "Czechia", "### ##", {{"", kCentralEurope}}},
    {"EE", "Estland", "Estonia", "#####", {{"", kEasternEurope}}},
    {"FI", "Finnland", "Finland", "#####", {{"", kEasternEurope}}},
    {"GR", "Griechenland", "Greece", "### ##", {{"", kEasternEurope}}},
    {"HU", "Ungarn", "Hungary", "####", {{"", kCentralEurope}}},
    {"LV", "Lettland", "Latvia", "LV-####", {{"", kEasternEurope}}},
    {"LT", "Litauen", "Lithuania", "LT-#####", {{"", kEasternEurope}}},
    {"LU", "Luxemburg", "Luxembourg", "####", {{"", kCentralEurope}}},
    {"MT", "Malta", "Malta", nullptr, {{"", kCentralEurope}}},
    {"PT", "Portugal", "Portugal", "####-###",
     {{"Lisboa, Porto, Funchal", kWesternEurope},
      {"Ponta Delgada, Horta", "<-01>1<+00>,M3.5.0/0,M10.5.0/1"}}},
    {"RO", "Rumänien", "Romania", "######", {{"", kEasternEurope}}},
    {"SK", "Slowakei", "Slovakia", "### ##", {{"", kCentralEurope}}},
    {"SI", "Slowenien", "Slovenia", "####", {{"", kCentralEurope}}},
    {"AD", "Andorra", "Andorra", "AD###", {{"", kCentralEurope}}},
    {"MC", "Monaco", "Monaco", "#####", {{"", kCentralEurope}}},
    {"SM", "San Marino", "San Marino", "#####", {{"", kCentralEurope}}},
    {"NZ", "Neuseeland", "New Zealand", "####",
     {{"Auckland, Wellington", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
      {"Chatham Islands", "<+1245>-12:45<+1345>,M9.5.0/2:45,M4.1.0/3:45"}}},
    {"AU", "Australien", "Australia", "####",
     {{"Sydney, Melbourne, Hobart", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
      {"Brisbane", "AEST-10"},
      {"Adelaide, Broken Hill", "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
      {"Darwin", "ACST-9:30"},
      {"Perth", "AWST-8"},
      {"Eucla", "<+0845>-8:45"},
      {"Lord Howe Island", "<+1030>-10:30<+11>-11,M10.1.0,M4.1.0"}}},
    {"IS", "Island", "Iceland", "###", {{"", "GMT0"}}},
    {"ZA", "Südafrika", "South Africa", "####", {{"", "SAST-2"}}},
    {"JP", "Japan", "Japan", "###-####", {{"", "JST-9"}}},
    {"TR", "Türkei", "Turkey", "#####", {{"", "<+03>-3"}}},
};

constexpr const char* kLikelyInGerman[kLikelyCountries] = {"DE", "AT", "CH", "LI"};
constexpr const char* kLikelyInEnglish[kLikelyCountries] = {"DE", "GB", "IE", "US"};

bool is_digit(char c) { return c >= '0' && c <= '9'; }

}  // namespace

std::vector<const Country*> list_countries(Language language) {
    std::vector<const Country*> countries;
    for (const Country& country : kCountries) countries.push_back(&country);
    const auto& likely = language == Language::kEnglish ? kLikelyInEnglish : kLikelyInGerman;
    const auto rank = [&](const Country* country) {
        return std::find_if(std::begin(likely), std::end(likely),
                            [&](const char* code) { return !std::strcmp(code, country->code); }) -
               std::begin(likely);
    };
    std::sort(countries.begin(), countries.end(), [&](const Country* a, const Country* b) {
        if (rank(a) != rank(b)) return rank(a) < rank(b);
        return fold(a->name(language)) < fold(b->name(language));
    });
    return countries;
}

const Country* find_country(const std::string& code) {
    for (const Country& country : kCountries) {
        if (code == country.code) return &country;
    }
    return nullptr;
}

std::string format_zip(const Country& country, const std::string& text) {
    std::string result;
    if (!country.zip_format) {
        for (const char c : trim(text)) {
            result += c >= 'a' && c <= 'z' ? static_cast<char>(c + 'A' - 'a') : c;
        }
        return result.size() > kLongestZip ? "" : result;
    }
    std::string digits;
    std::copy_if(text.begin(), text.end(), std::back_inserter(digits), is_digit);
    if (static_cast<int>(digits.size()) != zip_digits(country)) return "";
    size_t next = 0;
    for (const char* c = country.zip_format; *c; ++c) result += *c == '#' ? digits[next++] : *c;
    return result;
}

int zip_digits(const Country& country) {
    if (!country.zip_format) return 0;
    const std::string format = country.zip_format;
    return static_cast<int>(std::count(format.begin(), format.end(), '#'));
}

}  // namespace tonnenticker
