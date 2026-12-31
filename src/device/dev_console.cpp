#ifdef TONNENTICKER_DEV

#include "dev_console.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_ota_ops.h>
#include <esp_rom_crc.h>
#include <lvgl.h>
#include <mbedtls/base64.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#include "locate.h"
#include "memory_probe.h"
#include "network_clock.h"
#include "test_relay.h"

namespace tonnenticker {

namespace {

constexpr size_t kLongestRequest = 512;
constexpr int kMostRowsPerAnswer = 8;

uint32_t checksum(const std::string& text) {
    return esp_rom_crc32_le(0, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

template <typename... Values>
std::string format(const char* pattern, Values... values) {
    char text[540];
    std::snprintf(text, sizeof text, pattern, values...);
    return text;
}

std::string base64(const std::vector<uint8_t>& data) {
    std::string text(4 * ((data.size() + 2) / 3) + 1, '\0');
    size_t length = 0;
    mbedtls_base64_encode(reinterpret_cast<unsigned char*>(&text[0]), text.size(), &length,
                          data.data(), data.size());
    text.resize(length);
    return text;
}

// Empty if the text is damaged.
std::string from_base64(const std::string& text) {
    std::string data(text.size(), '\0');
    size_t length = 0;
    if (mbedtls_base64_decode(reinterpret_cast<unsigned char*>(&data[0]), data.size(), &length,
                              reinterpret_cast<const unsigned char*>(text.data()),
                              text.size()) != 0) {
        return "";
    }
    data.resize(length);
    return data;
}

// "a b" becomes a and b; b is empty if there is no space.
std::pair<std::string, std::string> split(const std::string& text) {
    const size_t space = text.find(' ');
    if (space == std::string::npos) return {text, ""};
    return {text.substr(0, space), text.substr(space + 1)};
}

// The PIN at the display, in two groups of digits. Empty if there is none.
std::string find_pin(lv_obj_t* object) {
    if (lv_obj_check_type(object, &lv_label_class)) {
        const std::string text = lv_label_get_text(object);
        if (text.size() == 7 && text[3] == ' ' &&
            text.find_first_not_of("0123456789 ") == std::string::npos) {
            return text.substr(0, 3) + text.substr(4);
        }
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        std::string pin = find_pin(lv_obj_get_child(object, i));
        if (!pin.empty()) return pin;
    }
    return "";
}

}  // namespace

void DevConsole::update() {
    longest_pause_ms_ = std::max<uint32_t>(longest_pause_ms_, millis() - last_update_ms_);
    continue_fetch();
    for (const char next : platform_.usb_copy()) {
        if (next == '\n') {
            handle(line_);
            line_.clear();
        } else if (line_.size() < kLongestRequest) {
            line_ += next;
        }
    }
    last_update_ms_ = millis();  // answering takes long but does not count
}

void DevConsole::handle(const std::string& line) {
    // Lost characters can glue a damaged request to the next one, so start at the last marker.
    const size_t start = line.rfind('@');
    if (start == std::string::npos) return;
    unsigned id = 0;
    unsigned long expected = 0;
    int length = 0;
    const std::string request = line.substr(start);
    if (std::sscanf(request.c_str(), "@%u %8lx %n", &id, &expected, &length) != 2 || length == 0) {
        return;
    }
    const std::string prefix = std::to_string(id) + " ";
    const std::string command = request.substr(length);
    if (checksum(prefix + command) != expected) return;

    const std::string result = execute(command);
    const std::string answer =
        "\n@" + prefix + format("%08lx ", static_cast<unsigned long>(checksum(prefix + result))) +
        result + "\n";
    Serial.write(reinterpret_cast<const uint8_t*>(answer.data()), answer.size());
}

std::string DevConsole::execute(const std::string& command) {
    int a = 0;
    int b = 0;
    int c = 0;
    if (command == "info") return "ok " + info();
    const auto [name, arguments] = split(command);
    if (name == "wifi-credentials") return set_wifi(arguments);
    if (command == "forget-wifi") {
        platform_.wifi().forget();
        return "ok";
    }
    if (name == "locate-text") {
        // Where to tap for a text in base64. The answer never repeats it, it may be secret.
        const std::optional<lv_point_t> point = locate(from_base64(arguments));
        return point ? format("ok %d %d", static_cast<int>(point->x), static_cast<int>(point->y))
                     : "ok";
    }
    if (command == "pin") return "ok " + find_pin(lv_screen_active());  // never for a log
    if (name == "trust-test-root") return trust(arguments);
    if (name == "fetch") return fetch(arguments);
    if (command == "fetch-result") return "ok " + fetch_.result;
    if (name == "show-dates") return show_dates(std::atoll(arguments.c_str()));
    if (command == "redraw") {
        lv_obj_invalidate(lv_layer_top());
        return "ok";
    }
    if (command == "watch-memory") {
        MemoryProbe::restart();
        return "ok";
    }
    if (command == "serve-inside") {
        platform_.serve_also_at("127.0.0.1", 80, 53);
        return "ok";
    }
    if (command == "serve-at-home") {  // for a test with more load than USB can cause
        UsbPhone::hang_up();
        platform_.serve_also_at(WiFi.localIP().toString().c_str(), 8080, 8053);
        return "ok";
    }
    if (name == "phone-ask") {  // may carry credentials
        return UsbPhone::ask(from_base64(arguments)) ? "ok" : "error no web server";
    }
    if (command == "phone-answer") {
        const std::string answer = UsbPhone::answer();
        return "ok " + base64({answer.begin(), answer.end()});
    }
    if (name == "stand-in") {
        platform_.set_stand_in(from_base64(arguments));
        return "ok";
    }
    if (command == "relay") {
        // For a computer that is connected by USB anyway. Never write this address to a log.
        if (!TestRelay::start()) return "error port not available";
        return "ok " + std::string(WiFi.localIP().toString().c_str());
    }
    if (command == "screen-checksum") return "ok " + screen_checksum();
    if (std::sscanf(command.c_str(), "pixels %d %d", &a, &b) == 2) {
        if (a < 0 || b < 1 || b > kMostRowsPerAnswer || a > kScreenHeight - b) {
            return "error rows out of range";
        }
        return "ok " + pixels(a, b);
    }
    if (std::sscanf(command.c_str(), "touch %d %d", &a, &b) == 2) {
        if (a < 0 || a >= kScreenWidth || b < 0 || b >= kScreenHeight) {
            return "error point outside the screen";
        }
        platform_.simulate_touch(Touch{Touch::Finger::kThere, {a, b}});
        return "ok";
    }
    if (command == "lose-touch-chip") {
        platform_.simulate_touch(Touch{Touch::Finger::kUnknown});
        return "ok";
    }
    if (command == "release") {
        platform_.simulate_touch(std::nullopt);
        return "ok";
    }
    if (std::sscanf(command.c_str(), "led %d %d %d", &a, &b, &c) == 3) {
        const auto level = [](int value) { return static_cast<uint8_t>(constrain(value, 0, 255)); };
        platform_.set_led({level(a), level(b), level(c)});
        return "ok";
    }
    if (name == "simulate-light") {  // without a number the sensor counts again
        platform_.simulate_light(arguments.empty()
                                     ? std::nullopt
                                     : std::optional<int>(std::atoi(arguments.c_str())));
        return "ok";
    }
    if (name == "wifi-outage") {
        return platform_.wifi().simulate_outage(arguments == "1") ? "ok" : "error try again";
    }
    if (name == "skip-time") {  // <id> <seconds>, once for each ID
        static std::string latest_id;
        const auto [id, seconds] = split(arguments);
        if (id != latest_id) platform_.skip_time(std::strtoul(seconds.c_str(), nullptr, 10) * 1000);
        latest_id = id;
        return "ok";
    }
    if (name == "touch-test") {
        platform_.report_touches(arguments == "1");
        return "ok";
    }
    if (command == "pattern") {
        draw_test_pattern();
        return "ok";
    }
    long long seconds = 0;
    if (std::sscanf(command.c_str(), "time %lld", &seconds) == 1) {
        NetworkClock::set(static_cast<std::time_t>(seconds));
        return "ok";
    }
    char key[16];
    if (std::sscanf(command.c_str(), "save %15s%n", key, &a) == 1) {
        // Without a value the key is removed.
        const size_t start = std::min(command.size(), static_cast<size_t>(a) + 1);
        return platform_.save(key, command.substr(start)) ? "ok" : "error not stored";
    }
    return "error unknown command";
}

std::string DevConsole::info() {
    Display& display = platform_.display();
    const std::optional<uint8_t> touch_id = display.touch_chip_id();
    const uint32_t pause_ms = longest_pause_ms_;
    longest_pause_ms_ = 0;
    const Color led = platform_.led();
    const WebServer* phones =
        platform_.other_web_server() ? platform_.other_web_server() : platform_.web_server();
    return format("uptime_ms=%lu display=%s touch_id=%s light=%d backlight=%d led=%d,%d,%d online=%d time=%lld "
                  "free=%u block=%u low_free=%u low_block=%u app_stack=%u pause_ms=%lu "
                  "wifi_status=%d wifi_losses=%d wifi_reason=%d hotspot=%d phones=%d answering=%d slot=%s firmware=%d",
                  millis(), display.is_ili9341() ? "ILI9341" : "unknown",
                  touch_id ? format("%02x", *touch_id).c_str() : "none", platform_.light(), platform_.backlight(),
                  led.red, led.green, led.blue, platform_.online(),
                  static_cast<long long>(std::time(nullptr)), free_memory(), largest_free_block(),
                  MemoryProbe::lowest_free(), MemoryProbe::lowest_block(),
                  uxTaskGetStackHighWaterMark(nullptr), pause_ms, WiFi.status(),
                  platform_.wifi().losses(), platform_.wifi().last_loss_reason(),
                  platform_.hotspot_serves(), phones ? phones->connections() : 0,
                  phones ? phones->answering() : 0, esp_ota_get_running_partition()->label,
                  static_cast<int>(platform_.firmware().state));
}

// <ssid> <password>, both base64
std::string DevConsole::set_wifi(const std::string& arguments) {
    const auto [ssid, password] = split(arguments);
    return platform_.wifi().set_credentials(from_base64(ssid), from_base64(password))
               ? "ok"
               : "error credentials not accepted";
}

// <offset> <piece in base64> of a bundle in the format of esp_crt_bundle_set(), then "done".
// Replaces the built-in root certificates until the next restart, so a server on the developer's
// computer passes exactly the same check as a real one.
std::string DevConsole::trust(const std::string& arguments) {
    if (arguments == "done") {
        if (uploaded_roots_.empty() && !test_roots_.empty()) return "ok";  // repeated
        if (platform_.https_running()) return "error request running";  // it may be using them
        if (esp_crt_bundle_set(uploaded_roots_.data(), uploaded_roots_.size()) != ESP_OK) {
            return "error damaged bundle";
        }
        test_roots_ = std::move(uploaded_roots_);  // the data stays where it is
        uploaded_roots_.clear();
        return "ok";
    }
    const auto [offset, piece] = split(arguments);
    const std::string data = from_base64(piece);
    const size_t start = std::strtoul(offset.c_str(), nullptr, 10);
    if (data.empty() || start > uploaded_roots_.size()) return "error piece missing";
    uploaded_roots_.resize(start);
    uploaded_roots_.insert(uploaded_roots_.end(), data.begin(), data.end());
    return "ok";
}

// <id> <url> [<json>], the last two in base64. Only a new ID starts a request.
std::string DevConsole::fetch(const std::string& arguments) {
    const auto [id_text, request] = split(arguments);
    const auto [url, json] = split(request);
    const int id = std::atoi(id_text.c_str());
    if (id == fetch_.id) return "ok";
    if (!platform_.start_http({from_base64(url), from_base64(json)})) {
        return "error request not started";
    }
    MemoryProbe::restart();
    fetch_ = {};
    fetch_.id = id;
    fetch_.started_ms = millis();
    fetch_.result = "running";
    fetch_.provider = std::make_unique<Binable>();
    longest_pause_ms_ = 0;
    return "ok";
}

void DevConsole::continue_fetch() {
    if (!fetch_.provider) return;  // the response, if any, belongs to the app
    const std::optional<HttpResult> result = platform_.poll_http([this](std::string_view piece) {
        fetch_.bytes += piece.size();
        fetch_.crc = esp_rom_crc32_le(fetch_.crc, reinterpret_cast<const uint8_t*>(piece.data()),
                                      piece.size());
        fetch_.provider->read(piece);
    });
    if (!result) return;
    fetch_.schedule = fetch_.provider->finish();
    fetch_.provider.reset();
    if (result->status != 200) fetch_.schedule.reset();
    fetch_.result = format(
        "status=%d bytes=%u crc=%08lx ms=%lu pause_ms=%lu low_free=%u low_block=%u https_stack=%lu "
        "pickups=%u",
        result->status, fetch_.bytes, static_cast<unsigned long>(fetch_.crc),
        millis() - fetch_.started_ms, longest_pause_ms_, MemoryProbe::lowest_free(),
        MemoryProbe::lowest_block(), platform_.https_stack_reserve(),
        fetch_.schedule ? fetch_.schedule->pickups.size() : 0);
}

// Shows the latest response in front of everything else, as it looks at the given time.
std::string DevConsole::show_dates(std::time_t utc_time) {
    if (!fetch_.schedule) return "error no dates";
    lv_obj_clean(lv_layer_top());
    lv_obj_t* screen = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);  // hides the app behind it
    main_screen_.emplace(screen, *fetch_.schedule, Language::kGerman, platform_, Settings{});
    main_screen_->show(utc_time);
    return "ok";
}

// Run-length encoded as (count, low byte, high byte), read back from the display memory.
std::string DevConsole::pixels(int first_row, int rows) {
    std::vector<uint8_t> runs;
    std::array<uint16_t, kScreenWidth> row;
    uint16_t color = 0;
    uint8_t count = 0;
    const auto finish_run = [&] {
        if (count == 0) return;
        runs.push_back(count);
        runs.push_back(color & 0xFF);
        runs.push_back(color >> 8);
    };
    for (int y = first_row; y < first_row + rows; ++y) {
        platform_.read_row(y, row.data());
        for (const uint16_t pixel : row) {
            if (pixel != color || count == 255) {
                finish_run();
                color = pixel;
                count = 0;
            }
            ++count;
        }
    }
    finish_run();
    return base64(runs);
}

// Tells the host whether the screen changed while it was fetching the rows.
std::string DevConsole::screen_checksum() {
    std::array<uint16_t, kScreenWidth> row;
    uint32_t crc = 0;
    for (int y = 0; y < kScreenHeight; ++y) {
        platform_.read_row(y, row.data());
        crc = esp_rom_crc32_le(crc, reinterpret_cast<const uint8_t*>(row.data()), sizeof row);
    }
    return format("%08lx", static_cast<unsigned long>(crc));
}

// For the acceptance checklist: red, green, blue, yellow, white and black from left to right,
// a grey ramp below and a red square in the top left corner. Stays until the app redraws.
void DevConsole::draw_test_pattern() {
    constexpr std::array<uint16_t, 6> kColors{0xF800, 0x07E0, 0x001F, 0xFFE0, 0xFFFF, 0x0000};
    std::array<uint16_t, kScreenWidth> row;
    for (int y = 0; y < kScreenHeight; ++y) {
        for (int x = 0; x < kScreenWidth; ++x) {
            const int gray = x / 10;
            const uint16_t ramp = gray << 11 | gray << 6 | gray;
            row[x] = y < 40 ? (x < 40 ? 0xF800 : 0x0000)
                            : y < 180 ? kColors[x * kColors.size() / kScreenWidth] : ramp;
        }
        platform_.draw({0, y, kScreenWidth, 1}, row.data());
    }
}

}  // namespace tonnenticker

#endif
