#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "platform.h"

namespace tonnenticker {

struct Address {
    std::string street;
    std::string house_number;
    std::string zip;
    std::string city;
    std::string country;  // ISO 3166-1 alpha-2, for example "DE"
};

// Where the device stands and how it asks for the dates there.
struct Location {
    Address address;
    std::string time_zone;  // as in the environment variable TZ, see kDefaultTimeZone
    std::string api_key;    // optional. Never show or log it.
};

constexpr char kDefaultTimeZone[] = "CET-1CEST,M3.5.0,M10.5.0/3";

// Stored under "address", as JSON together with the time zone, and "api_key". Nothing without an address.
std::optional<Location> load_location(Platform& platform);
// False if the memory fails. The previous location remains then.
bool save_location(Platform& platform, const Location& location);

// {"street":"","houseNumber":"","zip":"","city":"","country":""}
std::string to_json(const Address& address);

// "Am Markt 21, 28195 Bremen"
std::string one_line(const Address& address);

// With quotation marks.
std::string json_string(std::string_view text);

}  // namespace tonnenticker
