#include "binable.h"

#include <algorithm>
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

// A response beyond this is refused as a whole, so it cannot fill the memory. Fourteen types with
// weekly dates for a year need 10 KB in the short form.
constexpr size_t kLargestStored = 12 * 1024;
constexpr size_t kMostTypes = 40;  // that are unknown, or have dates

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
            },
            [this](const JsonReader::Path& path, JsonReader::Type type) { on_value(path, type); }) {}

HttpRequest Binable::request(const Location& location) const {
    return {"https://binable.app/api/fetch", to_json(location.address),
            location.api_key.empty() ? "" : "ApiKey " + location.api_key};
}

// See https://binable.app/api/docs
FetchError Binable::error(int status) const {
    switch (status) {
        case 400:
            return FetchError::kUnknownAddress;
        case 401:
            return FetchError::kInvalidApiKey;
        case 404:
            return FetchError::kNoResult;
        case 429:
            return FetchError::kRateLimited;
        default:
            return FetchError::kProviderFailed;
    }
}

void Binable::read(std::string_view piece) { json_.read(piece); }

std::optional<Schedule> Binable::finish() {
    if (!json_.complete() || !has_collections_ || dates_missing_ || !valid_) return std::nullopt;
    for (Bin& bin : schedule_.bins) {
        if (bin.type != WasteType::kUnknown) continue;
        bin.name = bin.key;
        for (const auto& [key, name] : unknown_names_) {
            if (key == bin.key && !name.empty()) bin.name = name;
        }
    }
    return std::move(schedule_);
}

void Binable::on_key(const JsonReader::Path& path) {
    if (path.size() == 1 && path[0] == "collections") has_collections_ = true;
}

// A value of another type than expected means that dates are missing.
void Binable::on_value(const JsonReader::Path& path, JsonReader::Type type) {
    using Type = JsonReader::Type;
    Type expected = Type::kObject;
    if (path.size() == 2 && path[0] == "typeMap") {
        expected = Type::kString;
    } else if (path.size() > 2 && path[0] == "collections" && path[2] == "dates") {
        expected = path.size() == 3 ? Type::kArray : Type::kString;
    } else if (path.size() > 2 || (!path.empty() && path[0] != "typeMap" && path[0] != "collections")) {
        return;
    }
    if (type != expected) valid_ = false;
    if (path.empty() || path[0] != "collections") return;
    if (path.size() == 2) {
        if (dates_missing_) valid_ = false;
        dates_missing_ = true;
    } else if (path.size() == 3) {
        dates_missing_ = false;
    }
}

void Binable::on_string(const JsonReader::Path& path, const std::string& value) {
    if (path.size() == 2 && path[0] == "typeMap") {
        if (waste_type(path[1]) != WasteType::kUnknown) return;
        take_space(json_string(path[1]).size() + json_string(value).size() + 2);
        if (unknown_names_.size() == kMostTypes) valid_ = false;
        if (valid_) unknown_names_.emplace_back(path[1], value);
    } else if (path.size() == 4 && path[0] == "collections" && path[2] == "dates") {
        add_date(path[1], value);
    }
}

void Binable::take_space(size_t size) {
    stored_size_ += size;
    if (stored_size_ > kLargestStored) valid_ = false;
}

void Binable::add_date(const std::string& key, const std::string& value) {
    const std::optional<Day> day = parse_day(value);
    std::vector<Bin>& bins = schedule_.bins;
    const size_t bin = std::find_if(bins.begin(), bins.end(),
                                    [&](const Bin& known) { return known.key == key; }) -
                       bins.begin();
    take_space(value.size() + 3);
    if (bin == bins.size()) take_space(json_string(key).size() + 14);  // ,"key":{"dates":[]}
    if (!day || bin == kMostTypes) valid_ = false;
    if (!valid_) return;
    if (bin == bins.size()) bins.push_back({waste_type(key), "", key});
    schedule_.pickups.push_back({*day, static_cast<uint8_t>(bin)});
}

std::string to_binable_response(const Schedule& schedule) {
    std::string names;
    std::string collections;
    for (size_t i = 0; i < schedule.bins.size(); ++i) {
        const Bin& bin = schedule.bins[i];
        std::string dates;
        for (const Schedule::Pickup& pickup : schedule.pickups) {
            if (pickup.bin != i) continue;
            dates += (dates.empty() ? "\"" : ",\"") + format_iso(pickup.day) + "\"";
        }
        if (dates.empty()) continue;
        const std::string key = json_string(bin.key);
        if (bin.type == WasteType::kUnknown && bin.name != bin.key) {
            names += (names.empty() ? "" : ",") + key + ":" + json_string(bin.name);
        }
        collections += (collections.empty() ? "" : ",") + key + ":{\"dates\":[" + dates + "]}";
    }
    return "{\"typeMap\":{" + names + "},\"collections\":{" + collections + "}}";
}

}  // namespace tonnenticker
