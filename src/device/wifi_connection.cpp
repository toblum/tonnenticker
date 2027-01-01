#include "wifi_connection.h"

#include <Preferences.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_wifi.h>

#include <cstdio>

namespace tonnenticker {

namespace {

constexpr char kNamespace[] = "wifi";
constexpr char kCredentials[] = "credentials";  // length of the name, name, password
constexpr size_t kLongestSsid = 32;
constexpr size_t kLongestPassword = 64;
constexpr uint32_t kRetryAfterMs = 10000;  // longer than a search on all channels
// The first times, as a router often rejects the board once or twice after a restart. Ever so often
// would be a burden for a router that will not have it.
constexpr uint32_t kQuickRetryAfterMs = 3000;
constexpr int kQuickRetries = 4;
// See leave_without_address().
constexpr uint32_t kLongestWaitForAddressMs = 15000;
// Phones lose the hotspot while the radio searches on other channels.
constexpr uint32_t kRetryWithHotspotAfterMs = 60000;
constexpr int kMostPhones = 2;  // each one takes memory

constexpr uint32_t kLongestScanWaitMs = 5000;
constexpr uint32_t kLongestAttemptMs = 30000;
constexpr uint32_t kRetryAttemptAfterMs = 500;

// False if the driver did not even take the credentials, as while it is still connecting to
// another network. WiFi.begin() would return the status of an earlier attempt instead.
bool connect(const std::string& ssid, const std::string& password) {
    return WiFi.STA.begin() && WiFi.STA.connect(ssid.c_str(), password.c_str());
}

// Routers do not say that a password is wrong, the handshake just does not succeed.
bool suggests_wrong_password(int reason) {
    switch (reason) {
        case WIFI_REASON_AUTH_EXPIRE:
        case WIFI_REASON_MIC_FAILURE:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
            return true;
        default:
            return false;
    }
}

}  // namespace

void WifiConnection::begin() {
    WiFi.persistent(false);  // otherwise the driver keeps its own copy of the credentials
    WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);  // the framework's default rejects older routers
    quick_retries_ = kQuickRetries;
    WiFi.onEvent(
        [this](arduino_event_id_t, arduino_event_info_t) {
            joined_at_ms_ = millis();
            joined_ = true;
            ++joins_;
            lost_ = false;
            quick_retries_ = kQuickRetries;
        },
        ARDUINO_EVENT_WIFI_STA_CONNECTED);
    WiFi.onEvent(
        [this](arduino_event_id_t, arduino_event_info_t info) {
            joined_ = false;
            lost_at_ms_ = millis();
            lost_ = true;
            last_loss_reason_ = info.wifi_sta_disconnected.reason;
            ++losses_;
        },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    // Also without credentials: this starts the network stack, which NetworkClock needs.
    WiFi.mode(WIFI_STA);
    connect_to_stored();
}

void WifiConnection::connect_to_stored() {
    Preferences stored;
    if (!stored.begin(kNamespace, true)) return;
    if (!stored.isKey(kCredentials)) return;
    std::string value(stored.getBytesLength(kCredentials), '\0');
    stored.getBytes(kCredentials, &value[0], value.size());
    const size_t length = value.empty() ? 0 : value[0];
    if (length == 0 || value.size() < 1 + length) return;
    stored_ssid_ = value.substr(1, length);
    stored_in_use_ = connect(stored_ssid_, value.substr(1 + length));
    if (stored_in_use_) return;
    esp_wifi_disconnect();
    lost_at_ms_ = millis();
    lost_ = true;  // update() tries again
}

bool WifiConnection::store(const std::string& ssid, const std::string& password) {
    if (ssid.empty() || ssid.size() > kLongestSsid || password.size() > kLongestPassword) {
        return false;
    }
    Preferences stored;
    if (!stored.begin(kNamespace, false)) return false;
    const std::string value = static_cast<char>(ssid.size()) + ssid + password;
    if (stored.putBytes(kCredentials, value.data(), value.size()) != value.size()) return false;
    stored_ssid_ = ssid;
    return true;
}

void WifiConnection::update() {
    update_scan();
    update_attempt();
    const bool busy = scan_ == Scan::kWanted || scan_ == Scan::kRunning ||
                      attempt_ == Attempt::kWanted || attempt_ == Attempt::kRunning;
    if (busy || stored_ssid_.empty()) return;
    // With the hotspot only once a minute. It already is on the channel of the router, so joining again
    // hardly disturbs the phones, but each time the radio looks for the router for a moment.
    const bool left_just_now =
        left_at_ms_ && millis() - *left_at_ms_ < kRetryWithHotspotAfterMs;
    if (!(hotspot_ && left_just_now) && leave_without_address()) {
        left_at_ms_ = millis();
        rejoin_soon_ = true;
    }
    if (!lost_) return;
    const bool quick = (!hotspot_ || rejoin_soon_) && quick_retries_ > 0;
    if (millis() - lost_at_ms_ < (quick      ? kQuickRetryAfterMs
                                  : hotspot_ ? kRetryWithHotspotAfterMs
                                             : kRetryAfterMs)) {
        return;
    }
    lost_at_ms_ = millis();
    rejoin_soon_ = false;
    if (quick) --quick_retries_;
    if (stored_in_use_) {
        WiFi.reconnect();  // harmless while an attempt is still running
    } else {
        connect_to_stored();
    }
}

// Sometimes the router lets the board in right after rejecting it, but never gives it an address. Then
// it helps to join again, which happens soon after the loss this causes.
bool WifiConnection::leave_without_address() {
    if (!joined_ || WiFi.status() == WL_CONNECTED ||
        millis() - joined_at_ms_ <= kLongestWaitForAddressMs) {
        return false;
    }
    joined_ = false;
    esp_wifi_disconnect();
    return true;
}

bool WifiConnection::online() const {
    return attempt_ != Attempt::kRunning && WiFi.status() == WL_CONNECTED;
}

std::string WifiConnection::address() const {
    return online() ? WiFi.localIP().toString().c_str() : "";
}

std::string WifiConnection::netmask() const { return WiFi.subnetMask().toString().c_str(); }

bool WifiConnection::start_hotspot(const std::string& ssid, const std::string& password) {
    IPAddress address;
    address.fromString(kHotspotAddress);
    IPAddress first_phone = address;
    first_phone[3] += 1;
    // Name server for the phones is the board itself, see HotspotDns.
    hotspot_ = WiFi.softAPConfig(address, address, IPAddress(255, 255, 255, 0), first_phone,
                                 address) &&
               WiFi.softAP(ssid.c_str(), password.c_str(), /*channel=*/1, /*hidden=*/0, kMostPhones);
    if (!hotspot_) stop_hotspot();
    return hotspot_;
}

void WifiConnection::stop_hotspot() {
    hotspot_ = false;
    WiFi.softAPdisconnect(/*wifioff=*/true);  // the connection to the router remains
}

void WifiConnection::start_scan() {
    scan_ = Scan::kWanted;
    scan_wanted_at_ms_ = millis();
}

void WifiConnection::update_scan() {
    if (scan_ == Scan::kRunning && WiFi.scanComplete() != WIFI_SCAN_RUNNING) scan_ = Scan::kDone;
    if (scan_ != Scan::kWanted) return;
    if (WiFi.scanNetworks(/*async=*/true) == WIFI_SCAN_RUNNING) {
        scan_ = Scan::kRunning;
    } else if (millis() - scan_wanted_at_ms_ > kLongestScanWaitMs) {
        scan_ = Scan::kDone;
    } else {
        esp_wifi_disconnect();  // no scan is possible while connecting
    }
}

std::optional<std::vector<WifiNetwork>> WifiConnection::poll_scan() {
    if (scan_ != Scan::kDone) return std::nullopt;
    scan_ = Scan::kIdle;
    std::vector<WifiNetwork> networks;
    const int count = WiFi.scanComplete();  // negative if it failed
    for (int i = 0; i < count; ++i) {
        networks.push_back({WiFi.SSID(i).c_str(), static_cast<int>(WiFi.RSSI(i)),
                            WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
    }
    WiFi.scanDelete();
    return networks;
}

void WifiConnection::start_attempt(const std::string& ssid, const std::string& password) {
    attempted_ssid_ = ssid;
    attempted_password_ = password;
    attempt_ = Attempt::kWanted;
    attempt_started_at_ms_ = millis();
}

void WifiConnection::update_attempt() {
    if (attempt_ == Attempt::kWanted) {
        if (scan_ == Scan::kWanted || scan_ == Scan::kRunning) return;
        if (WiFi.status() == WL_CONNECTED || joined_) {
            esp_wifi_disconnect();  // begin() would block until this is done
            return;
        }
        seen_ = {};
        seen_losses_ = losses_;
        seen_joins_ = joins_;
        WiFi.setAutoReconnect(false);  // see below
        stored_in_use_ = false;
        if (!connect(attempted_ssid_, attempted_password_)) {
            esp_wifi_disconnect();  // from a network it may still be connecting to
            if (millis() - attempt_started_at_ms_ > kLongestAttemptMs) {
                finish_attempt(WifiResult::kFailed);
            }
            return;
        }
        attempt_started_at_ms_ = millis();
        attempt_ = Attempt::kRunning;
        return;
    }
    if (attempt_ != Attempt::kRunning) return;

    if (WiFi.status() == WL_CONNECTED) {
        if (attempted_ssid_ == WiFi.SSID().c_str()) {
            stored_in_use_ = store(attempted_ssid_, attempted_password_);
            finish_attempt(stored_in_use_ ? WifiResult::kConnected : WifiResult::kNotStored);
            return;
        }
        esp_wifi_disconnect();  // still the network before, the new one follows
    }
    seen_.joined = joins_ != seen_joins_;
    if (const int losses = losses_; losses != seen_losses_) {
        seen_losses_ = losses;
        const int reason = last_loss_reason_;
        if (reason == WIFI_REASON_ASSOC_LEAVE || reason == WIFI_REASON_STA_LEAVING) {
            // The end of the connection before this one, or the board has left without an address
        } else if (reason == WIFI_REASON_NO_AP_FOUND) {
            ++seen_.not_found;
        } else if (suggests_wrong_password(reason)) {
            ++seen_.rejections;
        } else {
            ++seen_.other_failures;
        }
    }
    const bool timeout = millis() - attempt_started_at_ms_ > kLongestAttemptMs;
    if (timeout || seen_.failed_often()) {
        finish_attempt(seen_.failure(!attempted_password_.empty()));
        return;
    }
    leave_without_address();
    if (lost_ && millis() - lost_at_ms_ > kRetryAttemptAfterMs) {
        lost_ = false;
        esp_wifi_connect();  // harmless if the framework has already done so
    }
}

void WifiConnection::finish_attempt(WifiResult result) {
    result_ = result;
    attempt_ = Attempt::kDone;
    attempted_password_.clear();
    WiFi.setAutoReconnect(true);
    if (result == WifiResult::kConnected) return;
    esp_wifi_disconnect();
    connect_to_stored();
}

std::optional<WifiResult> WifiConnection::poll_attempt() {
    if (attempt_ != Attempt::kDone) return std::nullopt;
    attempt_ = Attempt::kIdle;
    return result_;
}

#ifdef TONNENTICKER_DEV
bool WifiConnection::set_credentials(const std::string& ssid, const std::string& password) {
    if (!store(ssid, password)) return false;
    WiFi.disconnect();
    connect_to_stored();
    return true;
}

void WifiConnection::forget() {
    Preferences stored;
    if (stored.begin(kNamespace, false)) stored.clear();
    stored_ssid_.clear();
    WiFi.disconnect();
}

bool WifiConnection::simulate_outage(bool outage) {
    static wifi_config_t original;
    static bool active = false;
    if (outage == active) return true;
    esp_wifi_disconnect();  // it refuses other settings while connecting
    if (!outage) {
        active = esp_wifi_set_config(WIFI_IF_STA, &original) != ESP_OK;
        return !active;
    }
    esp_wifi_get_config(WIFI_IF_STA, &original);
    wifi_config_t missing{};
    std::snprintf(reinterpret_cast<char*>(missing.sta.ssid), sizeof missing.sta.ssid,
                  "example-%08lx", static_cast<unsigned long>(esp_random()));
    active = esp_wifi_set_config(WIFI_IF_STA, &missing) == ESP_OK;
    return active;
}
#endif

}  // namespace tonnenticker
