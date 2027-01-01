#pragma once

#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "platform.h"
#include "wifi_attempt.h"

namespace tonnenticker {

// Keeps the board in the network whose credentials are stored in its flash (NVS), looks for others
// and tries them out. Passwords only go in: there is no way to read them back, and neither they
// nor names of networks are ever logged.
class WifiConnection {
public:
    // Connects in the background if credentials are stored.
    void begin();

    // Call continuously. Tries again after a failure; the framework gives up after some of them,
    // for example if the router still knows the board from before a restart.
    void update();

    bool online() const;
    // In the network at home, empty without a connection.
    std::string address() const;
    std::string netmask() const;
    const std::string& ssid() const { return stored_ssid_; }

    // See Platform. False if the hotspot could not be opened.
    bool start_hotspot(const std::string& ssid, const std::string& password);
    void stop_hotspot();

    // See Platform. Only one of these runs at a time, an attempt waits for the end of a scan.
    void start_scan();
    std::optional<std::vector<WifiNetwork>> poll_scan();
    void start_attempt(const std::string& ssid, const std::string& password);
    std::optional<WifiResult> poll_attempt();

#ifdef TONNENTICKER_DEV
    // Stores the credentials without trying them first and connects with them. The password is
    // empty for an open network. False if they are too long or could not be stored.
    bool set_credentials(const std::string& ssid, const std::string& password);
    void forget();

    // Lost connections and failed attempts since the start, and why (wifi_err_reason_t).
    int losses() const { return losses_; }
    int last_loss_reason() const { return last_loss_reason_; }

    // Makes the router disappear as far as the board can tell, or come back. Afterwards the board
    // has to find it by itself. False if the driver is busy.
    bool simulate_outage(bool outage);
#endif

private:
    enum class Scan { kIdle, kWanted, kRunning, kDone };
    enum class Attempt { kIdle, kWanted, kRunning, kDone };

    // Name and password belong together, so they are stored as one value.
    bool store(const std::string& ssid, const std::string& password);
    void connect_to_stored();
    bool leave_without_address();
    void update_scan();
    void update_attempt();
    void finish_attempt(WifiResult result);

    std::string stored_ssid_;
    bool hotspot_ = false;
    bool stored_in_use_ = false;  // the driver knows the stored credentials, not others

    Scan scan_ = Scan::kIdle;
    uint32_t scan_wanted_at_ms_ = 0;

    Attempt attempt_ = Attempt::kIdle;
    std::string attempted_ssid_;
    std::string attempted_password_;
    uint32_t attempt_started_at_ms_ = 0;
    int seen_losses_ = 0;
    int seen_joins_ = 0;
    WifiAttempt seen_;
    WifiResult result_ = WifiResult::kFailed;

    bool rejoin_soon_ = false;  // the board has left by itself
    std::optional<uint32_t> left_at_ms_;  // latest

    // Written by the task that handles network events
    std::atomic<bool> joined_{false};  // maybe still without an address
    std::atomic<uint32_t> joined_at_ms_{0};
    std::atomic<bool> lost_{false};
    std::atomic<uint32_t> lost_at_ms_{0};
    std::atomic<int> quick_retries_{0};  // left
    std::atomic<int> joins_{0};
    std::atomic<int> losses_{0};
    std::atomic<int> last_loss_reason_{0};
};

}  // namespace tonnenticker
