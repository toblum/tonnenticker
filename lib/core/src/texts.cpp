#include "texts.h"

#include <cstdio>

namespace tonnenticker {

namespace {

constexpr Texts kGerman = {
    /*time_unknown=*/"Uhrzeit noch unbekannt",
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
    /*updated_format=*/"Zuletzt aktualisiert am %s",
    /*put_out_today=*/"Heute rausstellen",
    /*collection_today_format=*/"Abholung heute, %s",
    /*collection_tomorrow_format=*/"Abholung morgen, %s",
    /*mark_as_done=*/"Abholung erledigt",
    /*done=*/"Erledigt",
    /*done_question=*/"Erledigt?",
    /*choose_wifi=*/"WLAN wählen",
    /*scanning=*/"Suche nach WLANs …",
    /*no_networks=*/"Kein WLAN gefunden. Das Gerät braucht ein Netz mit 2,4 GHz.",
    /*other_network=*/"Anderes WLAN eintragen",
    /*enter_ssid=*/"Name des WLANs",
    /*password_format=*/"Passwort für %s",
    /*optional_password_format=*/"Passwort, falls nötig, für %s",
    /*next=*/"Weiter",
    /*connect=*/"Verbinden",
    /*ssid_missing=*/"Bitte den Namen eingeben",
    /*ssid_too_long=*/"Der Name ist zu lang",
    /*password_too_short=*/"Mindestens 8 Zeichen",
    /*password_too_long=*/"Höchstens 63 Zeichen",
    /*connecting=*/"Verbinde",
    /*wrong_password=*/"Falsches Passwort",
    /*wrong_password_hint=*/"Das WLAN hat dieses Passwort vermutlich nicht angenommen.",
    /*wifi_not_found=*/"Nicht erreichbar",
    /*wifi_not_found_hint=*/
    "Ist der Router an und nah genug? Netze mit nur 5 GHz funktionieren nicht.",
    /*wifi_failed=*/"Keine Verbindung",
    /*wifi_failed_hint=*/
    "Das WLAN ist da, lässt das Gerät aber nicht hinein. Oft hilft ein Neustart des Routers.",
    /*wifi_not_stored=*/"Nicht gespeichert",
    /*wifi_not_stored_hint=*/"Das WLAN funktioniert, der Speicher des Geräts aber nicht.",
    /*change_password=*/"Passwort ändern",
    /*try_again=*/"Nochmal",
    /*other_wifi=*/"Anderes WLAN",
    /*wifi_connected=*/"WLAN verbunden",
    /*address_missing=*/"Jetzt fehlt noch die Adresse.",
    /*wifi_offline=*/"WLAN getrennt",
    /*wifi_offline_hint=*/"Das Gerät versucht weiter, sich zu verbinden.",
    /*change_wifi=*/"WLAN ändern",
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
    /*updated_format=*/"Last updated on %s",
    /*put_out_today=*/"Put out today",
    /*collection_today_format=*/"Collection today, %s",
    /*collection_tomorrow_format=*/"Collection tomorrow, %s",
    /*mark_as_done=*/"Mark as done",
    /*done=*/"Done",
    /*done_question=*/"Done?",
    /*choose_wifi=*/"Choose Wi-Fi",
    /*scanning=*/"Looking for networks …",
    /*no_networks=*/"No Wi-Fi found. The device needs a 2.4 GHz network.",
    /*other_network=*/"Enter another network",
    /*enter_ssid=*/"Name of the network",
    /*password_format=*/"Password for %s",
    /*optional_password_format=*/"Password, if needed, for %s",
    /*next=*/"Next",
    /*connect=*/"Connect",
    /*ssid_missing=*/"Please enter the name",
    /*ssid_too_long=*/"The name is too long",
    /*password_too_short=*/"At least 8 characters",
    /*password_too_long=*/"At most 63 characters",
    /*connecting=*/"Connecting",
    /*wrong_password=*/"Wrong password",
    /*wrong_password_hint=*/"The network has probably rejected this password.",
    /*wifi_not_found=*/"Not in reach",
    /*wifi_not_found_hint=*/
    "Is the router on and close enough? Networks with 5 GHz only do not work.",
    /*wifi_failed=*/"No connection",
    /*wifi_failed_hint=*/
    "The network is there but does not let the device in. Restarting the router often helps.",
    /*wifi_not_stored=*/"Not saved",
    /*wifi_not_stored_hint=*/"The Wi-Fi works, but the memory of the device does not.",
    /*change_password=*/"Edit password",
    /*try_again=*/"Try again",
    /*other_wifi=*/"Other network",
    /*wifi_connected=*/"Wi-Fi connected",
    /*address_missing=*/"Now only the address is missing.",
    /*wifi_offline=*/"Wi-Fi disconnected",
    /*wifi_offline_hint=*/"The device keeps trying to connect.",
    /*change_wifi=*/"Change Wi-Fi",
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

std::string format_day(Day day, const Texts& text) {
    const Date date = to_date(day);
    char day_and_month[32];
    std::snprintf(day_and_month, sizeof day_and_month, text.day_format, date.day,
                  text.months[date.month - 1]);
    return std::string(text.short_weekdays[weekday(day)]) + " " + day_and_month;
}

std::string format_short_day(Day day, const Texts& text) {
    const Date date = to_date(day);
    char short_date[48];
    std::snprintf(short_date, sizeof short_date, text.short_date_format,
                  text.short_weekdays[weekday(day)], date.day, text.short_months[date.month - 1]);
    return short_date;
}

}  // namespace tonnenticker
