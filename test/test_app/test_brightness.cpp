// Brightness of the display, night mode and the picture upside down.

#include "../support/app_driver.h"
#include "../support/home.h"
#include "../support/responses.h"

#include <cmath>
#include <functional>

using namespace tonnenticker;

namespace {

constexpr int kDaylight = 0;
constexpr int kDark = 4000;

// Paper on Wednesday 6 January 2027. All local times are one hour ahead of UTC.
std::string paper() { return response({{"paper", {"2027-01-06", "2027-01-20"}}}); }

Settings with_night() {
    Settings settings;
    settings.night_mode = 1;
    return settings;
}

bool is_off(const Color& color) { return color.red + color.green + color.blue == 0; }

// The light behind the display and the LED during some seconds
struct Seen {
    int least = 255;
    int most = 0;
    int changes = 0;
    int longest_step = 0;
    bool led = false;
};
Seen watch(AppDriver& app, int seconds, const std::function<int()>& light = nullptr) {
    Seen seen;
    int last = app.platform.backlight();
    for (int i = 0; i < seconds * 50; ++i) {
        if (light) app.platform.set_light(light());
        app.run_for(20);
        const int now = app.platform.backlight();
        seen.least = std::min(seen.least, now);
        seen.most = std::max(seen.most, now);
        seen.changes += now != last;
        seen.longest_step = std::max(seen.longest_step, std::abs(now - last));
        seen.led = seen.led || !is_off(app.platform.led());
        last = now;
    }
    return seen;
}

// 21:59:30 on the evening before the collection
const std::time_t kEvening = utc(2027, 1, 5, 20, 59, 30);
const std::time_t kNight = utc(2027, 1, 5, 22, 0);

}  // namespace

static void test_the_brightness_follows_the_light_slowly() {
    AppDriver app(utc(2027, 1, 4, 11, 0), paper());
    TEST_ASSERT_EQUAL(255, app.platform.backlight());  // 0 is daylight, not a broken sensor

    app.platform.set_light(kDark);
    const Seen dimming = watch(app, 15);
    TEST_ASSERT_EQUAL(32, app.platform.backlight());
    TEST_ASSERT_LESS_OR_EQUAL(3, dimming.longest_step);
    TEST_ASSERT_GREATER_THAN(150, dimming.changes);

    app.platform.set_light(400);
    watch(app, 15);
    TEST_ASSERT_INT_WITHIN(40, 150, app.platform.backlight());

    app.platform.set_light(kDaylight);
    watch(app, 15);
    TEST_ASSERT_EQUAL(255, app.platform.backlight());
    for (const int lit_room : {50, 90}) {
        app.platform.set_light(lit_room);
        TEST_ASSERT_EQUAL(255, watch(app, 10).least);
    }
}

static void test_it_gets_all_the_way_to_both_ends() {
    const struct { int from, to, level; } kCases[] = {{120, kDaylight, 255}, {1400, kDark, 32}};
    for (const auto& test : kCases) {
        AppDriver app(utc(2027, 1, 4, 11, 0), paper());
        app.platform.set_light(test.from);
        app.restart();
        TEST_ASSERT_NOT_EQUAL(test.level, app.platform.backlight());
        app.platform.set_light(test.to);
        watch(app, 15);
        TEST_ASSERT_EQUAL(test.level, app.platform.backlight());
        AppDriver::clean_up();
    }
}

static void test_it_starts_with_the_right_brightness() {
    AppDriver app(utc(2027, 1, 4, 11, 0), paper());
    app.platform.set_light(kDark);
    app.restart();
    TEST_ASSERT_EQUAL(32, app.platform.backlight());
}

static void test_nothing_flickers() {
    AppDriver app(utc(2027, 1, 4, 11, 0), paper());
    app.platform.set_light(500);
    app.restart();
    const int level = app.platform.backlight();
    // Noise
    int number = 0;
    TEST_ASSERT_EQUAL(0, watch(app, 30, [&] { return 460 + (number = (number * 7 + 3) % 80); }).changes);
    // Shadows and lamps for a moment, and the pulse of an LED in a dark room
    for (const int other : {kDark, 100}) {
        number = 0;
        TEST_ASSERT_EQUAL(0, watch(app, 30, [&] { return number++ % 150 < 75 ? other : 500; }).changes);
    }
    // A single reading after the device has been busy for long
    app.platform.set_light(kDark);
    app.stall(5000);
    app.run_for(100);
    app.platform.set_light(500);
    TEST_ASSERT_EQUAL(0, watch(app, 10).changes);
    TEST_ASSERT_EQUAL(level, app.platform.backlight());
}

// The display shines on its own sensor, which matters most in the dark. The numbers fit what the board
// has measured in a dim room, 390 at full brightness and 790 at the dimmest, and 70 in a lit one. The
// light in the room counts like the level of the backlight.
int sensor_reading(float room, int backlight) {
    const float light = std::max(room + backlight, 0.1f);
    const float resistance = 0.16f * std::pow(369 / light, 0.7f);  // of a photoresistor, relative
    const float millivolts = 3300 * resistance / (1 + resistance);
    return std::clamp(static_cast<int>((millivolts - 142) / 0.8f), 0, 4095);
}

static void test_the_own_light_does_not_drive_the_brightness() {
    TEST_ASSERT_INT_WITHIN(20, 390, sensor_reading(114, 255));
    TEST_ASSERT_INT_WITHIN(20, 790, sensor_reading(114, 32));
    TEST_ASSERT_INT_WITHIN(20, 70, sensor_reading(1111, 255));
    int last = 0;
    for (const float room : {0.0f, 10.0f, 50.0f, 114.0f, 300.0f, 600.0f, 1111.0f}) {
        int settled[2];
        for (const int start : {kDaylight, kDark}) {
            AppDriver app(utc(2027, 1, 4, 11, 0), paper());
            app.platform.set_light(start);
            app.restart();
            const auto sensor = [&] { return sensor_reading(room, app.platform.backlight()); };
            watch(app, 60, sensor);
            settled[start == kDark] = app.platform.backlight();
            TEST_ASSERT_EQUAL(0, watch(app, 30, sensor).changes);
            AppDriver::clean_up();
        }
        // The way there leaves a small difference, but the light does not hold itself up.
        TEST_ASSERT_INT_WITHIN(std::max(settled[0], settled[1]) / 3, settled[0], settled[1]);
        TEST_ASSERT_GREATER_OR_EQUAL(last, settled[0]);
        last = settled[0];
        if (room == 0) TEST_ASSERT_LESS_THAN(40, settled[0]);
    }
    TEST_ASSERT_EQUAL(255, last);
}

static void test_the_pulsing_led_does_not_hide_the_light_in_the_room() {
    const std::string all = response({{"paper", {"2027-01-06"}}, {"bio", {"2027-01-06"}},
                                      {"residualWaste", {"2027-01-06"}},
                                      {"reusableMaterials", {"2027-01-06"}}});
    for (const std::string& dates : {paper(), all}) {
        for (const int led_brightness : {5, 30, 100}) {
            Settings settings;
            settings.led_brightness = led_brightness;
            AppDriver app(utc(2027, 1, 5, 17, 0), dates, "de", settings);
            ASSERT_SHOWS(app, "Heute rausstellen");
            float room = 1111;
            // White at full brightness, 765 in all, took the sensor from 578 to 260.
            const auto sensor = [&] {
                const Color led = app.platform.led();
                return sensor_reading(room + 0.5f * (led.red + led.green + led.blue),
                                      app.platform.backlight());
            };
            TEST_ASSERT_INT_WITHIN(30, 578, sensor_reading(114, 128));
            TEST_ASSERT_INT_WITHIN(40, 260, sensor_reading(114 + 0.5f * 765, 85));
            TEST_ASSERT_EQUAL(255, watch(app, 20, sensor).least);
            int bright = 255;
            for (const float next : {114.0f, 5.0f}) {  // darker and darker
                room = next;
                watch(app, 60, sensor);
                TEST_ASSERT_LESS_THAN(bright - 20, app.platform.backlight());
                bright = app.platform.backlight();
                const Seen seen = watch(app, 40, sensor);
                TEST_ASSERT_EQUAL(0, seen.changes);
                TEST_ASSERT_TRUE(seen.led);
            }
            for (const float next : {114.0f, 1111.0f}) {
                room = next;
                watch(app, 40, sensor);
                TEST_ASSERT_GREATER_THAN(bright + 10, app.platform.backlight());
                bright = app.platform.backlight();
                TEST_ASSERT_EQUAL(0, watch(app, 40, sensor).changes);
            }
            TEST_ASSERT_EQUAL(255, bright);
            AppDriver::clean_up();
        }
    }
}

static void test_a_fixed_brightness_ignores_the_light() {
    Settings settings;
    settings.auto_brightness = 0;
    settings.brightness = 40;
    AppDriver app(utc(2027, 1, 4, 11, 0), paper(), "de", settings);
    for (const int light : {kDaylight, kDark, 300}) {
        app.platform.set_light(light);
        const Seen seen = watch(app, 12);
        TEST_ASSERT_EQUAL(102, seen.least);
        TEST_ASSERT_EQUAL(102, seen.most);
    }
}

static void test_brightness_writes_nothing_to_the_flash() {
    AppDriver app(kNight, paper(), "de", with_night());
    app.run_for(1000);
    app.platform.cut_power_after(0);
    const int writes = app.platform.writes();
    for (const int light : {kDark, kDaylight, 300}) {
        app.platform.set_light(light);
        app.tap(kFreeSpot);
        app.pass_seconds(45);
    }
    TEST_ASSERT_EQUAL(writes, app.platform.writes());
}

static void test_without_night_mode_the_night_is_like_the_day() {
    AppDriver app(kEvening, paper());
    app.pass_seconds(120);
    const Seen seen = watch(app, 8);
    TEST_ASSERT_EQUAL(255, seen.least);
    TEST_ASSERT_TRUE(seen.led);
}

static void test_at_night_display_and_led_are_dark_during_the_reminder() {
    AppDriver app(kEvening, paper(), "de", with_night());
    ASSERT_SHOWS(app, "Heute rausstellen");
    const Seen before = watch(app, 28);
    TEST_ASSERT_EQUAL(255, before.least);
    TEST_ASSERT_TRUE(before.led);
    app.pass_seconds(10);
    const Seen night = watch(app, 8);
    TEST_ASSERT_EQUAL(0, night.most);
    TEST_ASSERT_FALSE(night.led);

    app.set_time(utc(2027, 1, 6, 4, 59, 50));  // 5:59:50
    TEST_ASSERT_EQUAL(0, watch(app, 8).most);
    app.pass_seconds(5);
    const Seen morning = watch(app, 8);
    TEST_ASSERT_EQUAL(255, morning.least);
    TEST_ASSERT_TRUE(morning.led);
    ASSERT_SHOWS(app, "Heute rausstellen");
}

static void test_the_night_can_have_any_times() {
    struct {
        int start, end;
        int hour, minute;  // local time
        bool dark;
    } const kCases[] = {
        {22 * 60, 6 * 60, 21, 59, false}, {22 * 60, 6 * 60, 22, 0, true}, {22 * 60, 6 * 60, 0, 0, true},
        {22 * 60, 6 * 60, 5, 59, true},   {22 * 60, 6 * 60, 6, 0, false}, {60, 5 * 60, 0, 59, false},
        {60, 5 * 60, 1, 0, true},         {60, 5 * 60, 4, 59, true},      {60, 5 * 60, 5, 0, false},
        {60, 5 * 60, 23, 0, false},       {8 * 60, 8 * 60, 8, 0, false},  {8 * 60, 8 * 60, 7, 59, false},
        {22 * 60, 0, 23, 59, true},       {22 * 60, 0, 0, 0, false},      {0, 6 * 60, 0, 0, true},
    };
    for (const auto& test : kCases) {
        Settings settings = with_night();
        settings.night_start = test.start;
        settings.night_end = test.end;
        AppDriver app(utc(2027, 1, 4, test.hour - 1, test.minute), paper(), "de", settings);
        app.platform.set_utc_time(std::nullopt);
        app.pass_seconds(40);  // so that the start is over
        app.set_time(utc(2027, 1, 4, test.hour - 1, test.minute));
        app.run_for(1000);
        const std::string name = std::to_string(test.hour) + ":" + std::to_string(test.minute);
        TEST_ASSERT_EQUAL_MESSAGE(test.dark ? 0 : 255, app.platform.backlight(), name.c_str());
        AppDriver::clean_up();
    }
}

static void test_the_night_keeps_to_the_clock_when_it_changes() {
    AppDriver app(std::nullopt, paper(), "de", with_night());
    app.pass_seconds(40);
    const auto dark_at = [&](std::time_t time) {
        app.set_time(time);
        app.run_for(1000);
        return app.platform.backlight() == 0;
    };
    // 28 March 2027: 6:00 is one hour earlier than the day before. 31 October: one hour later.
    TEST_ASSERT_TRUE(dark_at(utc(2027, 3, 28, 3, 59)));
    TEST_ASSERT_FALSE(dark_at(utc(2027, 3, 28, 4, 0)));
    TEST_ASSERT_TRUE(dark_at(utc(2027, 10, 31, 4, 59)));
    TEST_ASSERT_FALSE(dark_at(utc(2027, 10, 31, 5, 0)));
    // Nobody knows whether it is night.
    TEST_ASSERT_TRUE(dark_at(kNight));
    app.set_time(std::nullopt);
    TEST_ASSERT_EQUAL(255, watch(app, 2).most);
}

static void test_after_a_start_at_night_it_soon_gets_dark() {
    AppDriver app(std::nullopt, paper(), "de", with_night());
    app.set_time(kNight);
    TEST_ASSERT_EQUAL(255, app.platform.backlight());
    app.pass_seconds(35);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
}

// In the dark, with the button for "done" where the finger goes
struct Sleeping : AppDriver {
    explicit Sleeping(const std::string& dates = paper())
        : AppDriver(kNight, dates, "de", with_night()) {
        pass_seconds(40);
        TEST_ASSERT_EQUAL(0, platform.backlight());
    }
    static constexpr Point kDone{160, 200};
};

static void test_a_tap_wakes_the_display_and_does_nothing_else() {
    for (const Point point : {Sleeping::kDone, kFreeSpot}) {
        for (const uint32_t hold_ms : {40, 100, 5000}) {
            Sleeping app;
            app.platform.press(point);
            app.run_for(hold_ms);
            app.platform.release();
            app.run_for(700);
            TEST_ASSERT_EQUAL(255, app.platform.backlight());
            TEST_ASSERT_TRUE(is_off(app.platform.led()));
            ASSERT_SHOWS(app, "Abholung erledigt");
            app.pass_seconds(25);
            TEST_ASSERT_EQUAL(255, app.platform.backlight());
            app.pass_seconds(6);
            TEST_ASSERT_EQUAL(0, app.platform.backlight());
            AppDriver::clean_up();
        }
    }
}

static void test_waking_twice_or_with_a_bouncing_finger_does_nothing_else() {
    Sleeping app;
    for (int i = 0; i < 4; ++i) {
        app.platform.press(Sleeping::kDone);
        app.run_for(60);
        app.platform.lose_touch_chip();
        app.run_for(60);
        app.platform.release();
        app.run_for(200);
    }
    app.run_for(600);
    ASSERT_SHOWS(app, "Abholung erledigt");
    // From now on it is a display like any other, and every touch keeps it on.
    app.pass_seconds(20);
    app.tap("Abholung erledigt");
    ASSERT_SHOWS(app, "Erledigt");
    app.pass_seconds(20);
    TEST_ASSERT_EQUAL(255, app.platform.backlight());
    app.pass_seconds(12);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
}

static void test_only_a_seen_release_ends_the_waking_touch() {
    for (const int silent_s : {1, 19, 21, 90}) {
        Sleeping app;
        app.platform.press(Sleeping::kDone);
        app.run_for(100);
        app.platform.lose_touch_chip();
        app.pass_seconds(silent_s);
        // It answers again, and the same finger is still there.
        app.platform.press(Sleeping::kDone);
        app.run_for(600);
        TEST_ASSERT_EQUAL(255, app.platform.backlight());
        app.platform.release();
        app.run_for(700);
        ASSERT_SHOWS(app, "Abholung erledigt");
        app.tap("Abholung erledigt");
        ASSERT_SHOWS(app, "Erledigt");
        AppDriver::clean_up();
    }
}

static void test_a_single_look_is_no_touch() {
    // Not on a button, and not in the dark either
    Home app("de", kEvening, with_night());
    app.run_for(1000);
    const auto ghost = [&](Point point) {  // until the app has looked once
        const int looks = app.platform.looks_at_touch();
        app.platform.press(point);
        while (app.platform.looks_at_touch() == looks) app.run_for(5);
    };
    for (int i = 0; i < 5; ++i) {
        ghost({160, 200});
        app.platform.release();
        app.run_for(100);
    }
    // Here and there
    for (const Point point : {Point{160, 200}, Point{20, 30}, Point{160, 200}, Point{300, 100}}) ghost(point);
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Abholung erledigt");
    // Two looks are enough, also with one in between that has failed.
    ghost({160, 200});
    app.platform.lose_touch_chip();
    app.run_for(20);
    ghost({165, 205});
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Erledigt");

    app.set_time(kNight);
    app.pass_seconds(40);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
    ghost({160, 200});
    app.platform.release();
    TEST_ASSERT_EQUAL(0, watch(app, 2).most);
}

static void test_after_a_silent_touch_chip_every_tap_counts_again() {
    for (const bool touched : {false, true}) {
        Home app("de", kEvening);
        app.run_for(1000);
        if (touched) app.platform.press({160, 200});
        app.run_for(100);
        app.platform.lose_touch_chip();
        app.pass_seconds(60);
        // Nobody knows whether the finger has left the button, so that is no tap.
        ASSERT_SHOWS(app, "Abholung erledigt");
        app.platform.press({160, 200});
        app.run_for(100);
        app.platform.release();
        app.run_for(700);
        if (touched) {
            ASSERT_SHOWS(app, "Abholung erledigt");
            app.tap("Abholung erledigt");
        }
        ASSERT_SHOWS(app, "Erledigt");
        AppDriver::clean_up();
    }
}

static void test_a_finger_that_stays_until_morning_presses_nothing() {
    Sleeping app;
    app.set_time(utc(2027, 1, 6, 4, 59, 58));
    app.platform.press(Sleeping::kDone);
    app.pass_seconds(5);
    app.platform.release();
    app.run_for(1000);
    ASSERT_SHOWS(app, "Abholung erledigt");
}

static void test_a_long_hold_in_the_dark_never_resets_the_device() {
    AppDriver app(kEvening, paper(), "de", with_night());
    app.tap(kFreeSpot);
    app.tap("Auf Werkseinstellungen zurücksetzen");
    const Point button = app.press("Zum Löschen drei Sekunden halten");
    app.platform.release();
    app.run_for(100);
    app.pass_seconds(100);  // it is night by now, but somebody is thinking about that question
    TEST_ASSERT_EQUAL(255, app.platform.backlight());
    app.pass_seconds(25);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
    app.press(button);
    app.pass_seconds(4);
    app.platform.release();
    app.run_for(1000);
    ASSERT_SHOWS(app, "Heute rausstellen");
    ASSERT_SHOWS(app, "Abholung erledigt");
}

static void test_the_settings_and_the_setup_stay_on_at_night() {
    Home app("de", kNight, with_night());
    app.pass_seconds(40);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
    app.tap(kFreeSpot);
    app.run_for(600);
    app.tap(kFreeSpot);
    TEST_ASSERT_EQUAL(6, app.pin().size());
    app.pass_seconds(100);  // to type the PIN somewhere else
    TEST_ASSERT_EQUAL(255, app.platform.backlight());
    app.tap("WLAN ändern");
    app.pass_seconds(4 * 60);  // to look for the password
    TEST_ASSERT_EQUAL(255, app.platform.backlight());
    app.pass_seconds(90);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
}

static void test_a_phone_in_the_hotspot_keeps_the_display_on() {
    Home app("de", kNight, with_night());
    app.tap(kFreeSpot);
    app.tap("WLAN ändern");
    app.run_for(2000);
    app.tap("Per Handy einrichten");
    for (int minute = 0; minute < 12; ++minute) {
        app.pass_seconds(60);
        WebRequest request{"POST", "/connect", kHotspotAddress, std::string("http://") + kHotspotAddress,
                           "application/json", "{\"ssid\":\"Weg\",\"password\":\"example-pass\"}"};
        app.platform.send_web(request);
        app.run_for(10);
        TEST_ASSERT_EQUAL(255, app.platform.backlight());
    }
    app.pass_seconds(12 * 60);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
}

static void test_a_browser_keeps_the_display_on_but_does_not_wake_it() {
    Home app("de", kNight, with_night());
    app.log_in();
    for (int i = 0; i < 4; ++i) {
        app.pass_seconds(25);
        TEST_ASSERT_EQUAL(255, app.platform.backlight());
        app.post("/settings", "{\"led_brightness\":\"50\"}");
    }
    app.pass_seconds(35);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
    app.post("/settings", "{\"led_brightness\":\"60\"}");
    app.run_for(2000);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
}

static void test_the_browser_changes_all_of_it_at_once() {
    Home app;
    app.log_in();
    assert_contains(app.get("/settings"),
                    "\"auto_brightness\":true,\"brightness\":80,\"rotated\":false,"
                    "\"night_mode\":false,\"night_start\":\"22:00\",\"night_end\":\"06:00\"");
    app.post("/settings", "{\"auto_brightness\":\"0\",\"brightness\":\"20\"}");
    app.run_for(500);
    TEST_ASSERT_EQUAL(51, app.platform.backlight());
    app.post("/settings", "{\"rotated\":\"1\"}");
    TEST_ASSERT_TRUE(app.platform.rotated());
    // It is twelve o'clock.
    app.post("/settings", "{\"night_mode\":\"1\",\"night_start\":\"11:30\",\"night_end\":\"12:30\"}");
    app.pass_seconds(35);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());

    app.restart();
    TEST_ASSERT_EQUAL(51, app.platform.backlight());
    TEST_ASSERT_TRUE(app.platform.rotated());
    app.pass_seconds(35);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
    app.token.clear();
    app.tap(kFreeSpot);
    app.run_for(600);
    app.log_in();
    assert_contains(app.get("/settings"),
                    "\"auto_brightness\":false,\"brightness\":20,\"rotated\":true,"
                    "\"night_mode\":true,\"night_start\":\"11:30\",\"night_end\":\"12:30\"");
    app.post("/settings", "{\"night_mode\":\"0\",\"auto_brightness\":\"1\",\"rotated\":\"0\"}");
    app.run_for(500);
    TEST_ASSERT_EQUAL(255, app.platform.backlight());
    TEST_ASSERT_FALSE(app.platform.rotated());
}

static void test_wrong_values_change_nothing() {
    Home app;
    app.log_in();
    const std::string before = app.get("/settings");
    for (const std::string wrong :
         {"\"auto_brightness\":\"2\"", "\"auto_brightness\":\"\"", "\"brightness\":\"9\"",
          "\"brightness\":\"0\"", "\"brightness\":\"101\"", "\"brightness\":\"-20\"",
          "\"rotated\":\"yes\"", "\"rotated\":\"180\"", "\"night_mode\":\"2\"",
          "\"night_start\":\"24:00\"", "\"night_start\":\"\"", "\"night_end\":\"6:00\"",
          "\"night_end\":\"06:60\""}) {
        assert_contains(app.post("/settings", "{\"led_brightness\":\"10\"," + wrong + "}"), "\"problem\"");
    }
    TEST_ASSERT_EQUAL_STRING(before.c_str(), app.get("/settings").c_str());
}

static void test_older_or_damaged_settings_get_the_defaults() {
    for (const std::string stored :
         {"reminder_start 900\nreminder_end 720\nled_brightness 50\n",
          "led_brightness 50\nauto_brightness 7\nbrightness 3\nrotated 2\nnight_mode x\n"
          "night_start 9999\nnight_end\n"}) {
        Home app("de", kNight);
        app.platform.store("settings", stored);
        app.restart();
        app.pass_seconds(40);
        TEST_ASSERT_EQUAL(255, app.platform.backlight());
        TEST_ASSERT_FALSE(app.platform.rotated());
        app.log_in();
        const std::string settings = app.get("/settings");
        assert_contains(settings, "\"led_brightness\":50,\"auto_brightness\":true,\"brightness\":80,"
                                  "\"rotated\":false,\"night_mode\":false,\"night_start\":\"22:00\","
                                  "\"night_end\":\"06:00\"");
        AppDriver::clean_up();
    }
}

static void test_stored_night_times_have_limits() {
    for (const auto& [stored, shown] : std::vector<std::pair<std::string, std::string>>{
             {"0", "00:00"}, {"1439", "23:59"}, {"1440", ""}, {"-1", ""}}) {
        Home app;
        app.platform.store("settings", "night_start " + stored + "\nnight_end " + stored + "\n");
        app.restart();
        app.log_in();
        assert_contains(app.get("/settings"),
                        "\"night_start\":\"" + (shown.empty() ? "22:00" : shown) +
                            "\",\"night_end\":\"" + (shown.empty() ? "06:00" : shown) + "\"");
        AppDriver::clean_up();
    }
}

static void test_the_picture_turns_and_the_touch_with_it() {
    Home app("de", kEvening);
    app.run_for(300);
    std::vector<uint16_t> before;
    for (int y = 0; y < kScreenHeight; ++y) {
        for (int x = 0; x < kScreenWidth; ++x) before.push_back(app.platform.pixel(x, y));
    }
    const auto is_turned = [&] {
        for (int y = 0; y < kScreenHeight; ++y) {
            for (int x = 0; x < kScreenWidth; ++x) {
                if (app.platform.pixel(kScreenWidth - 1 - x, kScreenHeight - 1 - y) !=
                    before[y * kScreenWidth + x]) {
                    return false;
                }
            }
        }
        return true;
    };
    app.log_in();
    app.post("/settings", "{\"rotated\":\"1\"}");
    app.run_for(300);
    TEST_ASSERT_TRUE(is_turned());
    app.restart();
    TEST_ASSERT_TRUE(is_turned());
    app.platform.save_png(".pio/screenshots/brightness-turned.png");

    // What is at the bottom of the picture is now at the top of the glass.
    app.platform.press({160, 239 - 200});
    app.run_for(100);
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Erledigt");
}

static void test_a_finger_on_the_display_presses_nothing_when_it_turns() {
    Home app("de", kEvening);
    app.log_in();
    app.platform.press({160, 200});  // on "done"
    app.run_for(100);
    app.post("/settings", "{\"rotated\":\"1\"}");
    app.run_for(200);
    app.platform.release();
    app.run_for(300);
    ASSERT_SHOWS(app, "Abholung erledigt");
    TEST_ASSERT_TRUE(app.pin().empty());
    app.tap("Abholung erledigt");
    ASSERT_SHOWS(app, "Erledigt");
}

void run_brightness_tests() {
    RUN_TEST(test_the_brightness_follows_the_light_slowly);
    RUN_TEST(test_it_gets_all_the_way_to_both_ends);
    RUN_TEST(test_it_starts_with_the_right_brightness);
    RUN_TEST(test_nothing_flickers);
    RUN_TEST(test_the_own_light_does_not_drive_the_brightness);
    RUN_TEST(test_the_pulsing_led_does_not_hide_the_light_in_the_room);
    RUN_TEST(test_a_fixed_brightness_ignores_the_light);
    RUN_TEST(test_brightness_writes_nothing_to_the_flash);
    RUN_TEST(test_without_night_mode_the_night_is_like_the_day);
    RUN_TEST(test_at_night_display_and_led_are_dark_during_the_reminder);
    RUN_TEST(test_the_night_can_have_any_times);
    RUN_TEST(test_the_night_keeps_to_the_clock_when_it_changes);
    RUN_TEST(test_after_a_start_at_night_it_soon_gets_dark);
    RUN_TEST(test_a_tap_wakes_the_display_and_does_nothing_else);
    RUN_TEST(test_waking_twice_or_with_a_bouncing_finger_does_nothing_else);
    RUN_TEST(test_only_a_seen_release_ends_the_waking_touch);
    RUN_TEST(test_a_single_look_is_no_touch);
    RUN_TEST(test_after_a_silent_touch_chip_every_tap_counts_again);
    RUN_TEST(test_a_finger_that_stays_until_morning_presses_nothing);
    RUN_TEST(test_a_long_hold_in_the_dark_never_resets_the_device);
    RUN_TEST(test_the_settings_and_the_setup_stay_on_at_night);
    RUN_TEST(test_a_phone_in_the_hotspot_keeps_the_display_on);
    RUN_TEST(test_a_browser_keeps_the_display_on_but_does_not_wake_it);
    RUN_TEST(test_the_browser_changes_all_of_it_at_once);
    RUN_TEST(test_wrong_values_change_nothing);
    RUN_TEST(test_older_or_damaged_settings_get_the_defaults);
    RUN_TEST(test_stored_night_times_have_limits);
    RUN_TEST(test_the_picture_turns_and_the_touch_with_it);
    RUN_TEST(test_a_finger_on_the_display_presses_nothing_when_it_turns);
}
