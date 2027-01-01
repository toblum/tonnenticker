#pragma once

#include "platform.h"

namespace tonnenticker {

// What a platform has seen so far while it tries a network, and what that means. Routers do not say
// that a password is wrong, the board only notices that they do not let it in.
struct WifiAttempt {
    bool joined = false;     // at least once, maybe without ever getting an address
    int rejections = 0;      // that point to a wrong password
    int not_found = 0;
    int other_failures = 0;

    // A single rejection happens with the right password, too, if the router still knows the board from
    // before a restart.
    bool failed_often() const { return rejections + not_found + other_failures >= 3; }

    // If it ends now, without a connection.
    WifiResult failure(bool has_password) const {
        if (joined) return WifiResult::kFailed;  // so the password is right
        if (rejections > 0 && has_password) return WifiResult::kWrongPassword;
        return not_found > 0 && other_failures == 0 ? WifiResult::kNotFound : WifiResult::kFailed;
    }
};

}  // namespace tonnenticker
