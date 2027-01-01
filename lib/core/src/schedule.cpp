#include "schedule.h"

#include <algorithm>
#include <optional>
#include <tuple>

namespace tonnenticker {

namespace {

bool is_hidden(const Bin& bin, uint32_t hidden_types) {
    return hidden_types >> static_cast<int>(bin.type) & 1;
}

std::vector<Bin> bins_on(const Schedule& schedule, Day day, uint32_t hidden_types) {
    // A response may repeat a date very often: collect each bin once before copying names.
    std::vector<uint8_t> used;
    for (const Schedule::Pickup& pickup : schedule.pickups) {
        if (pickup.day != day || is_hidden(schedule.bins[pickup.bin], hidden_types)) continue;
        if (std::find(used.begin(), used.end(), pickup.bin) == used.end()) used.push_back(pickup.bin);
    }
    std::vector<Bin> bins;
    bins.reserve(used.size());
    for (const uint8_t bin : used) bins.push_back(schedule.bins[bin]);
    std::sort(bins.begin(), bins.end(), [](const Bin& a, const Bin& b) {
        return std::tie(a.type, a.name) < std::tie(b.type, b.name);
    });
    const auto same = [](const Bin& a, const Bin& b) {
        return a.type == b.type && a.name == b.name;
    };
    bins.erase(std::unique(bins.begin(), bins.end(), same), bins.end());
    return bins;
}

}  // namespace

std::vector<Collection> upcoming(const Schedule& schedule, Day first_day, size_t count,
                                 uint32_t hidden_types) {
    std::vector<Collection> collections;
    while (collections.size() < count) {
        std::optional<Day> next;
        for (const Schedule::Pickup& pickup : schedule.pickups) {
            if (pickup.day < first_day || (next && pickup.day >= *next)) continue;
            if (!is_hidden(schedule.bins[pickup.bin], hidden_types)) next = pickup.day;
        }
        if (!next) break;
        collections.push_back({*next, bins_on(schedule, *next, hidden_types)});
        first_day = *next + 1;
    }
    return collections;
}

}  // namespace tonnenticker
