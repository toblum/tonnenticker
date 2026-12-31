#include "../support/app_driver.h"
#include "../support/responses.h"

#include <filesystem>

using namespace tonnenticker;

static void save(const AppDriver& app, const std::string& name) {
    std::filesystem::create_directories(".pio/screenshots");
    TEST_ASSERT_TRUE(app.platform.save_png(".pio/screenshots/reminder-" + name + ".png"));
}

static bool reminds(const AppDriver& app) { return app.shows("Heute rausstellen"); }

// Paper on Wednesday 6 January 2027, then nothing for two weeks
static std::string paper_on_wednesday() {
    return response({{"paper", {"2027-01-06", "2027-01-20"}}});
}

// All local times are one hour ahead of UTC in January.

static void test_the_reminder_fills_the_screen_from_three_in_the_afternoon() {
    AppDriver app(utc(2027, 1, 5, 13, 59, 58), bremen());
    ASSERT_SHOWS(app, "Morgen");
    TEST_ASSERT_FALSE(reminds(app));

    app.run_for(3000);

    save(app, "evening-de");
    assert_texts(app, {"Heute rausstellen", "Abholung morgen, Mi 6. Januar", "Papier", "Wertstoff",
                       "Abholung erledigt", "Di 12. Jan", "Mi 13. Jan", "Mi 20. Jan"});
    assert_layout(app);
}

static void test_the_reminder_ends_at_noon_on_the_day_of_the_collection() {
    AppDriver app(utc(2027, 1, 5, 22, 59, 58), bremen());
    ASSERT_SHOWS(app, "Abholung morgen, Mi 6. Januar");
    app.run_for(3000);
    save(app, "morning-de");
    ASSERT_SHOWS(app, "Heute rausstellen");
    ASSERT_SHOWS(app, "Abholung heute, Mi 6. Januar");
    assert_layout(app);

    app.set_time(utc(2027, 1, 6, 10, 59, 58));
    TEST_ASSERT_TRUE(reminds(app));
    app.run_for(3000);
    save(app, "over-de");
    TEST_ASSERT_FALSE(reminds(app));
    ASSERT_SHOWS(app, "Heute");
    assert_layout(app);
}

static void test_the_reminder_in_english() {
    AppDriver app(utc(2027, 1, 5, 18, 0), bremen(), "en");
    save(app, "evening-en");
    assert_texts(app, {"Put out today", "Collection tomorrow, Wed 6 January", "Paper",
                       "Recyclables", "Mark as done", "Tue 12 Jan", "Wed 13 Jan", "Wed 20 Jan"});
    assert_layout(app);
}

static void test_the_reminder_follows_other_times() {
    Settings settings;
    settings.reminder_start = 18 * 60 + 30;
    settings.reminder_end = 7 * 60 + 15;
    AppDriver app(utc(2027, 1, 5, 17, 29, 58), paper_on_wednesday(), "de", settings);
    TEST_ASSERT_FALSE(reminds(app));
    app.run_for(3000);
    TEST_ASSERT_TRUE(reminds(app));

    app.set_time(utc(2027, 1, 6, 6, 14, 58));
    TEST_ASSERT_TRUE(reminds(app));
    app.run_for(3000);
    TEST_ASSERT_FALSE(reminds(app));
}

static void test_the_reminder_uses_local_time_when_the_clocks_change() {
    // Collection on Sunday 28 March, when the clocks go forward during the night
    AppDriver app(utc(2027, 3, 27, 13, 59, 58), response({{"paper", {"2027-03-28"}}}));
    TEST_ASSERT_FALSE(reminds(app));
    app.run_for(3000);
    TEST_ASSERT_TRUE(reminds(app));
    app.set_time(utc(2027, 3, 28, 9, 59, 58));
    TEST_ASSERT_TRUE(reminds(app));
    app.run_for(3000);
    TEST_ASSERT_FALSE(reminds(app));
}

static void test_the_reminder_works_across_the_turn_of_the_year() {
    AppDriver app(utc(2027, 12, 31, 14, 0), response({{"paper", {"2028-01-01"}}}));
    ASSERT_SHOWS(app, "Heute rausstellen");
    ASSERT_SHOWS(app, "Abholung morgen, Sa 1. Januar");
}

static void test_no_reminder_without_a_known_time() {
    AppDriver app(std::nullopt, bremen());
    assert_texts(app, {"Uhrzeit noch unbekannt"});

    app.set_time(utc(2027, 1, 5, 18, 0));
    TEST_ASSERT_TRUE(reminds(app));
    app.set_time(std::nullopt);
    ASSERT_SHOWS(app, "Uhrzeit noch unbekannt");
    TEST_ASSERT_FALSE(reminds(app));
}

static int light(Color color) { return color.red + color.green + color.blue; }

// The LED every 20 ms
static std::vector<Color> watch_led(AppDriver& app, uint32_t ms) {
    std::vector<Color> seen;
    for (uint32_t passed = 0; passed < ms; passed += 20) {
        app.run_for(20);
        seen.push_back(app.platform.led());
    }
    return seen;
}

static Color brightest(const std::vector<Color>& seen) {
    return *std::max_element(seen.begin(), seen.end(),
                             [](Color a, Color b) { return light(a) < light(b); });
}

static void assert_led_stays_off(AppDriver& app) {
    for (const Color color : watch_led(app, 7000)) TEST_ASSERT_EQUAL(0, light(color));
}

static void test_the_led_pulses_softly_in_the_color_of_the_bin() {
    AppDriver app(utc(2027, 1, 5, 18, 0), paper_on_wednesday());

    const std::vector<Color> seen = watch_led(app, 12000);

    const Color blue = brightest(seen);
    TEST_ASSERT_GREATER_THAN(200, blue.blue);
    TEST_ASSERT_LESS_THAN(blue.blue / 3, blue.green);
    TEST_ASSERT_LESS_THAN(blue.blue / 3, blue.red);
    int pulses = 0;
    for (size_t i = 1; i < seen.size(); ++i) {
        TEST_ASSERT_LESS_THAN_MESSAGE(15, std::abs(light(seen[i]) - light(seen[i - 1])), "jumps");
        if (light(seen[i - 1]) > 0 && light(seen[i]) == 0) ++pulses;
    }
    TEST_ASSERT_GREATER_OR_EQUAL(3, pulses);
    TEST_ASSERT_LESS_OR_EQUAL(8, pulses);
}

static void test_the_led_alternates_between_several_bins() {
    AppDriver app(utc(2027, 1, 5, 18, 0),
                  response({{"bio", {"2027-01-06"}},
                            {"paper", {"2027-01-06"}},
                            {"reusableMaterials", {"2027-01-06"}}}));

    // The strongest moment of every pulse
    std::string order;
    std::vector<Color> pulse;
    for (const Color color : watch_led(app, 20000)) {
        pulse.push_back(color);
        if (light(color) > 0 || light(brightest(pulse)) < 50) continue;
        const Color peak = brightest(pulse);
        order += peak.blue > peak.green ? 'B' : peak.red > peak.green ? 'Y' : 'G';
        pulse.clear();
    }
    TEST_ASSERT_TRUE_MESSAGE(order.find("GBYGB") != std::string::npos, order.c_str());
}

static void test_the_led_shows_every_color_as_a_light() {
    const struct {
        const char* key;
        bool red, green, blue;  // clearly part of the light
    } expected[] = {{"residualWaste", true, true, true}, {"residualWasteLessFrequent", true, true, true},
                    {"textiles", true, true, true},      {"bio", false, true, false},
                    {"paper", false, false, true},       {"reusableMaterials", true, true, false},
                    {"glassContainer", false, true, true}, {"christmasTree", false, true, false},
                    {"toxic", true, false, false}};
    for (const auto& type : expected) {
        AppDriver app(utc(2027, 1, 5, 18, 0), response({{type.key, {"2027-01-06"}}}));
        const Color peak = brightest(watch_led(app, 7000));
        TEST_ASSERT_GREATER_THAN_MESSAGE(150, std::max({peak.red, peak.green, peak.blue}),
                                         type.key);
        TEST_ASSERT_EQUAL_MESSAGE(type.red, peak.red > 90, type.key);
        TEST_ASSERT_EQUAL_MESSAGE(type.green, peak.green > 90, type.key);
        TEST_ASSERT_EQUAL_MESSAGE(type.blue, peak.blue > 90, type.key);
    }
}

static void test_the_led_is_off_outside_the_reminder() {
    AppDriver app(utc(2027, 1, 5, 12, 0), bremen());
    assert_led_stays_off(app);
    app.set_time(utc(2027, 1, 5, 18, 0));
    TEST_ASSERT_GREATER_THAN(100, light(brightest(watch_led(app, 5000))));
    app.set_time(utc(2027, 1, 6, 11, 0));
    assert_led_stays_off(app);
    app.set_time(std::nullopt);
    assert_led_stays_off(app);
}

static void test_the_led_brightness_can_be_set() {
    Settings settings;
    settings.led_brightness = 20;
    AppDriver dim(utc(2027, 1, 5, 18, 0), paper_on_wednesday(), "de", settings);
    const int peak = brightest(watch_led(dim, 7000)).blue;
    TEST_ASSERT_GREATER_THAN(20, peak);
    TEST_ASSERT_LESS_THAN(70, peak);
}

static void test_done_ends_the_reminder_but_keeps_the_collection_until_midnight() {
    AppDriver app(utc(2027, 1, 5, 18, 0), bremen());

    app.tap("Abholung erledigt");

    save(app, "done-de");
    assert_texts(app, {"Morgen", "Mi 6. Januar", "Erledigt", "Papier", "Wertstoff", "Di 12. Jan",
                       "Weihnachtsbaum", "Mi 13. Jan", "Restmüll", "Bio", "Mi 20. Jan", "Papier",
                       "Wertstoff"});
    assert_layout(app);
    assert_led_stays_off(app);

    app.set_time(utc(2027, 1, 6, 22, 59, 58));
    ASSERT_SHOWS(app, "Heute");
    ASSERT_SHOWS(app, "Erledigt");
    app.run_for(3000);
    ASSERT_SHOWS_NOT(app, "Erledigt");
    ASSERT_SHOWS(app, "12. Januar");
}

static void test_tapping_again_takes_done_back() {
    AppDriver app(utc(2027, 1, 5, 18, 0), bremen());
    app.tap("Abholung erledigt");

    app.tap("Erledigt");

    TEST_ASSERT_TRUE(reminds(app));
    TEST_ASSERT_GREATER_THAN(100, light(brightest(watch_led(app, 5000))));

    app.restart();
    TEST_ASSERT_TRUE(reminds(app));
}

static void test_done_can_be_corrected_after_the_reminder() {
    AppDriver app(utc(2027, 1, 6, 12, 0), bremen());
    app.tap("Erledigt?");
    ASSERT_SHOWS(app, "Erledigt");
    app.tap("Erledigt");
    ASSERT_SHOWS(app, "Erledigt?");
    TEST_ASSERT_FALSE(reminds(app));
}

static void test_a_double_tap_marks_as_done_only_once() {
    AppDriver app(utc(2027, 1, 5, 18, 0), bremen());
    app.tap(Point{160, 199});
    app.tap(Point{160, 199});
    app.tap(Point{160, 20});  // or whatever is there now
    ASSERT_SHOWS(app, "Erledigt");
}

static void test_done_survives_a_restart() {
    AppDriver app(utc(2027, 1, 5, 18, 0), bremen());
    app.tap("Abholung erledigt");

    app.restart();

    ASSERT_SHOWS(app, "Erledigt");
    TEST_ASSERT_FALSE(reminds(app));
    assert_led_stays_off(app);
    app.set_time(utc(2027, 1, 11, 18, 0));
    TEST_ASSERT_TRUE(reminds(app));  // the next collection is a new one
}

static void test_done_survives_a_restart_whatever_the_name_contains() {
    AppDriver app(utc(2027, 1, 5, 18, 0),
                  response({{"x", {"2027-01-06"}, "Alte\\nKleider \\\\n \\\"A\\\""}}));
    app.tap("Abholung erledigt");
    app.restart();
    ASSERT_SHOWS(app, "Erledigt");
}

static void test_a_new_bin_opens_a_done_collection_again() {
    AppDriver app(utc(2027, 1, 5, 18, 0),
                  response({{"paper", {"2027-01-06"}}, {"x", {"2027-01-06"}, "Alte Kleider"}}));
    app.tap("Abholung erledigt");

    app.restart_with(response({{"x", {"2027-01-06"}, "Alte Kleider"}}));
    ASSERT_SHOWS(app, "Erledigt");  // one bin less is no reason to remind

    app.restart_with(response({{"paper", {"2027-01-06"}}, {"bio", {"2027-01-06"}}}));
    TEST_ASSERT_TRUE(reminds(app));
    app.tap("Abholung erledigt");
    app.restart();
    ASSERT_SHOWS(app, "Erledigt");

    // Another day is another collection.
    app.restart_with(response({{"paper", {"2027-01-05"}}}));
    app.set_time(utc(2027, 1, 5, 10, 0));
    TEST_ASSERT_TRUE(reminds(app));
}

static void test_damaged_stored_data_does_no_harm() {
    for (const std::string text : {"", "x", "20459", "20459 ", "20459 99 \n", "-1 -1 -1\n\n\n",
                                   "99999999999999 5 \n", "20459 \n5 "}) {
        AppDriver app(std::nullopt, paper_on_wednesday());
        app.platform.store("done", text);
        app.restart();
        app.set_time(utc(2027, 1, 5, 18, 0));
        TEST_ASSERT_TRUE_MESSAGE(reminds(app), text.c_str());
    }
}

// Paper on Wednesday, organic waste on Thursday, residual waste on Friday
static std::string three_days_in_a_row() {
    return response({{"paper", {"2027-01-06"}},
                     {"bio", {"2027-01-07"}},
                     {"residualWaste", {"2027-01-08"}}});
}

static void test_the_next_reminder_replaces_the_collection_of_today() {
    AppDriver app(utc(2027, 1, 5, 18, 0), three_days_in_a_row());
    app.tap("Abholung erledigt");
    ASSERT_SHOWS(app, "Morgen");

    app.set_time(utc(2027, 1, 6, 13, 59, 58));
    ASSERT_SHOWS(app, "Mi 6. Januar");
    ASSERT_SHOWS(app, "Erledigt");
    app.run_for(3000);

    save(app, "consecutive");
    assert_texts(app, {"Heute rausstellen", "Abholung morgen, Do 7. Januar", "Bio",
                       "Abholung erledigt", "Heute", "Fr 8. Jan"});
    assert_layout(app);

    // Also when that one is done, too. The one of today stays as a card.
    app.tap("Abholung erledigt");
    save(app, "consecutive-done");
    assert_texts(app, {"Morgen", "Do 7. Januar", "Erledigt", "Bio", "Heute", "Papier", "Fr 8. Jan",
                       "Restmüll"});
}

static void test_a_missed_collection_gives_way_to_the_next_reminder() {
    AppDriver app(utc(2027, 1, 6, 13, 0), three_days_in_a_row());
    ASSERT_SHOWS(app, "Erledigt?");
    app.set_time(utc(2027, 1, 6, 14, 0));
    ASSERT_SHOWS(app, "Abholung morgen, Do 7. Januar");
}

static void test_the_earlier_of_two_overlapping_reminders_comes_first() {
    Settings settings;
    settings.reminder_start = 10 * 60;
    settings.reminder_end = 20 * 60;
    AppDriver app(utc(2027, 1, 6, 11, 0), three_days_in_a_row(), "de", settings);
    ASSERT_SHOWS(app, "Abholung heute, Mi 6. Januar");

    app.tap("Abholung erledigt");
    ASSERT_SHOWS(app, "Abholung morgen, Do 7. Januar");

    // A mistake can still be taken back in the line at the bottom.
    app.tap("Heute");
    ASSERT_SHOWS(app, "Abholung heute, Mi 6. Januar");

    // Not done, but its time is over.
    app.set_time(utc(2027, 1, 6, 19, 0));
    ASSERT_SHOWS(app, "Abholung morgen, Do 7. Januar");
}

static void test_done_collections_can_be_taken_back_on_their_card() {
    AppDriver app(utc(2027, 1, 6, 15, 0), three_days_in_a_row());
    app.tap("Abholung erledigt");
    const std::string open = app.platform.png();
    app.tap("Heute");
    TEST_ASSERT_TRUE_MESSAGE(open != app.platform.png(), "no check appeared");
    app.tap("Heute");
    TEST_ASSERT_TRUE(open == app.platform.png());
    app.run_for(1000);
    app.tap("Fr 8. Jan");  // its time has not come yet, so this is like any free spot
    app.tap(kIconBack);
    TEST_ASSERT_TRUE(open == app.platform.png());
}

// Every known type meets others in groups of one to four.
static void test_no_text_of_the_reminder_is_cut_off_or_overlaps() {
    const size_t types = std::size(kKnown);
    for (const std::string language : {"de", "en"}) {
        for (size_t count = 1; count <= 4; ++count) {
            for (size_t first = 0; first < types; ++first) {
                std::vector<Dates> dates;
                for (size_t i = 0; i < count; ++i) {
                    dates.push_back({kKnown[(first + i * 3) % types].key,
                                     {"2026-12-10", "2026-12-17", "2026-12-24", "2026-12-30"}});
                }
                AppDriver app(utc(2026, 12, 9, 18, 0), response(dates), language);
                const std::string problem = app.layout_problem();
                if (!problem.empty()) save(app, "problem");
                TEST_ASSERT_EQUAL_STRING("", problem.c_str());
                if (first == 0) save(app, "count-" + std::to_string(count) + "-" + language);
                app.tap(language == "de" ? "Abholung erledigt" : "Mark as done");
                TEST_ASSERT_EQUAL_STRING("", app.layout_problem().c_str());
                if (first == 0) save(app, "done-" + std::to_string(count) + "-" + language);
            }
        }
    }
}

static void test_every_day_fits_the_reminder() {
    for (const std::string language : {"de", "en"}) {
        for (int month = 1; month <= 12; ++month) {
            for (int day = 20; day <= 26; ++day) {
                char date[16];
                std::snprintf(date, sizeof date, "2027-%02d-%02d", month, day);
                AppDriver app(utc(2027, month, day - 1, 18, 0), response({{"bio", {date}}}),
                              language);
                TEST_ASSERT_TRUE(app.shows(language == "de" ? "Heute rausstellen" : "Put out today"));
                assert_layout(app);
                app.set_time(utc(2027, month, day, 12, 0));
                assert_layout(app);
            }
        }
    }
}

static void test_the_line_at_the_bottom_shows_whole_collections() {
    // Four symbols each only leave room for two of the three collections.
    std::vector<Dates> dates;
    for (const char* key : {"residualWaste", "bio", "paper", "reusableMaterials"}) {
        dates.push_back({key, {"2026-12-10", "2026-12-17", "2026-12-24", "2026-12-30"}});
    }
    AppDriver app(utc(2026, 12, 9, 18, 0), response(dates));
    ASSERT_SHOWS(app, "Do 17. Dez");
    ASSERT_SHOWS(app, "Do 24. Dez");
    ASSERT_SHOWS_NOT(app, "Mi 30. Dez");

    dates.resize(2);
    app.restart_with(response(dates));
    ASSERT_SHOWS(app, "Mi 30. Dez");
}

static void test_a_reminder_of_every_type_at_once() {
    std::vector<Dates> dates;
    for (const Known& type : kKnown) dates.push_back({type.key, {"2027-01-06", "2027-01-13"}});
    dates.push_back({"x", {"2027-01-06"}, "Altkleider"});
    AppDriver app(utc(2027, 1, 5, 18, 0), response(dates));
    save(app, "all-types");
    assert_layout(app);
    ASSERT_SHOWS(app, "Altkleider");
}

static void test_a_reminder_without_further_dates() {
    AppDriver app(utc(2027, 1, 5, 18, 0), response({{"christmasTree", {"2027-01-06"}}}));
    save(app, "last");
    ASSERT_SHOWS(app, "Weitere Termine sind noch nicht veröffentlicht");
    assert_layout(app);
}

void run_reminder_tests() {
    RUN_TEST(test_the_reminder_fills_the_screen_from_three_in_the_afternoon);
    RUN_TEST(test_the_reminder_ends_at_noon_on_the_day_of_the_collection);
    RUN_TEST(test_the_reminder_in_english);
    RUN_TEST(test_the_reminder_follows_other_times);
    RUN_TEST(test_the_reminder_uses_local_time_when_the_clocks_change);
    RUN_TEST(test_the_reminder_works_across_the_turn_of_the_year);
    RUN_TEST(test_no_reminder_without_a_known_time);
    RUN_TEST(test_the_led_pulses_softly_in_the_color_of_the_bin);
    RUN_TEST(test_the_led_alternates_between_several_bins);
    RUN_TEST(test_the_led_shows_every_color_as_a_light);
    RUN_TEST(test_the_led_is_off_outside_the_reminder);
    RUN_TEST(test_the_led_brightness_can_be_set);
    RUN_TEST(test_done_ends_the_reminder_but_keeps_the_collection_until_midnight);
    RUN_TEST(test_tapping_again_takes_done_back);
    RUN_TEST(test_done_can_be_corrected_after_the_reminder);
    RUN_TEST(test_a_double_tap_marks_as_done_only_once);
    RUN_TEST(test_done_survives_a_restart);
    RUN_TEST(test_done_survives_a_restart_whatever_the_name_contains);
    RUN_TEST(test_a_new_bin_opens_a_done_collection_again);
    RUN_TEST(test_damaged_stored_data_does_no_harm);
    RUN_TEST(test_the_next_reminder_replaces_the_collection_of_today);
    RUN_TEST(test_a_missed_collection_gives_way_to_the_next_reminder);
    RUN_TEST(test_the_earlier_of_two_overlapping_reminders_comes_first);
    RUN_TEST(test_done_collections_can_be_taken_back_on_their_card);
    RUN_TEST(test_no_text_of_the_reminder_is_cut_off_or_overlaps);
    RUN_TEST(test_every_day_fits_the_reminder);
    RUN_TEST(test_the_line_at_the_bottom_shows_whole_collections);
    RUN_TEST(test_a_reminder_of_every_type_at_once);
    RUN_TEST(test_a_reminder_without_further_dates);
}
