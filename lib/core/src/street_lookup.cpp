#include "street_lookup.h"

#include <algorithm>
#include <cstdio>
#include <string_view>
#include <utility>

#include "search_text.h"

namespace tonnenticker {

namespace {

constexpr size_t kPageSize = 50;  // the most the server allows
constexpr size_t kLargestPage = 6000;  // bytes in the names, three times the usual
constexpr uint32_t kPatienceMs = 8000;
constexpr int kTimeoutMs = 5000;
constexpr uint32_t kTypingPauseMs = 300;
constexpr size_t kShortestBeginning = 2;  // a single letter has too many matches

// The server compares with regular expressions, ignoring upper and lower case.
std::string pattern(const std::string& folded) {
    std::string result = "(^|[ .'-])";
    for (size_t i = 0; i < folded.size(); ++i) {
        const std::string_view rest = std::string_view(folded).substr(i);
        if (rest.substr(0, 4) == "str ") {
            result += "str[^ ]*";
            i += 2;
        } else if (rest.substr(0, 2) == "ss") {
            result += "(ss|ß)";
            ++i;
        } else {
            switch (folded[i]) {
                case 'a': result += "[aäàâ]"; break;
                case 'c': result += "[cç]"; break;
                case 'e': result += "[eéèêë]"; break;
                case 'i': result += "[iîïì]"; break;
                case 'o': result += "[oöôò]"; break;
                case 'u': result += "[uüùû]"; break;
                case ' ': result += "[ .'-]+"; break;
                default: result += folded[i];
            }
        }
    }
    return result;
}

std::string url_encode(const std::string& text) {
    std::string result;
    for (const char c : text) {
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
            result += c;
        } else {
            char code[4];
            std::snprintf(code, sizeof code, "%%%02X", static_cast<unsigned>(c) & 0xFF);
            result += code;
        }
    }
    return result;
}

std::string url(const std::string& country, const char* what, const std::string& zip) {
    std::string path = country;
    for (char& c : path) c = static_cast<char>(c + 'a' - 'A');
    return "https://openplzapi.org/" + path + "/" + what + "?postalCode=" + url_encode(zip) +
           "&pageSize=" + std::to_string(kPageSize);
}

// Without the parts of a town ("Graz, 01.Bez.:Innere Stadt", "Lausanne 25").
std::string without_district(const std::string& place) {
    std::string name = place.substr(0, place.find(','));
    const size_t end = name.find_last_not_of("0123456789");
    if (end != std::string::npos && name[end] == ' ') name.erase(end + 1);
    return trim(name);
}

// Written out: "Marktstr." is an abbreviation for the directory only.
std::string without_abbreviation(std::string street) {
    for (const auto& [brief, full] : {std::pair{"str.", "straße"}, std::pair{"Str.", "Straße"}}) {
        for (size_t start = street.find(brief); start != std::string::npos;
             start = street.find(brief)) {
            street.replace(start, 4, full);
        }
    }
    return street;
}

bool starts_with(const std::string& text, const std::string& beginning) {
    return text.compare(0, beginning.size(), beginning) == 0;
}

}  // namespace

bool StreetLookup::covers(const std::string& country) {
    return country == "DE" || country == "AT" || country == "CH" || country == "LI";
}

void StreetLookup::reset(Search& search) {
    abandon(search);
    search = {};
}

void StreetLookup::abandon(const Search& search) {
    if (running_ != &search) return;
    call_.abandon();
    running_ = nullptr;
    json_.reset();
    found_ = {};
}

void StreetLookup::set_postal_code(const std::string& country, const std::string& zip) {
    if (country == country_ && zip == zip_) return;
    country_ = country;
    zip_ = zip;
    reset(places_);
    reset(streets_);
    place_.clear();
    beginning_.clear();
    match_streets();
}

void StreetLookup::stop() {
    for (Search* search : {&places_, &streets_}) {
        if (search->state == State::kSearching) reset(*search);
    }
    ++revision_;
}

void StreetLookup::clear() {
    set_postal_code("", "");
    match_streets();
    ++revision_;
}

void StreetLookup::ask(Search& search, std::string url, uint32_t delay_ms) {
    abandon(search);
    search.state = State::kSearching;
    search.url = std::move(url);
    search.asked_at_ms = platform_.uptime_ms();
    search.delay_ms = delay_ms;
    ++revision_;
}

void StreetLookup::find_places(const std::string& country, const std::string& zip) {
    set_postal_code(country, zip);
    if (places_.state == State::kDone) return;
    ask(places_, url(country, "Localities", zip), 0);
}

void StreetLookup::find_streets(const std::string& country, const std::string& zip,
                                const std::string& place, const std::string& beginning) {
    set_postal_code(country, zip);
    if (place != place_) reset(streets_);
    place_ = place;
    beginning_ = fold(beginning);
    match_streets();
    ++revision_;
    if (streets_.state != State::kIdle && starts_with(beginning_, asked_for_)) {
        // The coming answer may be enough, and a complete one certainly is.
        if (streets_.state == State::kSearching && running_ == &streets_) return;
        if (streets_.state == State::kDone && streets_.complete) return;
    }
    ask_for_streets();
}

void StreetLookup::ask_for_streets() {
    // Without any letter the answer is complete in small places, so suggestions come at once.
    if (!beginning_.empty() && beginning_.size() < kShortestBeginning) {
        abandon(streets_);
        if (streets_.state != State::kDone) streets_.state = State::kIdle;
        return;
    }
    if (streets_.state == State::kDone && beginning_ == asked_for_) return;
    std::string address = url(country_, "Streets", zip_);
    const std::vector<std::string>& places = places_.names;
    if (places.size() > 1 && std::count(places.begin(), places.end(), place_)) {
        std::string locality = "^" + place_;
        for (char& c : locality) {
            if (c == '(' || c == ')') c = '.';
        }
        address += "&locality=" + url_encode(locality);
    }
    if (!beginning_.empty()) address += "&name=" + url_encode(pattern(beginning_));
    asked_for_ = beginning_;
    ask(streets_, std::move(address), beginning_.empty() ? 0 : kTypingPauseMs);
}

void StreetLookup::update() {
    if (running_) poll();
    for (Search* search : {&places_, &streets_}) {
        if (search->state != State::kSearching) continue;
        const uint32_t waited_ms = platform_.uptime_ms() - search->asked_at_ms;
        if (waited_ms > kPatienceMs) {
            abandon(*search);
            finish(*search, false);
        } else if (!running_ && waited_ms >= search->delay_ms) {
            HttpRequest request{search->url, ""};
            request.timeout_ms = kTimeoutMs;
            if (!call_.start(request, [this](std::string_view piece) { json_->read(piece); })) {
                return;  // busy, try again
            }
            running_ = search;
            found_.clear();
            found_bytes_ = 0;
            too_much_ = false;
            // An array of objects, whose other values are objects of their own
            json_.emplace([](const JsonReader::Path&) {},
                          [this](const JsonReader::Path& path, const std::string& value) {
                              if (path.size() == 2 && path[1] == "name") keep(value);
                          });
        }
    }
}

void StreetLookup::keep(const std::string& name) {
    found_bytes_ += name.size();
    if (found_.size() == kPageSize || found_bytes_ > kLargestPage) {
        too_much_ = true;
        found_.clear();
    }
    if (!too_much_) found_.push_back(name);
}

void StreetLookup::poll() {
    const std::optional<HttpResult> result = call_.poll();
    if (!result) return;
    Search& search = *running_;
    const bool valid = result->status == 200 && json_->complete() && !too_much_;
    running_ = nullptr;
    json_.reset();
    finish(search, valid);
    found_ = {};
}

void StreetLookup::finish(Search& search, bool valid) {
    search.state = valid ? State::kDone : State::kFailed;
    search.complete = valid && found_.size() < kPageSize;
    search.names.clear();
    if (valid) {
        for (const std::string& name : found_) {
            if (!is_utf8(name)) continue;
            const std::string clean = &search == &places_ ? without_district(name)
                                      : country_ == "DE"  ? without_abbreviation(name)
                                                          : name;
            // The same name can belong to several districts.
            if (std::count(search.names.begin(), search.names.end(), clean) == 0) {
                search.names.push_back(clean);
            }
        }
    }
    if (&search == &streets_) {
        match_streets();
        if (valid && !search.complete && beginning_ != asked_for_) ask_for_streets();
    }
    ++revision_;
}

void StreetLookup::match_streets() {
    matches_.clear();
    for (const size_t index : find_matches(streets_.names, beginning_)) {
        matches_.push_back(streets_.names[index]);
    }
}

}  // namespace tonnenticker
