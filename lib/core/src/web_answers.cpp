#include "web_answers.h"

#include <algorithm>
#include <vector>

#include "countries.h"
#include "json_reader.h"
#include "search_text.h"
#include "setup_info.h"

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

}  // namespace

JsonObject& JsonObject::add(const char* name, const std::string& json) {
    text_ += text_.empty() ? "{" : ",";
    text_ += json_string(name) + ":" + json;
    return *this;
}

JsonObject& JsonObject::add_text(const char* name, std::string_view text) {
    return add(name, json_string(text));
}

std::optional<WebEntries> WebEntries::read(const std::string& text) {
    WebEntries entries;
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

std::string WebEntries::operator[](const char* name) const {
    const auto found = values.find(name);
    return found == values.end() ? "" : found->second;
}

bool comes_from_own_page(const WebRequest& request, const std::string& host) {
    if (request.host != host) return false;
    if (request.method == "GET") return true;
    // Browsers name the page behind each POST. A foreign one could also send JSON only after asking
    // for permission, which it never gets.
    // The same goes for the type of a file.
    return request.method == "POST" && request.origin == "http://" + host &&
           (request.file_size || request.content_type.compare(0, 16, "application/json") == 0);
}

WebResponse web_page(std::string_view packed) { return {200, kPageHeaders, "", packed}; }

WebResponse json(std::string body) { return {200, kJsonHeaders, std::move(body)}; }

std::string web_failure(const Explanation& explanation, bool can_save_anyway) {
    return JsonObject()
        .add_text("title", explanation.title)
        .add_text("hint", explanation.hint)
        .add("save_anyway", can_save_anyway)
        .finish();
}

std::string web_failure(const Setup::AddressFailure& failure, const Texts& text) {
    return web_failure(describe(failure, text), failure.error == FetchError::kNoResult);
}

WebResponse WebAddress::get(const std::string& target) const {
    if (target == "/places") return json(places());
    if (target == "/streets") return json(streets());
    if (target == "/countries") return json(countries());
    return {404};
}

WebResponse WebAddress::look_up(const std::string& target, const WebEntries& entries, bool possible) {
    const std::string country = entries["country"];
    const std::string zip = entries["zip"];
    const InputProblem problem = setup_.check_zip(country, zip);
    if (problem != InputProblem::kNone) {
        return json(JsonObject().add_text("problem", describe(problem, text())).finish());
    }
    if (!possible || !StreetLookup::covers(country)) {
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
}

std::string WebAddress::check(const WebEntries& entries) {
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

std::string WebAddress::entries(const Location& location) const {
    const Address& address = location.address;
    std::string zone;
    if (const Country* country = find_country(address.country)) {
        for (const TimeZone& other : country->time_zones) {
            if (location.time_zone == other.rule) zone = other.cities;
        }
    }
    return JsonObject()
        .add_text("country", address.country)
        .add_text("zone", zone)
        .add_text("zip", address.zip)
        .add_text("city", address.city)
        .add_text("street", address.street)
        .add_text("house_number", address.house_number)
        .finish();
}

std::string WebAddress::countries() const {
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

std::string WebAddress::places() const {
    const StreetLookup& found = setup_.street_lookup();
    return lookup(found.places_query(), found.places_state(), found.places(), kMostPlaces);
}

std::string WebAddress::streets() const {
    const StreetLookup& found = setup_.street_lookup();
    return lookup(found.streets_query(), found.streets_state(), found.streets(), kMostStreets);
}

}  // namespace tonnenticker
