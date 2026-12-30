#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "schedule.h"
#include "settings.h"

namespace tonnenticker {

// Remembers which collections are done. A collection that gains a bin is open again.
class DoneCollections {
public:
    DoneCollections() = default;
    // Reads what text() returned. Damaged lines are left out.
    explicit DoneCollections(std::string_view text);

    bool contains(const Collection& collection) const;
    void add(const Collection& collection);
    void remove(Day day);
    void remove_before(Day day);
    std::string text() const;

private:
    struct DoneBin {
        Day day;
        Bin bin;
    };
    std::vector<DoneBin> bins_;
};

struct LocalTime {
    Day day;
    int minute;  // since midnight
};

// What there is to show and to do at a certain moment.
struct Agenda {
    struct Entry {
        Collection collection;
        bool done;
        bool can_toggle;  // from the start of its reminder window on
    };
    // The most important one first, the others by date
    std::vector<Entry> entries;
    // The first entry is in its reminder window and not done yet.
    bool reminding = false;
};

Agenda plan(const Schedule& schedule, const DoneCollections& done, const Settings& settings,
            LocalTime now, size_t count);

}  // namespace tonnenticker
