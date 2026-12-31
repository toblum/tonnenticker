#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace tonnenticker {

// Keeps the board in the network whose credentials are stored in its flash (NVS).
// Credentials only go in: there is no way to read them back, and they are never logged.
class WifiConnection {
public:
    // Connects in the background if credentials are stored.
    void begin();

    // Stores the credentials and connects with them. The password is empty for an open network.
    // False if they are too long or could not be stored.
    bool set_credentials(const std::string& ssid, const std::string& password);

    // Call continuously. Tries again after a failure; the framework gives up after some of them,
    // for example if the router still knows the board from before a restart.
    void update();

    bool online() const;

#ifdef TONNENTICKER_DEV
    // Lost connections and failed attempts since the start, and why (wifi_err_reason_t).
    int losses() const { return losses_; }
    int last_loss_reason() const { return last_loss_reason_; }

    // Makes the router disappear as far as the board can tell, or come back. Afterwards the board
    // has to find it by itself. False if the driver is busy.
    bool simulate_outage(bool outage);
#endif

private:
    // Written by the task that handles network events
    std::atomic<bool> lost_{false};
    std::atomic<uint32_t> lost_at_ms_{0};
#ifdef TONNENTICKER_DEV
    std::atomic<int> losses_{0};
    std::atomic<int> last_loss_reason_{0};
#endif
};

}  // namespace tonnenticker
