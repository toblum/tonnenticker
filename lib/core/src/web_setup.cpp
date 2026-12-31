#include "web_setup.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "countries.h"
#include "json_reader.h"
#include "location.h"
#include "search_text.h"
#include "setup_info.h"
#include "web/setup_page.h"

namespace tonnenticker {

namespace {

constexpr size_t kMostStreets = 8;
constexpr size_t kMostPlaces = 30;

// The page needs nothing but itself, and no other page may show it in a frame.
constexpr std::string_view kPageHeaders =
    "Content-Type: text/html; charset=utf-8\r\n"
    "Content-Encoding: gzip\r\n"
    "Cache-Control: no-store\r\n"
    "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; "
    "script-src 'unsafe-inline'; connect-src 'self'; base-uri 'none'; form-action 'none'; "
    "frame-ancestors 'none'\r\n"
    "Referrer-Policy: same-origin\r\n"
    "X-Content-Type-Options: nosniff\r\n";
constexpr std::string_view kJsonHeaders =
    "Content-Type: application/json\r\n"
    "Cache-Control: no-store\r\n"
    "X-Content-Type-Options: nosniff\r\n";

// The texts the page asks for by name.
constexpr std::pair<const char*, const char* Texts::*> kPageTexts[] = {
    {"back", &Texts::back},
    {"change_wifi", &Texts::change_wifi},
    {"check_address", &Texts::check_address},
    {"checking_address", &Texts::checking_address},
    {"choose_country", &Texts::choose_country},
    {"choose_time_zone", &Texts::choose_time_zone},
    {"choose_wifi", &Texts::choose_wifi},
    {"city", &Texts::city},
    {"connect", &Texts::connect},
    {"connecting", &Texts::connecting},
    {"contact_note", &Texts::contact_note},
    {"country", &Texts::search_country},
    {"enter_ssid", &Texts::enter_ssid},
    {"finished", &Texts::finished},
    {"finished_hint", &Texts::finished_hint},
    {"house_number", &Texts::house_number_empty},
    {"invalid_entry", &Texts::invalid_entry},
    {"keep_wifi", &Texts::keep_wifi},
    {"no_contact", &Texts::no_contact},
    {"no_contact_hint", &Texts::no_contact_hint},
    {"no_networks", &Texts::no_networks},
    {"no_streets", &Texts::no_streets},
    {"open_network", &Texts::open_network},
    {"other_network", &Texts::other_network},
    {"password", &Texts::password},
    {"save_anyway", &Texts::save_anyway},
    {"scanning", &Texts::scanning},
    {"search_again", &Texts::search_again},
    {"searching_place", &Texts::searching_place},
    {"searching_streets", &Texts::searching_streets},
    {"show_password", &Texts::show_password},
    {"signal", &Texts::signal},
    {"step_address", &Texts::step_address},
    {"step_wifi", &Texts::step_wifi},
    {"street", &Texts::street},
    {"street_lookup_failed", &Texts::street_lookup_failed},
    {"suggestions", &Texts::suggestions},
    {"zip", &Texts::zip},
};

// {"name":value,...}
class JsonObject {
public:
    JsonObject& add(const char* name, const std::string& json) {
        text_ += text_.empty() ? "{" : ",";
        text_ += json_string(name) + ":" + json;
        return *this;
    }
    JsonObject& add(const char* name, bool value) { return add(name, std::string(value ? "true" : "false")); }
    JsonObject& add_text(const char* name, std::string_view text) {
        return add(name, json_string(text));
    }
    std::string finish() const { return text_ + "}"; }

private:
    std::string text_;
};

std::string json_list(const std::vector<std::string>& texts, size_t most) {
    std::string json = "[";
    for (size_t i = 0; i < std::min(texts.size(), most); ++i) {
        json += (i ? "," : "") + json_string(texts[i]);
    }
    return json + "]";
}

std::string lookup(const std::string& query, StreetLookup::State state,
                   const std::vector<std::string>& names, size_t most) {
    return JsonObject()
        .add_text("query", query)
        .add("searching", state == StreetLookup::State::kSearching)
        .add("failed", state == StreetLookup::State::kFailed)
        .add("names", json_list(names, most))
        .finish();
}

// Names of networks can hold any bytes, JSON cannot.
std::string readable(const std::string& ssid) {
    std::string name = ssid;
    if (!is_utf8(name)) {
        std::replace_if(name.begin(), name.end(), [](char c) { return (c & 0x80) != 0; }, '?');
    }
    return name;
}

WebResponse json(std::string body) { return {200, kJsonHeaders, std::move(body)}; }

}  // namespace

struct WebSetup::Entries {
    std::map<std::string, std::string> values;

    // Nothing if the text is no flat JSON object.
    static std::optional<Entries> read(const std::string& text) {
        Entries entries;
        bool flat = !text.empty() && text[0] == '{';
        JsonReader reader(
            [](const JsonReader::Path&) {},
            [&](const JsonReader::Path& path, const std::string& value) {
                if (path.size() == 1) entries.values[path[0]] = value;
            },
            [&](const JsonReader::Path& path, JsonReader::Type type) {
                if (!path.empty() && type != JsonReader::Type::kString) flat = false;
            });
        reader.read(text);
        if (!flat || !reader.complete()) return std::nullopt;
        return entries;
    }

    std::string operator[](const char* name) const {
        const auto found = values.find(name);
        return found == values.end() ? "" : found->second;
    }
};

void WebSetup::start_session() {
    session_.clear();
    for (int i = 0; i < 4; ++i) {
        char part[9];
        std::snprintf(part, sizeof part, "%08lx", static_cast<unsigned long>(platform_.random()));
        session_ += part;
    }
}

WebResponse WebSetup::answer(const WebRequest& request, const std::string& host) {
    if (request.host != host) return {403};
    if (request.method == "GET") return get(request.target);
    // Browsers name the page behind each POST. A foreign one could also send JSON only after asking
    // for permission, which it never gets.
    if (request.method != "POST" || request.origin != "http://" + host ||
        request.content_type.compare(0, 16, "application/json") != 0) {
        return {403};
    }
    const std::optional<Entries> entries = Entries::read(request.body);
    return entries ? post(request.target, *entries) : WebResponse{400};
}

WebResponse WebSetup::get(const std::string& target) {
    if (target == "/") return {200, kPageHeaders, "", {setup_page, setup_page_size}};
    if (target == "/state") return json(state());
    if (target == "/places") return json(places());
    if (target == "/streets") return json(streets());
    if (target == "/countries") return json(countries());
    if (target == "/texts") {
        JsonObject all;
        for (const auto& [name, member] : kPageTexts) all.add_text(name, text().*member);
        return json(all.finish());
    }
    return {404};
}

WebResponse WebSetup::post(const std::string& target, const Entries& entries) {
    // Nothing may interfere with an attempt; the page shows the state from the answer.
    const bool idle = !setup_.connecting() && !setup_.checking();
    const bool wifi = idle && setup_.step() == Setup::Step::kWifi;
    const bool address = idle && setup_.step() == Setup::Step::kAddress;
    if (target == "/language") {
        const std::string language = entries["language"];
        if (language == "de") setup_.choose_language(Language::kGerman);
        if (language == "en") setup_.choose_language(Language::kEnglish);
    } else if (target == "/scan") {
        if (wifi) setup_.scan();
    } else if (target == "/connect") {
        if (wifi) return json(state(connect(entries)));
    } else if (target == "/keep-wifi") {
        if (wifi && !platform_.wifi_ssid().empty()) setup_.go_back();
    } else if (target == "/change-wifi") {
        if (address) setup_.change_wifi();
    } else if (target == "/address") {
        if (address) {
            const std::string problem = check_address(entries);
            return json(state(problem, problem.empty()));
        }
    } else if (target == "/save-anyway") {
        // Meanwhile another phone may have checked another address.
        if (address && entries["attempt"] == std::to_string(setup_.attempt())) {
            setup_.save_address_anyway();
        }
    } else if (target == "/finished") {
        // Only of interest to PhoneSetup
    } else if (target == "/places" || target == "/streets") {
        const std::string country = entries["country"];
        const std::string zip = entries["zip"];
        const InputProblem problem = setup_.check_zip(country, zip);
        if (problem != InputProblem::kNone) {
            return json(JsonObject().add_text("problem", describe(problem, text())).finish());
        }
        if (!address || !StreetLookup::covers(country)) {
            return json(lookup("", StreetLookup::State::kIdle, {}, 0));
        }
        const std::string format = format_zip(*find_country(country), zip);
        if (target == "/places") {
            setup_.street_lookup().find_places(country, format);
            return json(places());
        }
        setup_.street_lookup().find_streets(country, format, trim(entries["city"]),
                                            entries["street"]);
        return json(streets());
    } else {
        return {404};
    }
    return json(state());
}

std::string WebSetup::connect(const Entries& entries) {
    std::string ssid = entries["ssid"];
    for (const WifiNetwork& network : setup_.networks()) {
        if (readable(network.ssid) != ssid) continue;
        ssid = network.ssid;
        break;
    }
    return describe(setup_.connect(ssid, entries["password"]), text());
}

std::string WebSetup::check_address(const Entries& entries) {
    const Address address{entries["street"], entries["house_number"], entries["zip"],
                          entries["city"], entries["country"]};
    const Country* country = find_country(address.country);
    if (!country) return text().choose_country;
    const TimeZone* zone = country->time_zones.size() == 1 ? country->time_zones.begin() : nullptr;
    for (const TimeZone& other : country->time_zones) {
        if (entries["zone"] == other.cities) zone = &other;
    }
    if (!zone) return text().choose_time_zone;
    return describe(setup_.check_address(address, zone->rule), text());
}

// Only what the page needs for the current step.
std::string WebSetup::state(const std::string& problem, bool accepted) const {
    const bool wifi = setup_.step() == Setup::Step::kWifi;
    const bool address = setup_.step() == Setup::Step::kAddress;
    JsonObject json;
    json.add_text("session", session_);
    json.add_text("attempt", std::to_string(setup_.attempt()));
    json.add_text("language", setup_.language() == Language::kEnglish ? "en" : "de");
    json.add_text("step", wifi ? "wifi" : address ? "address" : "finished");
    json.add("connecting", setup_.connecting());
    json.add("checking", setup_.checking());
    if (!problem.empty()) json.add_text("problem", problem);
    if (accepted) json.add("accepted", true);
    if (setup_.failure() || setup_.address_failure()) json.add("failure", failure());
    if (wifi) {
        json.add_text("ssid", readable(setup_.ssid()));
        json.add_text("stored", readable(platform_.wifi_ssid()));
        json.add("scanning", setup_.scanning());
        json.add("networks", networks());
    }
    if (address) {
        const Location& location = setup_.location();
        std::string zone;
        if (const Country* country = find_country(location.address.country)) {
            for (const TimeZone& other : country->time_zones) {
                if (location.time_zone == other.rule) zone = other.cities;
            }
        }
        json.add("address", JsonObject()
                                .add_text("country", location.address.country)
                                .add_text("zone", zone)
                                .add_text("zip", location.address.zip)
                                .add_text("city", location.address.city)
                                .add_text("street", location.address.street)
                                .add_text("house_number", location.address.house_number)
                                .finish());
    }
    return json.finish();
}

std::string WebSetup::networks() const {
    std::string json = "[";
    for (const WifiNetwork& network : setup_.networks()) {
        json += (json.size() > 1 ? "," : "") +
                JsonObject()
                    .add_text("ssid", readable(network.ssid))
                    .add("signal", std::to_string(signal_bars(network.signal)))
                    .add("secured", network.secured)
                    .finish();
    }
    return json + "]";
}

std::string WebSetup::failure() const {
    const Explanation explanation = setup_.failure()
                                        ? describe(*setup_.failure(), text())
                                        : describe(*setup_.address_failure(), text());
    return JsonObject()
        .add_text("title", explanation.title)
        .add_text("hint", explanation.hint)
        .add("save_anyway", setup_.address_failure() &&
                                setup_.address_failure()->error == FetchError::kNoResult)
        .finish();
}

std::string WebSetup::countries() const {
    std::string json = "[";
    for (const Country* country : list_countries(setup_.language())) {
        JsonObject object;
        object.add_text("code", country->code).add_text("name", country->name(setup_.language()));
        if (StreetLookup::covers(country->code)) object.add("lookup", true);
        if (country->time_zones.size() > 1) {
            std::vector<std::string> zones;
            for (const TimeZone& zone : country->time_zones) zones.push_back(zone.cities);
            object.add("zones", json_list(zones, zones.size()));
        }
        json += (json.size() > 1 ? "," : "") + object.finish();
    }
    return json + "]";
}

std::string WebSetup::places() const {
    const StreetLookup& found = setup_.street_lookup();
    return lookup(found.places_query(), found.places_state(), found.places(), kMostPlaces);
}

std::string WebSetup::streets() const {
    const StreetLookup& found = setup_.street_lookup();
    return lookup(found.streets_query(), found.streets_state(), found.streets(), kMostStreets);
}

}  // namespace tonnenticker
