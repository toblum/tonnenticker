#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "calendar.h"

namespace tonnenticker {

// In the order in which the bins of a collection are shown.
enum class WasteType : uint8_t {
    kResidual,
    kResidualLessFrequent,
    kResidualContainer,
    kResidualContainerLessFrequent,
    kBio,
    kPaper,
    kReusable,
    kGlass,
    kCollectionStation,
    kChristmasTree,
    kToxic,
    kDiaper,
    kHedgeTrimming,
    kFleaMarket,
    kUnknown,
};
constexpr int kWasteTypeCount = static_cast<int>(WasteType::kUnknown) + 1;

struct Bin {
    WasteType type;
    std::string name;      // as delivered by the provider, only for kUnknown
    std::string key = {};  // what the provider calls the type
};

// Everything known about an address. A year has over 100 dates, so they are kept small.
struct Schedule {
    struct Pickup {
        Day day;
        uint8_t bin;  // index into bins
    };
    std::vector<Bin> bins;
    std::vector<Pickup> pickups;  // in any order
};

// All bins of one day.
struct Collection {
    Day day;
    std::vector<Bin> bins;
};

// The next collections from `first_day` on, including that day, at most `count`.
std::vector<Collection> upcoming(const Schedule& schedule, Day first_day, size_t count);

}  // namespace tonnenticker
