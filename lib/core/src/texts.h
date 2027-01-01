#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "schedule.h"

namespace tonnenticker {

enum class Language { kGerman, kEnglish };

// The short name is for places where the full one does not fit. Both may wrap after a hyphen.
struct BinName {
    const char* full;
    const char* brief;
};

// All texts the user can see. The languages are in texts.cpp. The web pages get those named in
// web_setup.cpp and web_settings.cpp.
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
    const char* not_stored;
    const char* wifi_not_stored_hint;
    const char* change_password;
    const char* try_again;
    const char* other_wifi;
    const char* wifi_offline;
    const char* wifi_offline_hint;
    const char* change_wifi;
    // Settings at the display
    const char* factory_reset;
    const char* reset_title;
    const char* reset_hint;
    const char* cancel;
    const char* hold_to_reset;
    const char* let_go_to_reset;
    const char* reset_failed;
    const char* reset_failed_hint;
    // Address
    const char* choose_country;
    const char* search_country;
    const char* no_country;
    const char* choose_time_zone;
    const char* zip;
    const char* zip_invalid;
    const char* searching_place;
    const char* type_yourself;
    const char* choose_place;
    const char* other_place;
    const char* city;
    const char* city_unknown_zip;
    const char* city_lookup_failed;
    const char* city_missing;
    const char* city_too_long;
    const char* street_format;  // postal code and place
    const char* street_missing;
    const char* street_too_long;
    const char* type_for_streets;
    const char* searching_streets;
    const char* no_streets;
    const char* street_lookup_failed;
    const char* choose_street;
    const char* house_number_format;  // street
    const char* house_number_too_long;
    const char* house_number_empty;
    const char* check_address;
    const char* checking_address;
    const char* tap_to_change;
    const char* unknown_address;
    const char* unknown_address_hint;
    const char* no_result;
    const char* no_result_hint;
    const char* save_anyway;
    const char* rate_limited;
    const char* rate_limited_hint;
    const char* rate_limited_format;  // minutes, at least 2
    const char* no_internet;
    const char* no_internet_hint;
    const char* invalid_api_key;
    const char* invalid_api_key_hint;
    const char* provider_failed;
    const char* provider_failed_hint;
    const char* address_not_stored_hint;
    const char* change_address;
    const char* almost_done;
    const char* waiting_for_time;
    const char* waiting_for_dates;
    // Setup with a phone, at the display and on the web page
    const char* set_up_by_phone;
    const char* scan_with_camera;
    const char* network;
    const char* password;
    const char* web_page;
    const char* hotspot_failed;
    const char* hotspot_failed_hint;
    const char* continue_on_phone;
    const char* continue_on_phone_hint;
    const char* step_wifi;
    const char* step_address;
    const char* show_code;
    const char* continue_here;
    const char* search_again;
    const char* signal;
    const char* open_network;
    const char* show_password;
    const char* back;
    const char* keep_wifi;
    const char* street;
    const char* suggestions;
    const char* contact_note;
    const char* no_contact;
    const char* no_contact_hint;
    const char* invalid_entry;
    const char* finished;
    const char* finished_hint;
    // Settings, at the display and on the web page
    const char* settings;
    const char* in_the_browser;
    const char* or_address;
    const char* pin;
    const char* web_address_title;
    const char* reminder_title;
    const char* reminder_start;
    const char* reminder_end;
    const char* led_brightness;
    const char* display_title;
    const char* auto_brightness;
    const char* brightness;
    const char* rotated;
    const char* night_mode;
    const char* night_hint;
    const char* night_start;
    const char* night_end;
    const char* bins_title;
    const char* bins_hint;
    const char* bin_color;
    const char* more_bins;
    const char* unknown_bins;
    const char* api_key;
    const char* api_key_hint;
    const char* api_key_set;
    const char* api_key_missing;
    const char* api_key_invalid;
    const char* remove;
    const char* save;
    const char* saved;
    const char* nothing_changed;
    const char* settings_not_stored;
    const char* device_busy;
    const char* pin_hint;
    const char* log_in;
    const char* log_out;
    const char* no_pin;
    const char* wrong_pin_format;  // seconds
    const char* pin_exhausted;
    const char* check_outdated;
    const char* no_encryption;
    const char* no_contact_home_hint;
    // Updates, at the display and on the web page
    const char* choose_file;
    const char* version;
    const char* update_title;
    const char* update_hint;
    const char* install;
    const char* installing;
    const char* checking_update;
    const char* keep_plugged_in;
    const char* restarting;
    const char* update_no_firmware;
    const char* update_other_firmware;
    const char* update_too_large;
    const char* update_damaged;
    const char* update_interrupted;
    const char* update_logged_out;
    const char* update_unclear;
    const char* update_trial;
    const char* update_done;
    const char* update_same_version;
    const char* update_returned;

    BinName bins[kWasteTypeCount - 1];  // by WasteType, kUnknown comes with its own name
};

const Texts& texts(Language language);

// "de" or "en", as it is stored and as the web pages name it.
const char* language_code(Language language);
std::optional<Language> parse_language(std::string_view code);

std::string format_day(Day day, const Texts& text);        // "Mi 6. Januar"
std::string format_short_day(Day day, const Texts& text);  // "Mi 6. Jan"

}  // namespace tonnenticker
