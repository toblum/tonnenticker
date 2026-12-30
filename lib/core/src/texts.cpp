#include "texts.h"

namespace tonnenticker {

namespace {

constexpr Texts kGerman = {
    /*time_unknown=*/"Uhrzeit noch unbekannt",
    /*other_language=*/"English",
    /*date_format=*/"%s, %d. %s %d",
    /*weekdays=*/
    {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"},
    /*months=*/
    {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober",
     "November", "Dezember"},
};

constexpr Texts kEnglish = {
    /*time_unknown=*/"Time not known yet",
    /*other_language=*/"Deutsch",
    /*date_format=*/"%s, %d %s %d",
    /*weekdays=*/
    {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
    /*months=*/
    {"January", "February", "March", "April", "May", "June", "July", "August", "September",
     "October", "November", "December"},
};

}  // namespace

const Texts& texts(Language language) {
    return language == Language::kEnglish ? kEnglish : kGerman;
}

}  // namespace tonnenticker
