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
    // The hotspot is wanted but does not work. Until start() or stop().
    bool failed() const { return failed_; }
    // Whether the page can really be reached there.
    bool serving() const { return serving_; }

    // Call continuously.
    void update();

    // Whether somebody has the page open.
    bool in_use() const;
    // Whether somebody has entered something there. The page also asks when nobody looks at it.
    bool being_filled_in() const;

    // Random, but always the same on this device. Without characters that look alike.
    const std::string& password() const { return password_; }

private:
    WebResponse answer(const WebRequest& request);

    Platform& platform_;
    Setup& setup_;
    WebSetup web_;
    bool on_ = false;
    bool failed_ = false;
    bool serving_ = false;
    uint32_t served_at_ms_ = 0;  // latest time at which the servers ran, or the start
    std::string password_;
    std::optional<uint32_t> asked_at_ms_;     // by the page, latest
    std::optional<uint32_t> entered_at_ms_;
    std::optional<uint32_t> finished_at_ms_;  // the setup
    std::optional<uint32_t> told_at_ms_;      // a page has shown the end
};

}  // namespace tonnenticker
