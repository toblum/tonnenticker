#include "web_settings.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <vector>

#include "search_text.h"
#include "web/pages.h"

namespace tonnenticker {

namespace {

constexpr size_t kShortestKey = 8;
constexpr size_t kLongestKey = 200;
constexpr std::string_view kNames[] = {"color_", "hidden_"};

constexpr WebText kPageTexts[] = {
    {"address_title", &Texts::web_address_title},
    {"api_key", &Texts::api_key},
    {"api_key_hint", &Texts::api_key_hint},
    {"api_key_missing", &Texts::api_key_missing},
    {"api_key_set", &Texts::api_key_set},
    {"auto_brightness", &Texts::auto_brightness},
    {"bin_color", &Texts::bin_color},
    {"bins", &Texts::bins_title},
    {"bins_hint", &Texts::bins_hint},
    {"brightness", &Texts::brightness},
    {"check", &Texts::check_address},
    {"check_outdated", &Texts::check_outdated},
    {"checking", &Texts::checking_address},
    {"checking_update", &Texts::checking_update},
    {"choose_file", &Texts::choose_file},
    {"choose_time_zone", &Texts::choose_time_zone},
    {"city", &Texts::city},
    {"country", &Texts::search_country},
    {"display", &Texts::display_title},
    {"house_number", &Texts::house_number_empty},
    {"install", &Texts::install},
    {"installing", &Texts::installing},
    {"invalid_api_key", &Texts::invalid_api_key},
    {"invalid_api_key_hint", &Texts::invalid_api_key_hint},
    {"invalid_entry", &Texts::invalid_entry},
    {"keep_plugged_in", &Texts::keep_plugged_in},
    {"led_brightness", &Texts::led_brightness},
    {"log_in", &Texts::log_in},
    {"log_out", &Texts::log_out},
    {"more_bins", &Texts::more_bins},
    {"night_end", &Texts::night_end},
    {"night_hint", &Texts::night_hint},
    {"night_mode", &Texts::night_mode},
    {"night_start", &Texts::night_start},
    {"no_contact", &Texts::no_contact},
    {"no_contact_hint", &Texts::no_contact_home_hint},
    {"no_encryption", &Texts::no_encryption},
    {"no_streets", &Texts::no_streets},
    {"not_stored", &Texts::not_stored},
    {"nothing_changed", &Texts::nothing_changed},
    {"pin", &Texts::pin},
    {"pin_hint", &Texts::pin_hint},
    {"reminder", &Texts::reminder_title},
    {"reminder_end", &Texts::reminder_end},
    {"reminder_start", &Texts::reminder_start},
    {"remove", &Texts::remove},
    {"restarting", &Texts::restarting},
    {"rotated", &Texts::rotated},
    {"save", &Texts::save},
    {"save_anyway", &Texts::save_anyway},
    {"saved", &Texts::saved},
    {"searching_streets", &Texts::searching_streets},
    {"settings", &Texts::settings},
    {"street", &Texts::street},
    {"street_lookup_failed", &Texts::street_lookup_failed},
    {"suggestions", &Texts::suggestions},
    {"update_damaged", &Texts::update_damaged},
    {"update_done", &Texts::update_done},
    {"update_same_version", &Texts::update_same_version},
    {"update_hint", &Texts::update_hint},
    {"update_interrupted", &Texts::update_interrupted},
    {"update_no_firmware", &Texts::update_no_firmware},
    {"update_other_firmware", &Texts::update_other_firmware},
    {"update_returned", &Texts::update_returned},
    {"update_title", &Texts::update_title},
    {"update_too_large", &Texts::update_too_large},
    {"update_trial", &Texts::update_trial},
    {"update_unclear", &Texts::update_unclear},
    {"version", &Texts::version},
    {"zip", &Texts::zip},
};

// These wait while the device asks another server. Answers to POST cannot wait, as the change has already
// happened then. They have to be short.
bool is_long(std::string_view target) {
    return target == "/" || target.substr(0, 7) == "/texts/" || target == "/settings" ||
           target == "/countries";
}

// The whole text, or -1
int to_number(std::string_view text, int base = 10) {
    int number = -1;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), number, base);
    return result.ec == std::errc() && result.ptr == text.data() + text.size() ? number : -1;
}

// "15:00" in minutes, or -1
int to_minutes(std::string_view text) {
    if (text.size() != 5 || text[2] != ':') return -1;
    const int hour = to_number(text.substr(0, 2));
    const int minute = to_number(text.substr(3));
    return hour >= 0 && hour < 24 && minute >= 0 && minute < 60 ? hour * 60 + minute : -1;
}

std::string from_minutes(int minutes) {
    char text[12];
    std::snprintf(text, sizeof text, "%02d:%02d", minutes / 60 % 24, minutes % 60);
    return text;
}

// False if there is no such setting or not with this value.
bool set(Settings& settings, std::string_view name, std::string_view value) {
    const auto store = [](int& setting, int number, int most, int least = 0) {
        if (number < least || number > most) return false;
        setting = number;
        return true;
    };
    if (name == "reminder_start") return store(settings.reminder_start, to_minutes(value), 24 * 60);
    if (name == "reminder_end") return store(settings.reminder_end, to_minutes(value), 24 * 60);
    if (name == "led_brightness") return store(settings.led_brightness, to_number(value), 100);
    if (name == "auto_brightness") return store(settings.auto_brightness, to_number(value), 1);
    if (name == "brightness") {
        return store(settings.brightness, to_number(value), 100, kLeastBrightness);
    }
    if (name == "rotated") return store(settings.rotated, to_number(value), 1);
    if (name == "night_mode") return store(settings.night_mode, to_number(value), 1);
    if (name == "night_start") return store(settings.night_start, to_minutes(value), 24 * 60);
    if (name == "night_end") return store(settings.night_end, to_minutes(value), 24 * 60);
    for (const std::string_view start : kNames) {
        if (name.substr(0, start.size()) != start) continue;
        const int type = to_number(name.substr(start.size()));
        if (type < 0 || type >= kWasteTypeCount) return false;
        if (start == "hidden_") {
            if (value != "0" && value != "1") return false;
            settings.hidden_types &= ~(1u << type);
            if (value == "1") settings.hidden_types |= 1u << type;
            return true;
        }
        const int color = value.size() == 7 && value[0] == '#' ? to_number(value.substr(1), 16) : -1;
        if (color < 0) return false;
        settings.bin_colors[type] = color;
        return true;
    }
    return false;
}

}  // namespace

WebSettings::WebSettings(Platform& platform, Setup& setup, WebLogin& login, Settings& settings,
                         FirmwareUpdate& update)
    : platform_(platform), setup_(setup), login_(login), settings_(settings), update_(update),
      address_(setup) {}

WebResponse WebSettings::answer(const WebRequest& request, const Status& status) {
    const std::optional<HomeAddress> home = platform_.home_address();
    if (!home || request.host.empty() ||
        !comes_from_own_page(request, request.host == home->name ? home->name : home->ip)) {
        return {403};
    }
    if (request.method == "GET") {
        if (status.asking && is_long(request.target)) {
            WebResponse response;
            response.later = true;
            return response;
        }
        if (request.target == "/") return web_page({settings_page, settings_page_size});
        if (request.target == "/hello") {
            if (session_.empty()) session_ = random_token(platform_);
            const Firmware firmware = platform_.firmware();
            return json(JsonObject()
                            .add_text("session", session_)
                            .add("updating", update_.active())
                            .add_text("version", firmware.version)
                            .add("trial", firmware.state == Firmware::State::kOnTrial)
                            .add("returned", firmware.state == Firmware::State::kReturned)
                            .finish());
        }
        // The language of the device is a setting, too, so before the login the page has to choose.
        if (request.target == "/texts/de") return web_texts(kPageTexts, texts(Language::kGerman));
        if (request.target == "/texts/en") return web_texts(kPageTexts, texts(Language::kEnglish));
        return login_.allows(request.authorization) ? get(request.target, status) : WebResponse{401};
    }
    if (request.target != "/login" && !login_.allows(request.authorization)) return {401};
    if (request.file_size) return receive_firmware(request, status);
    const std::optional<WebEntries> entries = WebEntries::read(request.body);
    if (!entries) return {400};
    if (request.target == "/login") return log_in(request, *entries);
    if (request.target == "/logout") {
        login_.log_out(request.authorization);
        return json("{}");
    }
    return post(request.target, *entries, status);
}

WebResponse WebSettings::log_in(const WebRequest& request, const WebEntries& entries) {
    // Before the login the device does not give away its language.
    const Texts& text = texts(entries["language"] == "en" ? Language::kEnglish : Language::kGerman);
    if (login_.pin().empty()) {
        return json(JsonObject().add_text("problem", text.no_pin).finish());
    }
    const WebLogin::Result result = login_.log_in(request.peer, entries["pin"]);
    if (!result.token.empty()) return json(JsonObject().add_text("token", result.token).finish());
    if (result.exhausted) {
        return json(JsonObject().add_text("problem", text.pin_exhausted).finish());
    }
    char problem[80];
    std::snprintf(problem, sizeof problem, text.wrong_pin_format, static_cast<int>(result.wait_s));
    return json(JsonObject().add_text("problem", problem).finish());
}

WebResponse WebSettings::get(const std::string& target, const Status& status) {
    if (target == "/settings") return json(settings(status));
    if (target == "/state") return json(state());
    return address_.get(target);
}

// Another page or somebody at the display may be changing the address or the WiFi right now.
bool WebSettings::idle() const {
    return setup_.step() == Setup::Step::kFinished && !setup_.checking() && !setup_.connecting();
}

WebResponse WebSettings::receive_firmware(const WebRequest& request, const Status& status) {
    // The page adds an id: "/update?0123abcd"
    const std::string path = request.target.substr(0, request.target.find('?'));
    if (path != "/update") return {404};
    const std::string id = request.target.substr(std::min(path.size() + 1, request.target.size()));
    if (update_.installed_for(request.authorization, id)) return update_.installed_answer();
    const char* problem = idle() && !status.resetting
                              ? update_.start(*request.file_size, text(), request.authorization, id)
                              : text().device_busy;
    if (problem) return json(JsonObject().add_text("problem", problem).finish());
    WebResponse response;
    response.receiver = &update_;
    return response;
}

WebResponse WebSettings::post(const std::string& target, const WebEntries& entries,
                              const Status& status) {
    if (update_.active()) return json(state(text().device_busy));
    const bool idle = this->idle();
    if (target == "/places" || target == "/streets") return address_.look_up(target, entries, idle);
    if (target == "/settings") {
        const std::string problem = change(entries);
        // Never all settings: that is long, and there may be a request right now, see is_long().
        return json(problem.empty() ? "{}" : JsonObject().add_text("problem", problem).finish());
    }
    const bool address = target == "/address";
    const bool key = target == "/api-key";
    const bool remove_key = target == "/remove-api-key";
    if (!address && !key && !remove_key && target != "/save-anyway") return {404};
    if (!idle) return json(state(text().device_busy));
    if (address) return json(state(address_.check(entries)));
    if (key) return json(state(check_api_key(trim(entries["key"]))));
    if (remove_key) return json(state(setup_.remove_api_key() ? "" : text().settings_not_stored));
    // Meanwhile another page may have checked something else. This one must not believe it was its own.
    const bool saved = entries["attempt"] == std::to_string(setup_.check_attempt()) &&
                       setup_.save_address_anyway();
    return json(state(saved ? "" : text().check_outdated));
}

// Returns the problem if there is one. Then nothing has changed.
std::string WebSettings::change(const WebEntries& entries) {
    // Stored apart from the rest, so it has to come alone: two writes could not be all or nothing.
    if (const std::string language = entries["language"]; !language.empty()) {
        if (entries.values.size() > 1 || (language != "de" && language != "en")) return text().invalid_entry;
        if (!setup_.choose_language(language == "en" ? Language::kEnglish : Language::kGerman)) {
            return text().settings_not_stored;
        }
        changed_ = true;
        return "";
    }
    Settings next = settings_;
    for (const auto& [name, value] : entries.values) {
        if (!set(next, name, value)) return text().invalid_entry;
    }
    if (!save_settings(platform_, next)) return text().settings_not_stored;
    settings_ = next;
    changed_ = true;
    return "";
}

std::string WebSettings::check_api_key(const std::string& key) {
    // It goes into a header, so nothing else may get in with it.
    const bool valid = key.size() >= kShortestKey && key.size() <= kLongestKey &&
                       std::all_of(key.begin(), key.end(), [](char c) { return c > ' ' && c < 0x7F; });
    if (!valid) return text().api_key_invalid;
    setup_.check_api_key(key);
    return "";
}

std::string WebSettings::settings(const Status& status) const {
    const Location location = load_location(platform_).value_or(Location{});
    std::string bins;
    for (int type = 0; type < kWasteTypeCount; ++type) {
        const auto is_type = [&](const Bin& bin) { return static_cast<int>(bin.type) == type; };
        const bool here = status.schedule && std::any_of(status.schedule->bins.begin(),
                                                         status.schedule->bins.end(), is_type);
        const bool unknown = type == static_cast<int>(WasteType::kUnknown);
        char color[12];
        std::snprintf(color, sizeof color, "#%06lx",
                      static_cast<unsigned long>(settings_.bin_colors[type]));
        JsonObject bin;
        bin.add_text("name", unknown ? text().unknown_bins : text().bins[type].full);
        bin.add_text("color", color).add("here", here);
        bin.add("hidden", settings_.hides(static_cast<WasteType>(type)));
        bins += (bins.empty() ? "[" : ",") + bin.finish();
    }
    return JsonObject()
        .add_text("language", setup_.language() == Language::kEnglish ? "en" : "de")
        .add("address", address_.entries(location))
        .add_text("reminder_start", from_minutes(settings_.reminder_start))
        .add_text("reminder_end", from_minutes(settings_.reminder_end))
        .add("led_brightness", std::to_string(settings_.led_brightness))
        .add("auto_brightness", settings_.auto_brightness != 0)
        .add("brightness", std::to_string(settings_.brightness))
        .add("rotated", settings_.rotated != 0)
        .add("night_mode", settings_.night_mode != 0)
        .add_text("night_start", from_minutes(settings_.night_start))
        .add_text("night_end", from_minutes(settings_.night_end))
        .add("bins", bins + "]")
        .add("api_key", !location.api_key.empty())
        .add("api_key_rejected", status.key_rejected)
        .add("update_limit", std::to_string(platform_.firmware_limit()))
        .finish();
}

std::string WebSettings::state(const std::string& problem) const {
    JsonObject json;
    json.add_text("attempt", std::to_string(setup_.check_attempt()));
    json.add_text("saved", std::to_string(setup_.saved_attempt()));
    json.add("checking", setup_.checking());
    if (!problem.empty()) json.add_text("problem", problem);
    if (setup_.address_failure()) {
        json.add("failure", web_failure(*setup_.address_failure(), text()));
    }
    return json.finish();
}

}  // namespace tonnenticker
