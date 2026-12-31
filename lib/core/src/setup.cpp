#include "setup.h"

#include <algorithm>
#include <utility>

namespace tonnenticker {

namespace {

constexpr size_t kLongestSsid = 32;
constexpr size_t kShortestPassword = 8;
constexpr size_t kLongestPassword = 63;
constexpr size_t kKeyLength = 64;  // the key itself instead of a password, in hexadecimal
constexpr size_t kMostNetworks = 20;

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

Setup::Setup(Platform& platform) : platform_(platform), ssid_(platform.wifi_ssid()) {
    const std::optional<Language> language = load_language(platform);
    language_ = language.value_or(Language::kGerman);
    enter(!language ? Step::kLanguage : ssid_.empty() ? Step::kWifi : Step::kFinished);
}

void Setup::enter(Step step) {
    step_ = step;
    ++revision_;
    failure_.reset();
    if (!connecting_) password_.clear();
    if (step == Step::kWifi) scan();
}

void Setup::update() {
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
                // The network can come from elsewhere before the language is chosen.
                enter(load_language(platform_) ? Step::kFinished : Step::kLanguage);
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
    if (step_ != Step::kWifi || connecting_) return;
    ssid_ = platform_.wifi_ssid();
    enter(ssid_.empty() ? Step::kLanguage : Step::kFinished);
}

void Setup::choose_language(Language language) {
    language_ = language;
    platform_.save("language", language == Language::kEnglish ? "en" : "de");
    const std::string stored_ssid = platform_.wifi_ssid();
    if (!connecting_) ssid_ = stored_ssid;
    enter(stored_ssid.empty() ? Step::kWifi : Step::kFinished);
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
    platform_.start_wifi(ssid_, password_);
    ++revision_;
    return problem;
}

void Setup::dismiss_failure() {
    failure_.reset();
    ++revision_;
}

void Setup::change_wifi() { enter(Step::kWifi); }

}  // namespace tonnenticker
