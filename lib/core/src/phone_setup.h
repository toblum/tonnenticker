#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "platform.h"
#include "setup.h"
#include "web_setup.h"

namespace tonnenticker {

constexpr char kHotspotName[] = "Tonnenticker";

// Setup with a phone: opens the hotspot, answers whoever joins it and closes it again at the end.
class PhoneSetup {
public:
    PhoneSetup(Platform& platform, Setup& setup);
    PhoneSetup(const PhoneSetup&) = delete;
    PhoneSetup& operator=(const PhoneSetup&) = delete;

    // Leaves the setup where it is.
    void start();
    void stop();
    bool on() const { return on_; }

    // Call continuously.
    void update();

    // Whether somebody has the page open.
    bool in_use() const;

    // Random, but always the same on this device. Without characters that look alike.
    const std::string& password() const { return password_; }

private:
    WebResponse answer(const WebRequest& request);

    Platform& platform_;
    Setup& setup_;
    WebSetup web_;
    bool on_ = false;
    std::string password_;
    std::optional<uint32_t> asked_at_ms_;     // by the page, latest
    std::optional<uint32_t> finished_at_ms_;  // the setup
    std::optional<uint32_t> told_at_ms_;      // the page that the setup is finished
};

}  // namespace tonnenticker
