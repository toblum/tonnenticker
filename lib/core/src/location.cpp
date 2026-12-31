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

constexpr char kTimeZone[] = "timeZone";

}  // namespace

std::optional<Location> load_location(Platform& platform) {
    Location location;
    JsonReader json([](const JsonReader::Path&) {},
                    [&](const JsonReader::Path& path, const std::string& value) {
                        if (path.size() != 1) return;
                        if (path[0] == kTimeZone) location.time_zone = value;
                        for (const auto& field : kFields) {
                            if (path[0] == field.key) location.address.*field.value = value;
                        }
                    });
    platform.load("address", [&](std::string_view piece) { json.read(piece); });
    if (!json.complete()) return std::nullopt;
    if (location.time_zone.empty()) location.time_zone = kDefaultTimeZone;
    platform.load("api_key", [&](std::string_view piece) { location.api_key += piece; });
    return location;
}

bool save_location(Platform& platform, const Location& location) {
    const std::optional<Location> before = load_location(platform);
    if (!platform.save("api_key", location.api_key)) return false;
    // In one piece, so that a power cut cannot leave an address with the time zone of another.
    std::string json = to_json(location.address);
    json.pop_back();
    json += "," + json_string(kTimeZone) + ":" + json_string(location.time_zone) + "}";
    if (platform.save("address", json)) return true;
    platform.save("api_key", before ? before->api_key : "");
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
