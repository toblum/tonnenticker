#pragma once

// A device that is set up, and a browser in the same network.

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "app_driver.h"
#include "responses.h"

namespace tonnenticker {

inline const std::time_t kNow = utc(2027, 1, 4, 11, 0);
constexpr char kHost[] = "tonnenticker.local";
constexpr char kTownHall[] =
    "{\"street\":\"Am Markt\",\"houseNumber\":\"21\",\"zip\":\"28195\",\"city\":\"Bremen\","
    "\"country\":\"DE\"}";
constexpr char kNewAddress[] =
    "{\"country\":\"AT\",\"zip\":\"8010\",\"city\":\"Graz\",\"street\":\"Hauptplatz\","
    "\"house_number\":\"1\"}";
inline const Point kFreeSpot{160, 60};

// Set up and at the main screen, online.
struct Home : AppDriver {
    explicit Home(const std::string& language = "de", std::time_t now = kNow,
                  const Settings& settings = {})
        : AppDriver(now, bremen(), language, settings) {
        platform.set_random(20261231);
        platform.set_networks({{"Beispielnetz", "example-pass"}});
        platform.store_wifi("Beispielnetz");
        platform.store("address", kTownHall);
        platform.set_server([this](const HttpRequest& request) {
            requests.push_back(request);
            return dates;
        });
        restart();
        run_for(1500);  // the daily request
        requests.clear();
    }

    PcPlatform::Answer dates{{200}, bremen()};
    std::vector<HttpRequest> requests;
    std::string token;

    WebResponse ask(WebRequest request) {
        if (!token.empty()) request.authorization = "Bearer " + token;
        platform.send_web(std::move(request));
        run_for(10);
        std::optional<WebResponse> response = platform.receive_web();
        TEST_ASSERT_TRUE_MESSAGE(response, "The device does not answer");
        return *response;
    }
    static WebRequest to_post(const std::string& target, const std::string& json) {
        return {"POST", target, kHost, std::string("http://") + kHost, "application/json", json};
    }
    std::string get(const std::string& target) {
        const WebResponse response = ask({"GET", target, kHost});
        TEST_ASSERT_EQUAL_MESSAGE(200, response.status, target.c_str());
        return response.body;
    }
    std::string post(const std::string& target, const std::string& json) {
        const WebResponse response = ask(to_post(target, json));
        TEST_ASSERT_EQUAL_MESSAGE(200, response.status, target.c_str());
        run_for(50);  // until it is drawn
        return response.body;
    }
    std::string try_pin(const std::string& pin, uint32_t peer = 1) {
        WebRequest request = to_post("/login", "{\"pin\":\"" + pin + "\",\"language\":\"de\"}");
        request.peer = peer;
        return ask(request).body;
    }
    // Empty if that was refused.
    static std::string token_in(const std::string& answer) {
        return answer.rfind("{\"token\":\"", 0) == 0 ? answer.substr(10, 32) : "";
    }
    void log_in() {
        token = token_in(try_pin(new_pin()));
        TEST_ASSERT_EQUAL(32, token.size());
    }
    bool allowed(const std::string& token) {
        this->token = token;
        return ask({"GET", "/settings", kHost}).status == 200;
    }

    std::string stored(const char* key) {
        std::string value;
        platform.load(key, [&](std::string_view piece) { value += piece; });
        return value;
    }

    std::string pin() {
        for (const std::string& text : visible_texts()) {
            if (text.size() == 7 && text[3] == ' ' &&
                text.find_first_not_of("0123456789 ") == std::string::npos) {
                return text.substr(0, 3) + text.substr(4);
            }
        }
        return "";
    }
    std::string new_pin() {
        if (!pin().empty()) tap(kIconBack);
        tap(kFreeSpot);
        TEST_ASSERT_EQUAL(6, pin().size());
        return pin();
    }

    void save(const std::string& name) {
        run_for(50);  // until it is drawn
        std::filesystem::create_directories(".pio/screenshots");
        platform.save_png(".pio/screenshots/settings-" + name + ".png");
        TEST_ASSERT_EQUAL_STRING("", layout_problem().c_str());
    }
};

inline bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

inline void assert_contains(const std::string& text, const std::string& part) {
    TEST_ASSERT_TRUE_MESSAGE(contains(text, part), ("Missing " + part + " in " + text).c_str());
}

inline void assert_contains_not(const std::string& text, const std::string& part) {
    TEST_ASSERT_FALSE_MESSAGE(contains(text, part), ("Unexpected " + part + " in " + text).c_str());
}

}  // namespace tonnenticker
