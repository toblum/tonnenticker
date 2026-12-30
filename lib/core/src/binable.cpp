#include "binable.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace tonnenticker {

namespace {

constexpr struct {
    const char* key;
    WasteType type;
} kWasteTypes[] = {
    {"residualWaste", WasteType::kResidual},
    {"residualWasteLessFrequent", WasteType::kResidualLessFrequent},
    {"residualWasteContainer", WasteType::kResidualContainer},
    {"residualWasteContainerLessFrequent", WasteType::kResidualContainerLessFrequent},
    {"bio", WasteType::kBio},
    {"paper", WasteType::kPaper},
    {"reusableMaterials", WasteType::kReusable},
    {"glassContainer", WasteType::kGlass},
    {"collectionStation", WasteType::kCollectionStation},
    {"christmasTree", WasteType::kChristmasTree},
    {"toxic", WasteType::kToxic},
    {"diaper", WasteType::kDiaper},
    {"hedgeTreeTrimming", WasteType::kHedgeTrimming},
    {"fleaMarket", WasteType::kFleaMarket},
};

WasteType waste_type(const std::string& key) {
    for (const auto& known : kWasteTypes) {
        if (key == known.key) return known.type;
    }
    return WasteType::kUnknown;
}

}  // namespace

Binable::Binable()
    : json_([this](const JsonReader::Path& path) { on_key(path); },
            [this](const JsonReader::Path& path, const std::string& value) {
                on_string(path, value);
            }) {}

void Binable::read(std::string_view piece) { json_.read(piece); }

std::optional<Schedule> Binable::finish() {
    if (!json_.complete() || !has_collections_ || !valid_) return std::nullopt;
    for (size_t i = 0; i < keys_.size(); ++i) {
        Bin& bin = schedule_.bins[i];
        if (bin.type != WasteType::kUnknown) continue;
        bin.name = keys_[i];
        for (const auto& [key, name] : unknown_names_) {
            if (key == keys_[i] && !name.empty()) bin.name = name;
        }
    }
    return std::move(schedule_);
}

void Binable::on_key(const JsonReader::Path& path) {
    if (path.size() == 1 && path[0] == "collections") has_collections_ = true;
}

void Binable::on_string(const JsonReader::Path& path, const std::string& value) {
    if (path.size() == 2 && path[0] == "typeMap") {
        if (waste_type(path[1]) == WasteType::kUnknown) unknown_names_.emplace_back(path[1], value);
    } else if (path.size() == 4 && path[0] == "collections" && path[2] == "dates") {
        add_date(path[1], value);
    }
}

void Binable::add_date(const std::string& key, const std::string& value) {
    const std::optional<Day> day = parse_day(value);
    const size_t bin = std::find(keys_.begin(), keys_.end(), key) - keys_.begin();
    if (!day || bin > std::numeric_limits<uint8_t>::max()) {
        valid_ = false;
        return;
    }
    if (bin == keys_.size()) {
        keys_.push_back(key);
        schedule_.bins.push_back({waste_type(key), ""});
    }
    schedule_.pickups.push_back({*day, static_cast<uint8_t>(bin)});
}

}  // namespace tonnenticker
