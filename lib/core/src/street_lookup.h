#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "http_client.h"
#include "json_reader.h"
#include "platform.h"

namespace tonnenticker {

// Suggests places for a postal code and streets there, from https://openplzapi.org. Only for
// convenience: whatever happens to a search, it ends soon and never stops anybody from typing.
class StreetLookup {
public:
    enum class State {
        kIdle,
        kSearching,
        kDone,
        kFailed,  // not reachable, too slow or no sensible answer
    };

    StreetLookup(Platform& platform, HttpClient& client) : platform_(platform), call_(client) {}
    StreetLookup(const StreetLookup&) = delete;
    StreetLookup& operator=(const StreetLookup&) = delete;

    // `country` as in Address.
    static bool covers(const std::string& country);

    // Call continuously.
    void update();

    // Different whenever anything below has changed.
    uint32_t revision() const { return revision_; }

    // What the results belong to. The lookup is shared, so somebody else may have asked for something
    // else since.
    std::string places_query() const { return country_ + " " + zip_; }
    std::string streets_query() const { return places_query() + " " + place_ + ", " + beginning_; }

    void find_places(const std::string& country, const std::string& zip);
    State places_state() const { return places_.state; }
    // By name. Empty after kDone if the postal code is unknown.
    const std::vector<std::string>& places() const { return places_.names; }

    // Streets in which a word starts like this. The place may be one that find_places() does not
    // know. Call again whenever the user has typed: it asks the server only when necessary and not
    // for every letter.
    void find_streets(const std::string& country, const std::string& zip,
                      const std::string& place, const std::string& beginning);
    State streets_state() const { return streets_.state; }
    // Best first. While searching these are the ones known so far.
    const std::vector<std::string>& streets() const { return matches_; }

    // Nobody waits any longer. A running request still has to end before others can start.
    void stop();

    // Forgets all results as well.
    void clear();

private:
    struct Search {
        State state = State::kIdle;
        std::string url;
        uint32_t asked_at_ms = 0;
        uint32_t delay_ms = 0;
        std::vector<std::string> names;  // from the latest answer
        bool complete = false;           // the answer contained all there are
    };

    void set_postal_code(const std::string& country, const std::string& zip);
    void reset(Search& search);
    void ask(Search& search, std::string url, uint32_t delay_ms);
    void ask_for_streets();
    void abandon(const Search& search);
    void poll();
    void keep(const std::string& name);
    void finish(Search& search, bool valid);
    void match_streets();

    Platform& platform_;
    uint32_t revision_ = 0;
    std::string country_;
    std::string zip_;
    std::string place_;  // the streets are there
    std::string beginning_;  // folded
    std::string asked_for_;  // the beginning in the latest question for streets
    Search places_;
    Search streets_;
    std::vector<std::string> matches_;
    // One request at a time
    Search* running_ = nullptr;
    HttpCall call_;
    std::optional<JsonReader> json_;
    std::vector<std::string> found_;
    size_t found_bytes_ = 0;
    bool too_much_ = false;  // more than was asked for
};

}  // namespace tonnenticker
