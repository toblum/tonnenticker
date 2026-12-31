#include "wifi_connection.h"

#include <Preferences.h>
#include <WiFi.h>

namespace tonnenticker {

namespace {

constexpr char kNamespace[] = "wifi";
constexpr size_t kLongestSsid = 32;
constexpr size_t kLongestPassword = 64;
constexpr uint32_t kRetryAfterMs = 10000;  // longer than a search on all channels

void connect(const char* ssid, const char* password) {
    WiFi.persistent(false);  // otherwise the driver keeps its own copy of the credentials
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
}

}  // namespace

void WifiConnection::begin() {
    WiFi.onEvent([this](arduino_event_id_t, arduino_event_info_t) { lost_ = false; },
                 ARDUINO_EVENT_WIFI_STA_CONNECTED);
    WiFi.onEvent(
        [this](arduino_event_id_t, [[maybe_unused]] arduino_event_info_t info) {
            lost_at_ms_ = millis();
            lost_ = true;
#ifdef TONNENTICKER_DEV
            ++losses_;
            last_loss_reason_ = info.wifi_sta_disconnected.reason;
#endif
        },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    Preferences stored;
    if (!stored.begin(kNamespace, true)) return;
    const String ssid = stored.getString("ssid");
    if (!ssid.isEmpty()) connect(ssid.c_str(), stored.getString("password").c_str());
}

bool WifiConnection::set_credentials(const std::string& ssid, const std::string& password) {
    if (ssid.empty() || ssid.size() > kLongestSsid || password.size() > kLongestPassword) {
        return false;
    }
    Preferences stored;
    if (!stored.begin(kNamespace, false)) return false;
    if (stored.putString("ssid", ssid.c_str()) != ssid.size()) return false;
    if (stored.putString("password", password.c_str()) != password.size()) return false;
    WiFi.disconnect();
    connect(ssid.c_str(), password.c_str());
    return true;
}

void WifiConnection::update() {
    if (!lost_ || millis() - lost_at_ms_ < kRetryAfterMs) return;
    lost_at_ms_ = millis();
    WiFi.reconnect();
}

bool WifiConnection::online() const { return WiFi.status() == WL_CONNECTED; }

}  // namespace tonnenticker
