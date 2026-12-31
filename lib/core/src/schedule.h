#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "calendar.h"

namespace tonnenticker {

// In the order in which the bins of a collection are shown. The numbers are stored, see settings.h and
// agenda.h, so they must stay the same once there has been a release.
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
    uint32_t color = 0;    // 0xRRGGBB, from the settings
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

// The next collections from `first_day` on, including that day, at most `count`. Leaves out the
// types whose bit is set in `hidden_types`, and collections in which nothing else is left.
std::vector<Collection> upcoming(const Schedule& schedule, Day first_day, size_t count,
                                 uint32_t hidden_types = 0);

}  // namespace tonnenticker
