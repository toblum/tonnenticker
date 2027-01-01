#include "agenda.h"

#include <algorithm>
#include <charconv>
#include <optional>

#include "location.h"

namespace tonnenticker {

namespace {

// Takes a number and the space after it off the front.
std::optional<int> take_number(std::string_view& line) {
    int number = 0;
    const char* end = line.data() + line.size();
    const auto result = std::from_chars(line.data(), end, number);
    if (result.ec != std::errc() || result.ptr == end || *result.ptr != ' ') return std::nullopt;
    line.remove_prefix(result.ptr + 1 - line.data());
    return number;
}

}  // namespace

// One line per bin: day, waste type and the name in JSON, which may contain a line break itself.
DoneCollections::DoneCollections(std::string_view text) {
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        const std::optional<int> day = take_number(line);
        if (!day) continue;
        const std::optional<int> type = take_number(line);
        if (!type || *type < 0 || *type >= kWasteTypeCount) continue;
        bins_.push_back({*day, static_cast<WasteType>(*type), std::string(line)});
    }
}

std::string DoneCollections::text() const {
    std::string text;
    for (const DoneBin& done : bins_) {
        text += std::to_string(done.day) + " " + std::to_string(static_cast<int>(done.type)) +
                " " + done.name + "\n";
    }
    return text;
}

bool DoneCollections::contains(const Collection& collection) const {
    return std::all_of(collection.bins.begin(), collection.bins.end(), [&](const Bin& bin) {
        const std::string name = json_string(bin.name);
        return std::any_of(bins_.begin(), bins_.end(), [&](const DoneBin& done) {
            return done.day == collection.day && done.type == bin.type && done.name == name;
        });
    });
}

void DoneCollections::add(const Collection& collection) {
    remove(collection.day);
    for (const Bin& bin : collection.bins) {
        bins_.push_back({collection.day, bin.type, json_string(bin.name)});
    }
}

void DoneCollections::remove(Day day) {
    bins_.erase(std::remove_if(bins_.begin(), bins_.end(),
                               [&](const DoneBin& done) { return done.day == day; }),
                bins_.end());
}

void DoneCollections::remove_before(Day day) {
    bins_.erase(std::remove_if(bins_.begin(), bins_.end(),
                               [&](const DoneBin& done) { return done.day < day; }),
                bins_.end());
}

Agenda plan(const Schedule& schedule, const DoneCollections& done, const Settings& settings,
            LocalTime now, size_t count) {
    Agenda agenda;
    std::optional<size_t> open;     // the first one to remind of
    std::optional<size_t> started;  // the last one whose window has started
    for (Collection& collection : upcoming(schedule, now.day, count, settings.hidden_types)) {
        const size_t index = agenda.entries.size();
        const bool today = collection.day == now.day;
        const bool has_started =
            today || (collection.day == now.day + 1 && now.minute >= settings.reminder_start);
        const bool has_ended = today && now.minute >= settings.reminder_end;
        const bool is_done = done.contains(collection);
        if (has_started) started = index;
        if (has_started && !has_ended && !is_done && !open) open = index;
        agenda.entries.push_back({std::move(collection), is_done, has_started || is_done});
    }
    agenda.reminding = open.has_value();
    const auto first = agenda.entries.begin() + open.value_or(started.value_or(0));
    if (!agenda.entries.empty()) std::rotate(agenda.entries.begin(), first, first + 1);
    return agenda;
}

}  // namespace tonnenticker
