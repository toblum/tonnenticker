#include "location.h"

#include <cstdio>

#include "json_reader.h"

namespace tonnenticker {

namespace {

constexpr struct {
    const char* key;
    std::string Address::*value;
} kFields[] = {
    {"street", &Address::street}, {"houseNumber", &Address::house_number},
    {"zip", &Address::zip},       {"city", &Address::city},
    {"country", &Address::country},
};

std::string load_text(Platform& platform, const char* key) {
    std::string text;
    platform.load(key, [&](std::string_view piece) { text += piece; });
    return text;
}

}  // namespace

std::optional<Location> load_location(Platform& platform) {
    Location location;
    JsonReader json([](const JsonReader::Path&) {},
                    [&](const JsonReader::Path& path, const std::string& value) {
                        for (const auto& field : kFields) {
                            if (path.size() == 1 && path[0] == field.key) {
                                location.address.*field.value = value;
                            }
                        }
                    });
    platform.load("address", [&](std::string_view piece) { json.read(piece); });
    if (!json.complete()) return std::nullopt;
    location.time_zone = load_text(platform, "time_zone");
    if (location.time_zone.empty()) location.time_zone = kDefaultTimeZone;
    location.api_key = load_text(platform, "api_key");
    return location;
}

bool save_location(Platform& platform, const Location& location) {
    const std::string time_zone = load_text(platform, "time_zone");
    const std::string api_key = load_text(platform, "api_key");
    // The address comes last, only with it the location is valid.
    if (platform.save("time_zone", location.time_zone) &&
        platform.save("api_key", location.api_key) &&
        platform.save("address", to_json(location.address))) {
        return true;
    }
    platform.save("time_zone", time_zone);
    platform.save("api_key", api_key);
    return false;
}

std::string to_json(const Address& address) {
    std::string json;
    for (const auto& field : kFields) {
        json += json.empty() ? "{" : ",";
        json += json_string(field.key) + ":" + json_string(address.*field.value);
    }
    return json + "}";
}

std::string one_line(const Address& address) {
    return address.street + (address.house_number.empty() ? "" : " ") + address.house_number + ", " +
           address.zip + " " + address.city;
}

std::string json_string(std::string_view text) {
    std::string json = "\"";
    for (const char c : text) {
        if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[7];
            std::snprintf(escaped, sizeof escaped, "\\u%04x", static_cast<unsigned>(c));
            json += escaped;
            continue;
        }
        if (c == '"' || c == '\\') json += '\\';
        json += c;
    }
    return json + "\"";
}

}  // namespace tonnenticker
