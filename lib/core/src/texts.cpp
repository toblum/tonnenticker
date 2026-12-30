#include "texts.h"

namespace tonnenticker {

namespace {

constexpr Texts kGerman = {
    /*time_unknown=*/"Uhrzeit noch unbekannt",
    /*other_language=*/"English",
    /*date_format=*/"%s, %d. %s %d",
    /*day_format=*/"%d. %s",
    /*short_date_format=*/"%s %d. %s",
    /*weekdays=*/
    {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"},
    /*short_weekdays=*/{"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"},
    /*months=*/
    {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober",
     "November", "Dezember"},
    /*short_months=*/
    {"Jan", "Feb", "März", "Apr", "Mai", "Juni", "Juli", "Aug", "Sept", "Okt", "Nov", "Dez"},
    /*today=*/"Heute",
    /*tomorrow=*/"Morgen",
    /*in_days_format=*/"in %d Tagen",
    /*more_format=*/"+%d weitere",
    /*no_dates=*/"Noch keine neuen Termine veröffentlicht",
    /*no_dates_hint=*/"Neue Termine erscheinen hier von selbst.",
    /*no_further_dates=*/"Weitere Termine sind noch nicht veröffentlicht",
    /*bins=*/
    {{"Restmüll", "Restmüll"},
     {"Restmüll (seltener)", "Rest selten"},
     {"Restmüll-Container", "Container"},
     {"Container (seltener)", "Cont. selten"},
     {"Bio", "Bio"},
     {"Papier", "Papier"},
     {"Wertstoff", "Wertstoff"},
     {"Altglas", "Altglas"},
     {"Sammelstelle", "Sammel-stelle"},
     {"Weihnachtsbaum", "Tannenbaum"},
     {"Schadstoffe", "Schadstoffe"},
     {"Windeln", "Windeln"},
     {"Heckenschnitt", "Hecke"},
     {"Trödelmarkt", "Trödelmarkt"}},
};

constexpr Texts kEnglish = {
    /*time_unknown=*/"Time not known yet",
    /*other_language=*/"Deutsch",
    /*date_format=*/"%s, %d %s %d",
    /*day_format=*/"%d %s",
    /*short_date_format=*/"%s %d %s",
    /*weekdays=*/
    {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
    /*short_weekdays=*/{"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
    /*months=*/
    {"January", "February", "March", "April", "May", "June", "July", "August", "September",
     "October", "November", "December"},
    /*short_months=*/
    {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"},
    /*today=*/"Today",
    /*tomorrow=*/"Tomorrow",
    /*in_days_format=*/"in %d days",
    /*more_format=*/"+%d more",
    /*no_dates=*/"No new dates published yet",
    /*no_dates_hint=*/"New dates will appear here by themselves.",
    /*no_further_dates=*/"Further dates are not published yet",
    /*bins=*/
    {{"Residual waste", "Residual"},
     {"Residual waste (less often)", "Rest, rare"},
     {"Residual container", "Container"},
     {"Container (less often)", "Cont., rare"},
     {"Organic waste", "Organic"},
     {"Paper", "Paper"},
     {"Recyclables", "Recyclables"},
     {"Glass", "Glass"},
     {"Collection point", "Coll. point"},
     {"Christmas tree", "Xmas tree"},
     {"Hazardous waste", "Hazardous"},
     {"Nappies", "Nappies"},
     {"Hedge trimmings", "Hedge"},
     {"Flea market", "Flea market"}},
};

}  // namespace

const Texts& texts(Language language) {
    return language == Language::kEnglish ? kEnglish : kGerman;
}

}  // namespace tonnenticker
