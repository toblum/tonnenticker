#include "../support/app_driver.h"
#include "../support/responses.h"

#include <algorithm>
#include <filesystem>
#include <functional>

#include "location.h"
#include "wifi_attempt.h"

using namespace tonnenticker;

namespace {

constexpr int kMinute = 60;
constexpr Point kFreeSpot{160, 20};
const Location kTownHall{{"Am Markt", "21", "28195", "Bremen", "DE"}, kDefaultTimeZone, "test-key"};

// Everything is set up, and the router is there.
struct Finished : AppDriver {
    explicit Finished(const std::string& dates = bremen(), const std::string& language = "de",
                      std::optional<std::time_t> time = utc(2027, 1, 4, 11, 0))
        : AppDriver(time, dates, language) {
        platform.set_networks({{"Müllers Funknetz", "example-pass", -48},
                               {"Neuer Router", "example-new", -55}});
        platform.store_wifi("Müllers Funknetz");
        platform.store("hotspot", "example-hotspot");
        save_location(platform, kTownHall);
        platform.set_server([](const HttpRequest&) { return PcPlatform::Answer{{500}}; });
        restart();
    }

    void save(const std::string& name) {
        std::filesystem::create_directories(".pio/screenshots");
        platform.save_png(".pio/screenshots/settings-" + name + ".png");
        assert_layout(*this);
    }

    std::string stored(const char* key) {
        std::string value;
        platform.load(key, [&](std::string_view piece) { value += piece; });
        return value;
    }

    void lose_router() {
        platform.set_networks({{"Neuer Router", "example-new", -55}});
        pass_seconds(10 * kMinute);
    }

    void open_wifi() {
        tap(kFreeSpot);
        tap("WLAN ändern");
        run_for(2000);
    }

    void open_reset() {
        tap(kFreeSpot);
        tap("Auf Werkseinstellungen zurücksetzen");
    }

    void assert_untouched() {
        TEST_ASSERT_TRUE(platform.wifi_ssid() == "Müllers Funknetz");
        TEST_ASSERT_TRUE(load_location(platform).has_value());
        TEST_ASSERT_FALSE(stored("response").empty());
    }
};

const char* const kHold = "Zum Löschen drei Sekunden halten";
const char* const kLetGo = "Jetzt loslassen";

}  // namespace

static void test_a_tap_on_a_free_spot_opens_the_settings() {
    Finished app;
    app.tap(kFreeSpot);
    ASSERT_SHOWS(app, "Einstellungen");
    ASSERT_SHOWS(app, "Müllers Funknetz");
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Mittwoch");
}

static void test_forgotten_settings_give_way_to_the_dates() {
    Finished app;
    app.tap(kFreeSpot);
    app.pass_seconds(100);
    ASSERT_SHOWS(app, "Einstellungen");
    app.pass_seconds(30);
    ASSERT_SHOWS(app, "Mittwoch");

    app.open_wifi();
    app.pass_seconds(4 * kMinute);
    ASSERT_SHOWS(app, "WLAN wählen");
    app.pass_seconds(kMinute);
    ASSERT_SHOWS(app, "Mittwoch");

    app.open_wifi();
    app.tap("Per Handy einrichten");
    app.pass_seconds(6 * kMinute);
    ASSERT_SHOWS(app, "Mittwoch");
    TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
    app.assert_untouched();
}

static void test_a_new_network_keeps_everything_else() {
    Finished app;
    app.platform.store("done", "20824 paper Papier");
    app.open_wifi();
    app.tap("Neuer Router");
    app.type("example-new");
    app.tap("Verbinden");
    app.run_for(3000);

    ASSERT_SHOWS(app, "Mittwoch");
    TEST_ASSERT_TRUE(app.platform.wifi_ssid() == "Neuer Router");
    const std::optional<Location> location = load_location(app.platform);
    TEST_ASSERT_TRUE(to_json(location->address) == to_json(kTownHall.address));
    TEST_ASSERT_TRUE(location->api_key == "test-key");
    TEST_ASSERT_TRUE(app.stored("done") == "20824 paper Papier");
    TEST_ASSERT_FALSE(app.stored("response").empty());
    app.restart();
    ASSERT_SHOWS(app, "Mittwoch");
}

static void test_the_notice_leads_to_the_networks_while_the_hotspot_is_still_open() {
    Finished app;
    app.lose_router();
    app.tap("WLAN getrennt");
    app.tap("Per Handy einrichten");
    app.platform.send_web({"POST", "/keep-wifi", "4.3.2.1", "http://4.3.2.1", "application/json", "{}"});
    app.run_for(500);
    TEST_ASSERT_TRUE(app.platform.hotspot().has_value());
    app.tap("WLAN getrennt");
    app.run_for(2000);
    TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
    ASSERT_SHOWS(app, "WLAN wählen");
    ASSERT_SHOWS(app, "Neuer Router");
}

static void test_a_password_is_only_wrong_if_the_router_never_let_the_board_in() {
    const auto failure = [](const WifiAttempt& seen, bool has_password = true) {
        return static_cast<int>(seen.failure(has_password));
    };
    const int kWrong = static_cast<int>(WifiResult::kWrongPassword);
    const int kFailed = static_cast<int>(WifiResult::kFailed);
    const int kNotFound = static_cast<int>(WifiResult::kNotFound);
    // joined, rejections, not found, other failures
    TEST_ASSERT_EQUAL(kWrong, failure({false, 3, 0, 0}));
    TEST_ASSERT_EQUAL(kWrong, failure({false, 1, 1, 1}));
    TEST_ASSERT_EQUAL(kFailed, failure({false, 3, 0, 0}, /*has_password=*/false));
    TEST_ASSERT_EQUAL(kFailed, failure({true, 1, 0, 0}));  // rejected once, then without an address
    TEST_ASSERT_EQUAL(kFailed, failure({true, 2, 1, 0}));
    TEST_ASSERT_EQUAL(kFailed, failure({true, 0, 3, 0}));
    TEST_ASSERT_EQUAL(kNotFound, failure({false, 0, 3, 0}));
    TEST_ASSERT_EQUAL(kFailed, failure({false, 0, 2, 1}));
    TEST_ASSERT_EQUAL(kFailed, failure({}));

    TEST_ASSERT_FALSE(WifiAttempt{}.failed_often());
    TEST_ASSERT_FALSE((WifiAttempt{true, 1, 1, 0}).failed_often());
    TEST_ASSERT_TRUE((WifiAttempt{false, 1, 1, 1}).failed_often());
}

static void test_the_phone_can_change_the_network_and_the_language() {
    Finished app;
    app.open_wifi();
    app.tap("Per Handy einrichten");
    const auto post = [&](const std::string& target, const std::string& body) {
        app.platform.send_web({"POST", target, "4.3.2.1", "http://4.3.2.1", "application/json", body});
        app.run_for(100);
        TEST_ASSERT_EQUAL(200, app.platform.receive_web()->status);
    };
    post("/language", "{\"language\":\"en\"}");
    post("/connect", "{\"ssid\":\"Neuer Router\",\"password\":\"example-new\"}");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Wednesday");
    TEST_ASSERT_TRUE(app.platform.wifi_ssid() == "Neuer Router");
}

static void test_a_page_left_open_on_a_phone_does_not_stop_the_daily_request() {
    Finished app;
    int requests = 0;
    app.platform.set_server([&](const HttpRequest&) {
        ++requests;
        return PcPlatform::Answer{{200}, bremen()};
    });
    app.open_wifi();
    app.tap("Per Handy einrichten");
    const auto send = [&](const WebRequest& request) {
        app.platform.send_web(request);
        app.pass_seconds(3);
        app.platform.receive_web();
    };
    // Somebody types on the phone for a while. That does not count as leaving it.
    for (int i = 0; i < 7; ++i) {
        for (int k = 0; k < 20; ++k) send({"GET", "/state", "4.3.2.1"});
        send({"POST", "/language", "4.3.2.1", "http://4.3.2.1", "application/json",
              "{\"language\":\"de\"}"});
        TEST_ASSERT_TRUE(app.platform.hotspot().has_value());
    }
    // Then only the page itself goes on asking.
    for (int i = 0; i < 6 * 20; ++i) send({"GET", "/state", "4.3.2.1"});
    TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
    ASSERT_SHOWS(app, "Mittwoch");
    app.assert_untouched();
    const int before = requests;
    app.pass_seconds(24 * 60 * kMinute);
    TEST_ASSERT_GREATER_THAN(before, requests);
}

static void test_going_back_or_failing_keeps_the_old_network() {
    Finished app;
    app.open_wifi();
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Mittwoch");
    app.assert_untouched();

    app.open_wifi();
    app.tap("Neuer Router");
    app.type("example-wrong");
    app.tap("Verbinden");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Falsches Passwort");
    app.assert_untouched();
    app.restart();  // even without going back
    ASSERT_SHOWS(app, "Mittwoch");
    app.assert_untouched();
}

static void test_a_lost_router_leads_to_the_setup_while_the_dates_stay() {
    Finished app;
    app.platform.set_networks({});
    app.pass_seconds(5 * kMinute);
    ASSERT_SHOWS_NOT(app, "WLAN getrennt");  // it may just be restarting
    app.lose_router();
    ASSERT_SHOWS(app, "WLAN getrennt");
    ASSERT_SHOWS(app, "Mittwoch");
    ASSERT_SHOWS(app, "Mi 13. Jan");
    app.save("wifi-lost-de");
    app.pass_hours(24);
    ASSERT_SHOWS(app, "WLAN getrennt");
    ASSERT_SHOWS(app, "Mittwoch");

    app.tap("WLAN getrennt");
    app.run_for(2000);
    app.tap("Neuer Router");
    app.type("example-new");
    app.tap("Verbinden");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Mittwoch");
    ASSERT_SHOWS(app, "Mi 20. Jan");
    ASSERT_SHOWS_NOT(app, "WLAN getrennt");
}

static void test_the_notice_goes_when_the_router_is_back() {
    Finished app;
    app.lose_router();
    ASSERT_SHOWS(app, "WLAN getrennt");
    app.platform.set_networks({{"Müllers Funknetz", "example-pass", -48}});
    app.run_for(1000);
    ASSERT_SHOWS_NOT(app, "WLAN getrennt");
    ASSERT_SHOWS(app, "Mi 20. Jan");
}

static void test_the_notice_fits_with_every_other_one() {
    const std::string one = response({{"paper", {"2027-01-06"}}});
    const std::string none = response({{"paper", {"2027-01-02"}}});
    for (const std::string language : {"de", "en"}) {
        for (const auto& [name, dates] : {std::pair{"many", bremen()}, {"one", one}, {"none", none}}) {
            for (const bool time_known : {true, false}) {
                Finished app(dates, language,
                             time_known ? std::optional(utc(2027, 1, 4, 11, 0)) : std::nullopt);
                app.platform.store("today", "2027-01-04");
                app.platform.store("fetch", "0 1 1 0");  // long ago
                app.restart();
                app.lose_router();
                TEST_ASSERT_TRUE(app.shows(language == "de" ? "WLAN getrennt" : "Wi-Fi disconnected"));
                app.save(std::string("notices-") + name + (time_known ? "-" : "-no-time-") + language);
            }
        }
    }
}

static void test_a_reminder_stays_undisturbed_without_the_router() {
    Finished app(bremen(), "de", utc(2027, 1, 5, 15, 0));
    app.lose_router();
    ASSERT_SHOWS(app, "Heute rausstellen");
    app.tap("Abholung erledigt");
    ASSERT_SHOWS(app, "WLAN getrennt");
    ASSERT_SHOWS(app, "Erledigt");
}

static Color brightest(AppDriver& app) {
    Color most{0, 0, 0};
    for (int i = 0; i < 140; ++i) {
        app.run_for(50);
        const Color now = app.platform.led();
        most = {std::max(most.red, now.red), std::max(most.green, now.green),
                std::max(most.blue, now.blue)};
    }
    return most;
}

static void test_the_led_follows_the_reminder_behind_settings_and_wifi() {
    const auto open_settings = [](Finished& app) { app.tap(kFreeSpot); };
    const auto open_wifi = [](Finished& app) { app.open_wifi(); };
    const auto open_phone = [](Finished& app) {
        app.open_wifi();
        app.tap("Per Handy einrichten");
    };
    const std::pair<const char*, std::function<void(Finished&)>> kScreens[] = {
        {"Einstellungen", open_settings}, {"WLAN wählen", open_wifi}, {nullptr, open_phone}};
    for (const auto& [title, open] : kScreens) {
        Finished app(bremen(), "de", utc(2027, 1, 5, 13, 59, 30));  // it begins at 15:00 in Bremen
        open(app);
        const auto assert_open = [&, name = title] {
            TEST_ASSERT_TRUE(name ? app.shows(name) : app.platform.hotspot().has_value());
            ASSERT_SHOWS_NOT(app, "Heute rausstellen");
        };
        TEST_ASSERT_EQUAL(0, brightest(app).blue);
        app.run_for(25 * 1000);
        TEST_ASSERT_GREATER_THAN(100, brightest(app).blue);
        assert_open();

        app.set_time(utc(2027, 1, 6, 10, 59, 40));  // and ends at 12:00 the day after
        TEST_ASSERT_GREATER_THAN(100, brightest(app).blue);
        app.run_for(15 * 1000);
        const Color after = brightest(app);
        TEST_ASSERT_EQUAL(0, after.red + after.green + after.blue);
        assert_open();
    }
}

static void test_the_reset_erases_everything_and_starts_from_the_beginning() {
    Finished app;
    app.open_reset();
    ASSERT_SHOWS(app, "Alles entfernen");
    app.press(kHold);
    app.run_for(2900);
    ASSERT_SHOWS(app, kHold);
    app.run_for(200);
    ASSERT_SHOWS(app, kLetGo);
    app.run_for(2000);
    app.assert_untouched();  // only letting go decides
    app.platform.release();
    app.run_for(300);

    ASSERT_SHOWS(app, "Deutsch");
    ASSERT_SHOWS(app, "English");
    TEST_ASSERT_TRUE(app.platform.wifi_ssid().empty());
    for (const char* key : {"address", "api_key", "settings", "response", "fetch", "done", "today",
                            "language", "hotspot"}) {
        TEST_ASSERT_TRUE_MESSAGE(app.stored(key).empty(), key);
    }
    app.tap("Deutsch");
    ASSERT_SHOWS(app, "WLAN wählen");
}

static void test_no_number_of_taps_resets_anything() {
    Finished app;
    app.open_reset();
    const lv_point_t button = *locate(kHold);
    for (int i = 0; i < 20; ++i) app.tap(Point{button.x, button.y});
    ASSERT_SHOWS(app, "Alles entfernen");
    app.hold(kHold, 2500);
    app.hold(kHold, 2500);
    ASSERT_SHOWS(app, "Alles entfernen");
    app.assert_untouched();
}

static void test_sliding_off_the_button_or_cancelling_keeps_everything() {
    Finished app;
    app.open_reset();
    const lv_point_t button = *locate(kHold);
    app.platform.press({button.x, button.y});
    app.run_for(1500);
    app.platform.press({button.x, 60});
    app.run_for(5000);
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Alles entfernen");
    app.tap(kFreeSpot);  // must not count for the main screen behind it
    app.tap("Abbrechen");
    ASSERT_SHOWS(app, "Einstellungen");
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Mittwoch");
    app.assert_untouched();
}

static void test_sliding_off_at_the_last_moment_keeps_everything() {
    Finished app;
    app.open_reset();
    const Point button = app.press(kHold);
    app.run_for(3500);
    ASSERT_SHOWS(app, kLetGo);
    app.platform.press({button.x, 60});
    app.run_for(100);
    ASSERT_SHOWS(app, kHold);
    app.platform.press(button);  // back again, which starts anew
    app.run_for(1000);
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Alles entfernen");
    app.assert_untouched();
}

static void test_time_in_which_nobody_looked_at_the_finger_does_not_count() {
    Finished app;
    app.open_reset();
    const Point button = app.press(kHold);
    app.run_for(1000);
    app.stall(5000);  // the finger leaves in the meantime
    app.platform.release();
    app.run_for(300);
    app.assert_untouched();
    ASSERT_SHOWS(app, "Alles entfernen");

    app.platform.press(button);
    app.run_for(1000);
    app.stall(5000);  // it leaves and comes back
    app.run_for(1000);
    app.platform.release();
    app.run_for(300);
    app.assert_untouched();

    app.platform.press(button);
    app.run_for(3500);
    ASSERT_SHOWS(app, kLetGo);
    app.stall(5000);  // nobody knows where it left
    app.platform.release();
    app.run_for(300);
    app.assert_untouched();
    ASSERT_SHOWS(app, kHold);

    app.hold(kHold, 3300);
    ASSERT_SHOWS(app, "Deutsch");
}

static void test_a_touch_chip_that_does_not_answer_confirms_nothing() {
    Finished app;
    app.open_reset();
    // The app goes on looking all the time.
    for (const int held_ms : {300, 2000, 3500}) {
        for (const int silent_ms : {50, 5000, 11000}) {
            app.press(kHold);
            app.run_for(held_ms);
            app.platform.lose_touch_chip();
            app.run_for(silent_ms);
            ASSERT_SHOWS(app, kHold);
            app.platform.release();
            app.run_for(300);
            app.assert_untouched();
            ASSERT_SHOWS(app, "Alles entfernen");
        }
    }
    // It answers again, and the finger is still there: the three seconds begin anew.
    const Point button = app.press(kHold);
    app.run_for(2500);
    app.platform.lose_touch_chip();
    app.run_for(50);
    app.platform.press(button);
    app.run_for(2500);
    ASSERT_SHOWS(app, kHold);
    app.run_for(1000);
    ASSERT_SHOWS(app, kLetGo);
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Deutsch");
}

static void test_a_tap_survives_single_failed_looks() {
    Finished app;
    app.open_reset();
    const Point cancel = app.press("Abbrechen");
    for (int i = 0; i < 4; ++i) {
        app.platform.press(cancel);
        app.run_for(20);
        app.platform.lose_touch_chip();
        app.run_for(20);
        ASSERT_SHOWS(app, "Alles entfernen");  // not lifted yet
    }
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Einstellungen");
}

static void test_a_tap_counts_although_the_search_ends_meanwhile() {
    Finished app;
    app.tap(kFreeSpot);
    app.tap("WLAN ändern");
    const auto searching = [&] { return !app.shows("Müllers Funknetz"); };
    int search_ms = 0;
    for (; searching() && search_ms < 10000; search_ms += 20) app.run_for(20);
    TEST_ASSERT_GREATER_THAN(100, search_ms);
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Mittwoch");

    app.run_for(1000);
    app.tap(kFreeSpot);
    app.tap("WLAN ändern");
    app.run_for(search_ms - 60);
    TEST_ASSERT_TRUE(searching());
    app.press(kIconBack);
    app.run_for(200);
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Mittwoch");
}

static void test_a_finger_that_never_lifts_erases_nothing() {
    Finished app;
    app.open_reset();
    app.press(kHold);
    app.pass_seconds(10 * kMinute);
    app.assert_untouched();
    // The touch chip has recovered. That was no decision either.
    app.platform.release();
    app.run_for(300);
    app.assert_untouched();
    ASSERT_SHOWS(app, kHold);
    app.hold(kHold, 3300);
    ASSERT_SHOWS(app, "Deutsch");
}

static void test_a_finger_already_there_at_the_start_means_no_button() {
    AppDriver app(utc(2027, 1, 4, 11, 0), "", "");
    app.press("English");
    app.restart();
    app.run_for(2000);
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Deutsch");
    ASSERT_SHOWS(app, "English");
    app.tap("English");
    ASSERT_SHOWS_NOT(app, "Deutsch");
}

static void test_the_first_dates_wait_until_the_settings_close() {
    for (const bool clock_comes_late : {false, true}) {
        Finished app("", "de", clock_comes_late ? std::nullopt : std::optional(utc(2027, 1, 4, 11, 0)));
        app.tap("Einstellungen");
        app.tap("Auf Werkseinstellungen zurücksetzen");
        app.platform.set_server([](const HttpRequest&) { return PcPlatform::Answer{{200}, bremen()}; });
        app.press(kHold);
        app.run_for(1500);
        app.platform.set_utc_time(utc(2027, 1, 4, 13, 0));
        app.run_for(1000);
        app.platform.release();
        app.run_for(3000);
        TEST_ASSERT_FALSE(app.stored("response").empty());  // there, but not in the way
        ASSERT_SHOWS(app, "Alles entfernen");
        app.tap("Abbrechen");
        ASSERT_SHOWS(app, "Einstellungen");
        app.tap(kIconBack);
        ASSERT_SHOWS(app, "Mittwoch");
    }
}

static void test_the_first_dates_remind_behind_any_page() {
    // Where to go from "Gleich fertig", what is there then, and how long it stays untouched.
    struct Page {
        std::vector<const char*> taps;
        const char* title;
        int idle_minutes;
    };
    for (const Page& page : {Page{{"Einstellungen"}, "Einstellungen", 2},
                             Page{{"Einstellungen", "WLAN ändern"}, "WLAN wählen", 5},
                             Page{{"WLAN ändern"}, "WLAN wählen", 5},
                             Page{{"Adresse ändern"}, "Zum Ändern antippen", 5}}) {
        Finished app("", "de", utc(2027, 1, 5, 13, 0));
        app.run_for(1500);  // the first request fails
        app.platform.set_server([](const HttpRequest&) { return PcPlatform::Answer{{200}, bremen()}; });
        app.platform.set_answer_time(8000);
        app.set_time(utc(2027, 1, 5, 15, 0));  // the next request, and the reminder has begun
        for (const char* text : page.taps) app.tap(text);
        ASSERT_SHOWS(app, page.title);
        TEST_ASSERT_EQUAL(0, app.platform.led().blue);
        app.run_for(8000);
        TEST_ASSERT_GREATER_THAN(100, brightest(app).blue);
        ASSERT_SHOWS(app, page.title);
        app.pass_seconds(page.idle_minutes * kMinute);
        ASSERT_SHOWS(app, "Heute rausstellen");
    }
}

static void test_pages_opened_without_dates_close_by_themselves_too() {
    for (const char* button : {"Einstellungen", "WLAN ändern", "Adresse ändern"}) {
        Finished app("");
        app.tap(button);
        ASSERT_SHOWS_NOT(app, "Gleich fertig");
        app.pass_seconds(6 * kMinute);
        ASSERT_SHOWS(app, "Gleich fertig");
    }
}

static void test_says_when_the_memory_refuses_the_reset() {
    Finished app;
    app.open_reset();
    app.platform.set_storage_broken(true);
    app.hold(kHold, 3300);
    ASSERT_SHOWS(app, "Hat nicht geklappt");
    app.save("reset-failed-de");
    app.assert_untouched();
    app.platform.set_storage_broken(false);
    app.tap("Nochmal");
    app.hold(kHold, 3300);
    ASSERT_SHOWS(app, "Deutsch");
}

static void test_a_device_without_dates_can_be_reset_too() {
    Finished app("");
    ASSERT_SHOWS(app, "Gleich fertig");
    app.save("no-dates-de");
    app.tap("Einstellungen");
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Gleich fertig");
    app.tap("Einstellungen");
    app.tap("WLAN ändern");
    ASSERT_SHOWS(app, "WLAN wählen");
    app.tap(kIconBack);
    app.tap("Einstellungen");
    app.tap("Auf Werkseinstellungen zurücksetzen");
    app.hold(kHold, 3300);
    ASSERT_SHOWS(app, "Deutsch");
}

static void test_every_page_of_the_settings_fits() {
    for (const std::string language : {"de", "en"}) {
        const bool german = language == "de";
        Finished app(bremen(), language);
        app.tap(kFreeSpot);
        app.save("list-" + language);
        app.tap(german ? "Auf Werkseinstellungen zurücksetzen" : "Reset to factory settings");
        app.save("reset-" + language);
        const lv_point_t button = *locate(german ? kHold : "Hold for 3 seconds to erase");
        app.platform.press({button.x, button.y});
        app.run_for(1500);
        app.save("reset-held-" + language);
        app.run_for(2000);
        app.save("reset-let-go-" + language);
        app.platform.press({button.x, 60});
        app.run_for(100);
        app.platform.release();
        app.run_for(300);
        app.platform.set_storage_broken(true);
        app.hold(german ? kHold : "Hold for 3 seconds to erase", 3300);
        app.save("reset-failed-" + language);
    }
    Finished app;
    app.platform.store_wifi("Gemeinschaftsnetz-Testhaus-EG-22");
    app.tap(kFreeSpot);
    app.save("long-name");
}

void run_wifi_and_reset_tests() {
    RUN_TEST(test_a_tap_on_a_free_spot_opens_the_settings);
    RUN_TEST(test_forgotten_settings_give_way_to_the_dates);
    RUN_TEST(test_a_new_network_keeps_everything_else);
    RUN_TEST(test_the_notice_leads_to_the_networks_while_the_hotspot_is_still_open);
    RUN_TEST(test_a_password_is_only_wrong_if_the_router_never_let_the_board_in);
    RUN_TEST(test_the_phone_can_change_the_network_and_the_language);
    RUN_TEST(test_a_page_left_open_on_a_phone_does_not_stop_the_daily_request);
    RUN_TEST(test_going_back_or_failing_keeps_the_old_network);
    RUN_TEST(test_a_lost_router_leads_to_the_setup_while_the_dates_stay);
    RUN_TEST(test_the_notice_goes_when_the_router_is_back);
    RUN_TEST(test_the_notice_fits_with_every_other_one);
    RUN_TEST(test_a_reminder_stays_undisturbed_without_the_router);
    RUN_TEST(test_the_led_follows_the_reminder_behind_settings_and_wifi);
    RUN_TEST(test_the_reset_erases_everything_and_starts_from_the_beginning);
    RUN_TEST(test_no_number_of_taps_resets_anything);
    RUN_TEST(test_sliding_off_the_button_or_cancelling_keeps_everything);
    RUN_TEST(test_sliding_off_at_the_last_moment_keeps_everything);
    RUN_TEST(test_time_in_which_nobody_looked_at_the_finger_does_not_count);
    RUN_TEST(test_a_touch_chip_that_does_not_answer_confirms_nothing);
    RUN_TEST(test_a_tap_survives_single_failed_looks);
    RUN_TEST(test_a_tap_counts_although_the_search_ends_meanwhile);
    RUN_TEST(test_a_finger_that_never_lifts_erases_nothing);
    RUN_TEST(test_the_first_dates_remind_behind_any_page);
    RUN_TEST(test_pages_opened_without_dates_close_by_themselves_too);
    RUN_TEST(test_a_finger_already_there_at_the_start_means_no_button);
    RUN_TEST(test_the_first_dates_wait_until_the_settings_close);
    RUN_TEST(test_says_when_the_memory_refuses_the_reset);
    RUN_TEST(test_a_device_without_dates_can_be_reset_too);
    RUN_TEST(test_every_page_of_the_settings_fits);
}
