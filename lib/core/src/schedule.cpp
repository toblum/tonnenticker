#include "schedule.h"

#include <algorithm>
#include <optional>
#include <tuple>

namespace tonnenticker {

namespace {

std::vector<Bin> bins_on(const Schedule& schedule, Day day) {
    std::vector<Bin> bins;
    for (const Schedule::Pickup& pickup : schedule.pickups) {
        if (pickup.day == day) bins.push_back(schedule.bins[pickup.bin]);
    }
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

std::vector<Collection> upcoming(const Schedule& schedule, Day first_day, size_t count) {
    std::vector<Collection> collections;
    while (collections.size() < count) {
        std::optional<Day> next;
        for (const Schedule::Pickup& pickup : schedule.pickups) {
            if (pickup.day >= first_day && (!next || pickup.day < *next)) next = pickup.day;
        }
        if (!next) break;
        collections.push_back({*next, bins_on(schedule, *next)});
        first_day = *next + 1;
    }
    return collections;
}

}  // namespace tonnenticker
