#include "setup.h"

#include <algorithm>
#include <utility>

#include "countries.h"
#include "search_text.h"

namespace tonnenticker {

namespace {

constexpr size_t kLongestSsid = 32;
constexpr size_t kShortestPassword = 8;
constexpr size_t kLongestPassword = 63;
constexpr size_t kKeyLength = 64;  // the key itself instead of a password, in hexadecimal
constexpr size_t kMostNetworks = 20;

// Limits of binable
constexpr size_t kLongestCity = 50;
constexpr size_t kLongestStreet = 255;
constexpr size_t kLongestHouseNumber = 10;

bool is_key(const std::string& password) {
    return password.size() == kKeyLength &&
           password.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
}

}  // namespace

std::optional<Language> load_language(Platform& platform) {
    std::string value;
    platform.load("language", [&](std::string_view piece) { value += piece; });
    if (value == "de") return Language::kGerman;
    if (value == "en") return Language::kEnglish;
    return std::nullopt;
}

Setup::Setup(Platform& platform, HttpClient& client)
    : platform_(platform),
      ssid_(platform.wifi_ssid()),
      street_lookup_(platform, client),
      location_(load_location(platform).value_or(Location{})),
      request_(platform, client) {
    const std::optional<Language> language = load_language(platform);
    language_ = language.value_or(Language::kGerman);
    enter(language ? first_missing_step() : Step::kLanguage);
}

// After the language, which only a new device lacks.
Setup::Step Setup::first_missing_step() const {
    if (platform_.wifi_ssid().empty()) return Step::kWifi;
    return load_location(platform_) ? Step::kFinished : Step::kAddress;
}

void Setup::enter(Step step) {
    step_ = step;
    ++revision_;
    if (step == Step::kFinished) street_lookup_.clear();  // needs a lot of memory
    failure_.reset();
    if (!connecting_) password_.clear();
    if (step == Step::kWifi) scan();
}

void Setup::update() {
    if (checking_) {
        if (!request_.running()) {
            request_.start(location_);  // once the street lookup is done
        } else if (std::optional<DatesRequest::Result> result = request_.poll()) {
            finish_check(std::move(*result));
        }
    }
    // Only after the check, which has priority.
    street_lookup_.update();
    if (scanning_) {
        if (std::optional<std::vector<WifiNetwork>> found = platform_.poll_wifi_scan()) {
            networks_ = std::move(*found);
            std::sort(networks_.begin(), networks_.end(),
                      [](const WifiNetwork& a, const WifiNetwork& b) { return a.signal > b.signal; });
            // Several access points of one network share its name.
            std::vector<WifiNetwork> unique;
            for (WifiNetwork& network : networks_) {
                const bool known = std::any_of(
                    unique.begin(), unique.end(),
                    [&](const WifiNetwork& other) { return other.ssid == network.ssid; });
                if (!known && !network.ssid.empty() && unique.size() < kMostNetworks) {
                    unique.push_back(std::move(network));
                }
            }
            networks_ = std::move(unique);
            scanning_ = false;
            ++revision_;
        }
    }
    if (connecting_) {
        if (const std::optional<WifiResult> result = platform_.poll_wifi()) {
            connecting_ = false;
            if (*result == WifiResult::kConnected) {
                networks_ = {};
                // The network can also come from elsewhere: before the language is chosen, or
                // while somebody enters an address.
                if (!load_language(platform_)) {
                    enter(Step::kLanguage);
                } else if (step_ != Step::kAddress) {
                    enter(first_missing_step());
                } else {
                    password_.clear();
                    ++revision_;
                }
            } else {
                if (step_ != Step::kWifi) {  // attempted from elsewhere, nobody corrects it here
                    ssid_ = platform_.wifi_ssid();
                    password_.clear();
                }
                failure_ = result;
                ++revision_;
            }
        }
    }
}

void Setup::go_back() {
    if (step_ == Step::kAddress && !checking_) {
        address_failure_.reset();
        const std::optional<Location> stored = load_location(platform_);
        if (stored) location_ = *stored;
        enter(stored ? Step::kFinished : Step::kWifi);
        return;
    }
    if (step_ != Step::kWifi || connecting_) return;
    ssid_ = platform_.wifi_ssid();
    enter(ssid_.empty() ? Step::kLanguage : first_missing_step());
}

bool Setup::choose_language(Language language) {
    const bool stored = platform_.save("language", language == Language::kEnglish ? "en" : "de");
    if (!stored && step_ != Step::kLanguage) return false;
    language_ = language;
    const std::string stored_ssid = platform_.wifi_ssid();
    if (step_ != Step::kLanguage) {  // on the phone it can be changed at any time
        ++revision_;
        return true;
    }
    if (!connecting_) ssid_ = stored_ssid;
    enter(first_missing_step());
    return stored;
}

void Setup::scan() {
    if (scanning_ || connecting_) return;
    scanning_ = true;
    platform_.start_wifi_scan();
    ++revision_;
}

bool Setup::is_listed(const std::string& ssid, bool secured) const {
    return std::any_of(networks_.begin(), networks_.end(), [&](const WifiNetwork& network) {
        return network.ssid == ssid && network.secured == secured;
    });
}

InputProblem Setup::check_ssid(const std::string& ssid) const {
    if (ssid.empty()) return InputProblem::kSsidMissing;
    if (ssid.size() > kLongestSsid) return InputProblem::kSsidTooLong;
    return InputProblem::kNone;
}

InputProblem Setup::check_password(const std::string& ssid, const std::string& password) const {
    if (password.empty() && !is_listed(ssid, true)) return InputProblem::kNone;
    if (password.size() < kShortestPassword) return InputProblem::kPasswordTooShort;
    if (password.size() > kLongestPassword && !is_key(password)) {
        return InputProblem::kPasswordTooLong;
    }
    return InputProblem::kNone;
}

InputProblem Setup::connect(const std::string& ssid, const std::string& password) {
    InputProblem problem = check_ssid(ssid);
    if (problem == InputProblem::kNone) problem = check_password(ssid, password);
    if (problem != InputProblem::kNone || connecting_) return problem;
    ssid_ = ssid;
    password_ = password;
    failure_.reset();
    connecting_ = true;
    ++attempt_;
    platform_.start_wifi(ssid_, password_);
    ++revision_;
    return problem;
}

void Setup::dismiss_failure() {
    failure_.reset();
    ++revision_;
}

void Setup::change_wifi() {
    address_failure_.reset();
    enter(Step::kWifi);
}

InputProblem Setup::check_zip(const std::string& country, const std::string& zip) const {
    const Country* found = find_country(country);
    return found && !format_zip(*found, zip).empty() ? InputProblem::kNone
                                                     : InputProblem::kZipInvalid;
}

InputProblem Setup::check_city(const std::string& city) const {
    if (trim(city).empty()) return InputProblem::kCityMissing;
    return count_characters(trim(city)) > kLongestCity ? InputProblem::kCityTooLong
                                                       : InputProblem::kNone;
}

InputProblem Setup::check_street(const std::string& street) const {
    if (trim(street).empty()) return InputProblem::kStreetMissing;
    return count_characters(trim(street)) > kLongestStreet ? InputProblem::kStreetTooLong
                                                           : InputProblem::kNone;
}

InputProblem Setup::check_house_number(const std::string& house_number) const {
    return count_characters(trim(house_number)) > kLongestHouseNumber
               ? InputProblem::kHouseNumberTooLong
               : InputProblem::kNone;
}

InputProblem Setup::check_address(const Address& address, const std::string& time_zone) {
    for (const InputProblem problem :
         {check_zip(address.country, address.zip), check_city(address.city),
          check_street(address.street), check_house_number(address.house_number)}) {
        if (problem != InputProblem::kNone) return problem;
    }
    if (checking_) return InputProblem::kNone;
    location_.address = {trim(address.street), trim(address.house_number),
                         format_zip(*find_country(address.country), address.zip),
                         trim(address.city), address.country};
    location_.time_zone = time_zone;
    // Not one that was refused a moment ago
    if (const std::optional<Location> stored = load_location(platform_)) {
        location_.api_key = stored->api_key;
    }
    checking_key_ = false;
    start_check();
    return InputProblem::kNone;
}

void Setup::check_api_key(const std::string& key) {
    const std::optional<Location> stored = load_location(platform_);
    if (!stored || checking_) return;
    location_ = *stored;
    location_.api_key = key;
    checking_key_ = true;
    start_check();
}

bool Setup::remove_api_key() {
    if (!platform_.save("api_key", "")) return false;
    location_.api_key.clear();
    saved_attempt_ = check_attempt_ = ++attempt_;
    ++revision_;
    address_failure_.reset();
    new_location_ = true;
    return true;
}

void Setup::start_check() {
    address_failure_.reset();
    checking_ = true;
    check_attempt_ = ++attempt_;
    street_lookup_.stop();
    ++revision_;
}

void Setup::finish_check(DatesRequest::Result result) {
    checking_ = false;
    // Without dates the key is right all the same.
    if (!result.schedule && !(checking_key_ && result.error == FetchError::kNoResult)) {
        address_failure_ = AddressFailure{result.error, result.wait_s};
        ++revision_;
        return;
    }
    accept_location(std::move(result.schedule));
}

bool Setup::save_address_anyway() {
    if (!address_failure_ || address_failure_->error != FetchError::kNoResult) return false;
    address_failure_.reset();
    accept_location(std::nullopt);
    return true;
}

void Setup::accept_location(std::optional<Schedule> dates) {
    const std::optional<Location> before = load_location(platform_);
    const bool other = !before || to_json(before->address) != to_json(location_.address);
    bool stored = true;
    if (other) {
        // They belong to the previous address, so they go first: should the power fail in between, that
        // address merely gets its dates again. Without "fetch" this happens at once.
        for (const char* key : {"fetch", "response", "done"}) stored = stored && platform_.save(key, "");
    }
    if (!stored || !save_location(platform_, location_)) {
        address_failure_ = AddressFailure{};
        ++revision_;
        return;
    }
    if (other && !dates) dates.emplace();
    dates_ = std::move(dates);
    new_location_ = true;
    saved_attempt_ = check_attempt_;
    other_address_ = other;
    if (step_ == Step::kWifi) {  // somebody has begun to change it since the check was started
        ++revision_;
    } else {
        enter(Step::kFinished);
    }
}

void Setup::dismiss_address_failure() {
    address_failure_.reset();
    ++revision_;
}

void Setup::change_address() {
    if (checking_) return;  // from elsewhere, and soon done
    address_failure_.reset();
    location_ = load_location(platform_).value_or(location_);
    enter(Step::kAddress);
}

std::optional<Schedule> Setup::take_dates() { return std::exchange(dates_, std::nullopt); }

}  // namespace tonnenticker
