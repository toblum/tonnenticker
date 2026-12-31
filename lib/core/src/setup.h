#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "platform.h"
#include "texts.h"

namespace tonnenticker {

enum class InputProblem {
    kNone,
    kSsidMissing,
    kSsidTooLong,
    kPasswordTooShort,
    kPasswordTooLong,
};

// The setup itself: its steps, checks and results, without any screens. Whoever drives it, at the
// display or from elsewhere, all see the same state.
//
// Each finished step is stored, so after a restart it continues with the first one missing.
class Setup {
public:
    enum class Step { kLanguage, kWifi, kFinished };

    explicit Setup(Platform& platform);
    Setup(const Setup&) = delete;
    Setup& operator=(const Setup&) = delete;

    // Call continuously.
    void update();

    // Different whenever anything below has changed.
    uint32_t revision() const { return revision_; }

    Step step() const { return step_; }
    // From the network to the language, or back to the end if a network is stored.
    void go_back();

    Language language() const { return language_; }
    void choose_language(Language language);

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

    // The network of the latest attempt, otherwise the stored one.
    const std::string& ssid() const { return ssid_; }

    // Back from the end to the choice of the network. The stored one remains until another works.
    void change_wifi();

private:
    void enter(Step step);
    bool is_listed(const std::string& ssid, bool secured) const;

    Platform& platform_;
    uint32_t revision_ = 0;
    Step step_;
    Language language_;
    std::vector<WifiNetwork> networks_;
    bool scanning_ = false;
    std::string ssid_;
    std::string password_;  // of the latest attempt, until it succeeds
    bool connecting_ = false;
    std::optional<WifiResult> failure_;
};

// Whether the user has chosen a language, and which.
std::optional<Language> load_language(Platform& platform);

}  // namespace tonnenticker
