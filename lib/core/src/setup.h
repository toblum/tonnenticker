#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dates_request.h"
#include "location.h"
#include "platform.h"
#include "provider.h"
#include "schedule.h"
#include "street_lookup.h"
#include "texts.h"

namespace tonnenticker {

// Characters of an address, for the display, the web pages (web/address.html) and the checks. Town and
// house number are limits of binable. It takes 255 for the street, but no real name needs so many.
constexpr size_t kLongestCity = 50;
constexpr size_t kLongestStreet = 100;
constexpr size_t kLongestHouseNumber = 10;

enum class InputProblem {
    kNone,
    kSsidMissing,
    kSsidTooLong,
    kPasswordTooShort,
    kPasswordTooLong,
    kZipInvalid,
    kCityMissing,
    kCityTooLong,
    kStreetMissing,
    kStreetTooLong,
    kHouseNumberTooLong,
};

// The setup itself: its steps, checks and results, without any screens. Whoever drives it, at the
// display or from elsewhere, all see the same state.
//
// Each finished step is stored, so after a restart it continues with the first one missing.
class Setup {
public:
    enum class Step { kLanguage, kWifi, kAddress, kFinished };

    Setup(Platform& platform, HttpClient& client);
    Setup(const Setup&) = delete;
    Setup& operator=(const Setup&) = delete;

    // Call continuously.
    void update();

    // Different whenever anything below has changed.
    uint32_t revision() const { return revision_; }

    Step step() const { return step_; }
    // From the address to the network, from there to the language, or back to where the setup was
    // if the step had been finished before.
    void go_back();

    Language language() const { return language_; }
    // False if it cannot be stored. Then nothing has changed, except on a new device, which goes on.
    bool choose_language(Language language);

    // Strongest first, each name once. Hidden ones are missing.
    const std::vector<WifiNetwork>& networks() const { return networks_; }
    bool scanning() const { return scanning_; }
    void scan();

    InputProblem check_ssid(const std::string& ssid) const;
    // Only a network that is not in the list may turn out to be open.
    InputProblem check_password(const std::string& ssid, const std::string& password) const;

    // Tries to connect, unless there is a problem.
    InputProblem connect(const std::string& ssid, const std::string& password);
    void retry() { connect(ssid_, password_); }
    bool connecting() const { return connecting_; }
    // The reason until the next attempt or until dismissed.
    std::optional<WifiResult> failure() const { return failure_; }
    void dismiss_failure();

    // Different for every attempt to connect and every check of an address since the start.
    // Whoever refers to a result later can tell whether it is still the same one.
    uint32_t attempt() const { return attempt_; }

    // The latest one that was a check, whatever has tried to connect since then.
    uint32_t check_attempt() const { return check_attempt_; }

    // The latest attempt that has led to a new address or API key, 0 if none has. Only this tells
    // whoever has started one that it was successful: its failure may have been dismissed elsewhere.
    uint32_t saved_attempt() const { return saved_attempt_; }

    // The network of the latest attempt, otherwise the stored one.
    const std::string& ssid() const { return ssid_; }

    // Back to the choice of the network. The stored one remains until another works.
    void change_wifi();

    // Suggestions while entering an address. Never necessary to continue.
    StreetLookup& street_lookup() { return street_lookup_; }

    // Each part as the user has typed it. The country is a code in countries.h.
    InputProblem check_zip(const std::string& country, const std::string& zip) const;
    InputProblem check_city(const std::string& city) const;
    InputProblem check_street(const std::string& street) const;
    InputProblem check_house_number(const std::string& house_number) const;  // may be missing

    // Asks for the dates there, unless there is a problem. Stores the address if there are any. Also
    // possible after the end of the setup.
    // The time zone is one of the country in countries.h.
    InputProblem check_address(const Address& address, const std::string& time_zone);
    // Tries out another API key with the stored address. Only one that the provider accepts replaces the
    // stored one. Nothing happens without an address.
    void check_api_key(const std::string& key);
    // False if that cannot be stored. Counts as an attempt.
    bool remove_api_key();
    void retry_address() { start_check(); }
    bool checking() const { return checking_; }

    struct AddressFailure {
        std::optional<FetchError> error;  // nothing if the address is fine but was not stored
        std::optional<uint32_t> wait_s;  // the server wants no further request before that
    };
    // Until the next check or until dismissed.
    const std::optional<AddressFailure>& address_failure() const { return address_failure_; }
    void dismiss_address_failure();
    // Stores the address although there are no dates yet. Only after FetchError::kNoResult, when
    // the provider knows the place, otherwise false.
    bool save_address_anyway();

    // The latest one checked, otherwise the stored one. Without a country if there is neither.
    const Location& location() const { return location_; }

    // Back from the end. The stored address remains until another one is accepted.
    void change_address();

    // Whether an address, time zone or API key has been stored, once.
    bool take_new_location() { return std::exchange(new_location_, false); }
    // Whether that was another address than before, once. Nothing known about the old one counts there.
    bool take_other_address() { return std::exchange(other_address_, false); }
    // The dates there, once. Nothing if those known so far still count.
    std::optional<Schedule> take_dates();

private:
    void enter(Step step);
    Step first_missing_step() const;
    void start_check();
    void finish_check(DatesRequest::Result result);
    void accept_location(std::optional<Schedule> dates);
    bool is_listed(const std::string& ssid, bool secured) const;

    Platform& platform_;
    uint32_t revision_ = 0;
    uint32_t attempt_ = 0;
    uint32_t check_attempt_ = 0;
    uint32_t saved_attempt_ = 0;
    Step step_;
    Language language_;
    std::vector<WifiNetwork> networks_;
    bool scanning_ = false;
    std::string ssid_;
    std::string password_;  // of the latest attempt, until it succeeds
    bool connecting_ = false;
    std::optional<WifiResult> failure_;
    StreetLookup street_lookup_;
    Location location_;
    DatesRequest request_;
    bool checking_ = false;
    bool checking_key_ = false;  // the address is known
    bool new_location_ = false;
    bool other_address_ = false;
    std::optional<AddressFailure> address_failure_;
    std::optional<Schedule> dates_;
};

// Whether the user has chosen a language, and which.
std::optional<Language> load_language(Platform& platform);

}  // namespace tonnenticker
