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
    // Setup
    const char* choose_wifi;
    const char* scanning;
    const char* no_networks;
    const char* other_network;
    const char* enter_ssid;
    const char* password_format;           // network
    const char* optional_password_format;  // network
    const char* next;
    const char* connect;
    const char* ssid_missing;
    const char* ssid_too_long;
    const char* password_too_short;
    const char* password_too_long;
    const char* connecting;
    const char* wrong_password;
    const char* wrong_password_hint;
    const char* wifi_not_found;
    const char* wifi_not_found_hint;
    const char* wifi_failed;
    const char* wifi_failed_hint;
    const char* wifi_not_stored;
    const char* wifi_not_stored_hint;
    const char* change_password;
    const char* try_again;
    const char* other_wifi;
    const char* wifi_connected;
    const char* address_missing;
    const char* wifi_offline;
    const char* wifi_offline_hint;
    const char* change_wifi;

    BinName bins[kWasteTypeCount - 1];  // by WasteType, kUnknown comes with its own name
};

const Texts& texts(Language language);

std::string format_day(Day day, const Texts& text);        // "Mi 6. Januar"
std::string format_short_day(Day day, const Texts& text);  // "Mi 6. Jan"

}  // namespace tonnenticker
