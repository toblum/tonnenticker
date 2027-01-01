#include "network_clock.h"

#include <WiFi.h>
#include <esp_sntp.h>
#include <sys/time.h>

namespace tonnenticker {

namespace {

// The clock starts in 1970. Anything before this date means it was never set.
constexpr std::time_t kFirstPlausibleTime = 1767225600;  // 2026-01-01

}  // namespace

void NetworkClock::begin() {
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_setservername(1, "time.cloudflare.com");
    esp_sntp_init();
    // While offline it asks less and less often, so start again with a new connection.
    WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) { esp_sntp_restart(); },
                 ARDUINO_EVENT_WIFI_STA_GOT_IP);
}

std::optional<std::time_t> NetworkClock::utc_time() {
    const std::time_t now = std::time(nullptr);
    if (now < kFirstPlausibleTime) return std::nullopt;
    return now;
}

#ifdef TONNENTICKER_DEV
void NetworkClock::set(std::time_t utc_time) {
    esp_sntp_stop();
    const timeval now{utc_time, 0};
    settimeofday(&now, nullptr);
}
#endif

}  // namespace tonnenticker
