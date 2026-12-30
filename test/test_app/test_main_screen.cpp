#include "../support/app_driver.h"

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace tonnenticker;

// A real response for the town hall in Bremen, recorded on 31 December 2026.
static std::string bremen() {
    std::ifstream file("test/fixtures/binable_bremen_town_hall.json");
    std::stringstream content;
    content << file.rdbuf();
    TEST_ASSERT_FALSE_MESSAGE(content.str().empty(), "Fixture missing");
    return content.str();
}

static void save(const AppDriver& app, const std::string& name) {
    std::filesystem::create_directories(".pio/screenshots");
    TEST_ASSERT_TRUE(app.platform.save_png(".pio/screenshots/main-" + name + ".png"));
}

// A response in binable's format.
struct Dates {
    std::string key;
    std::vector<std::string> dates;
    std::string name = "Name von binable";
};
static std::string response(const std::vector<Dates>& collections) {
    std::string names, lists;
    for (const Dates& type : collections) {
        std::string dates;
        for (const std::string& date : type.dates) {
            dates += (dates.empty() ? "\"" : ",\"") + date + "\"";
        }
        const std::string comma = names.empty() ? "" : ",";
        names += comma + "\"" + type.key + "\":\"" + type.name + "\"";
        lists += comma + "\"" + type.key + "\":{\"dates\":[" + dates + "],\"next\":null}";
    }
    return "{\"typeMap\":{" + names + "},\"collections\":{" + lists + "},\"empty\":false}";
}

static void assert_texts(const AppDriver& app, std::vector<std::string> expected) {
    std::vector<std::string> actual = app.visible_texts();
    std::string all;
    for (const std::string& text : actual) all += "[" + text + "]";
    std::sort(expected.begin(), expected.end());
    std::sort(actual.begin(), actual.end());
    TEST_ASSERT_TRUE_MESSAGE(expected == actual, all.c_str());
}

static void assert_layout(const AppDriver& app) {
    TEST_ASSERT_EQUAL_STRING("", app.layout_problem().c_str());
}

static int count_color(const AppDriver& app, uint32_t rgb, Area area) {
    const uint16_t wanted = (rgb >> 19 & 0x1F) << 11 | (rgb >> 10 & 0x3F) << 5 | (rgb >> 3 & 0x1F);
    int count = 0;
    for (int y = area.y; y < area.y + area.height; ++y) {
        for (int x = area.x; x < area.x + area.width; ++x) {
            if (app.platform.pixel(x, y) == wanted) ++count;
        }
    }
    return count;
}
constexpr Area kAboveTheStreet{0, 45, kScreenWidth, 65};

struct Known {
    const char* key;
    const char* german;
    const char* english;
};
static const Known kKnown[] = {
    {"residualWaste", "Restmüll", "Residual waste"},
    {"residualWasteLessFrequent", "Restmüll (seltener)", "Residual waste (less often)"},
    {"residualWasteContainer", "Restmüll-Container", "Residual container"},
    {"residualWasteContainerLessFrequent", "Container (seltener)", "Container (less often)"},
    {"bio", "Bio", "Organic waste"},
    {"paper", "Papier", "Paper"},
    {"reusableMaterials", "Wertstoff", "Recyclables"},
    {"glassContainer", "Altglas", "Glass"},
    {"collectionStation", "Sammelstelle", "Collection point"},
    {"christmasTree", "Weihnachtsbaum", "Christmas tree"},
    {"toxic", "Schadstoffe", "Hazardous waste"},
    {"diaper", "Windeln", "Nappies"},
    {"hedgeTreeTrimming", "Heckenschnitt", "Hedge trimmings"},
    {"fleaMarket", "Trödelmarkt", "Flea market"},
};

static void test_shows_the_next_and_the_three_following_collections() {
    AppDriver app(utc(2027, 1, 4, 12, 0), bremen());

    save(app, "bremen-de");
    assert_texts(app, {"Mittwoch", "in 2 Tagen", "6. Januar", "Papier", "Wertstoff",
                       "Di 12. Jan", "Weihnachtsbaum",
                       "Mi 13. Jan", "Restmüll", "Bio",
                       "Mi 20. Jan", "Papier", "Wertstoff"});
    assert_layout(app);
}

static void test_shows_everything_in_english() {
    AppDriver app(utc(2027, 1, 4, 12, 0), bremen(), "en");

    save(app, "bremen-en");
    assert_texts(app, {"Wednesday", "in 2 days", "6 January", "Paper", "Recyclables",
                       "Tue 12 Jan", "Christmas tree",
                       "Wed 13 Jan", "Residual waste", "Organic waste",
                       "Wed 20 Jan", "Paper", "Recyclables"});
    assert_layout(app);
}

static void test_a_collection_stays_until_midnight() {
    AppDriver app(utc(2027, 1, 5, 22, 59, 58), bremen());
    assert_texts(app, {"Morgen", "Mittwoch", "6. Januar", "Papier", "Wertstoff",
                       "Di 12. Jan", "Weihnachtsbaum", "Mi 13. Jan", "Restmüll", "Bio",
                       "Mi 20. Jan", "Papier", "Wertstoff"});
    save(app, "tomorrow");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Heute");
    save(app, "today");

    app.platform.set_utc_time(utc(2027, 1, 6, 22, 59, 58));
    app.run_for(1000);
    ASSERT_SHOWS(app, "Heute");
    app.run_for(2000);
    ASSERT_SHOWS_NOT(app, "Heute");
    ASSERT_SHOWS(app, "Dienstag");
    ASSERT_SHOWS(app, "in 5 Tagen");
}

static void test_tomorrow_across_the_turn_of_the_year() {
    AppDriver app(utc(2027, 12, 31, 12, 0),
                  response({{"paper", {"2028-01-01"}}, {"bio", {"2028-02-29", "2028-03-01"}}}));
    assert_texts(app, {"Morgen", "Samstag", "1. Januar", "Papier", "Di 29. Feb", "Bio",
                       "Mi 1. März", "Bio"});
}

static void test_days_around_the_clock_changes() {
    const std::string dates = response({{"paper", {"2027-03-28", "2027-03-29", "2027-10-31",
                                                   "2027-11-01"}}});
    AppDriver app(utc(2027, 3, 27, 22, 59, 58), dates);
    ASSERT_SHOWS(app, "Morgen");
    ASSERT_SHOWS(app, "28. März");
    app.run_for(3000);  // the day with 23 hours
    ASSERT_SHOWS(app, "Heute");
    ASSERT_SHOWS(app, "28. März");
    app.platform.set_utc_time(utc(2027, 3, 28, 21, 59, 58));
    app.run_for(1000);
    ASSERT_SHOWS(app, "28. März");
    app.run_for(2000);
    ASSERT_SHOWS(app, "29. März");
    ASSERT_SHOWS(app, "Heute");

    app.platform.set_utc_time(utc(2027, 10, 30, 21, 59, 58));
    app.run_for(1000);
    ASSERT_SHOWS(app, "Morgen");
    app.run_for(2000);  // the day with 25 hours
    ASSERT_SHOWS(app, "Heute");
    ASSERT_SHOWS(app, "31. Oktober");
    app.platform.set_utc_time(utc(2027, 10, 31, 22, 59, 58));
    app.run_for(1000);
    ASSERT_SHOWS(app, "31. Oktober");
    app.run_for(2000);
    ASSERT_SHOWS(app, "1. November");
}

static void test_a_card_can_be_tomorrow() {
    AppDriver app(utc(2027, 1, 6, 12, 0),
                  response({{"paper", {"2027-01-06"}}, {"bio", {"2027-01-07", "2027-01-08"}}}));
    assert_texts(app, {"Heute", "Mittwoch", "6. Januar", "Papier", "Morgen", "Bio", "Fr 8. Jan",
                       "Bio"});
}

static void test_default_colors() {
    const struct {
        const char* key;
        uint32_t color;
    } expected[] = {{"residualWaste", 0x24282E},
                    {"bio", 0x2E9E4A},
                    {"paper", 0x1F6FD6},
                    {"reusableMaterials", 0xF7C600}};
    for (const auto& type : expected) {
        AppDriver app(utc(2027, 1, 5, 12, 0), response({{type.key, {"2027-01-06"}}}));
        TEST_ASSERT_GREATER_THAN_MESSAGE(800, count_color(app, type.color, kAboveTheStreet),
                                         type.key);
    }
}

static void test_every_waste_type_has_its_own_picture_and_name() {
    std::vector<std::string> pictures;
    for (const std::string language : {"de", "en"}) {
        for (const Known& type : kKnown) {
            const std::string dates = response({{type.key, {"2027-01-06", "2027-01-13"}}});
            AppDriver app(utc(2027, 1, 5, 12, 0), dates, language);
            save(app, "type-" + std::string(type.key) + "-" + language);
            TEST_ASSERT_TRUE_MESSAGE(app.shows(language == "de" ? type.german : type.english),
                                     type.key);
            assert_layout(app);
            std::string picture;
            for (int y = 45; y < 110; ++y) {
                for (int x = 120; x < 200; ++x) {
                    picture += std::to_string(app.platform.pixel(x, y)) + ",";
                }
            }
            if (language == "de") pictures.push_back(picture);
        }
    }
    std::sort(pictures.begin(), pictures.end());
    TEST_ASSERT_TRUE(std::unique(pictures.begin(), pictures.end()) == pictures.end());
}

static void test_shows_an_unknown_waste_type_with_the_delivered_name() {
    AppDriver app(utc(2027, 1, 5, 12, 0),
                  response({{"textiles", {"2027-01-06"}, "Altkleider \\u0026 Schuhe \\/ T\\u00fccher"},
                            {"nameless", {"2027-01-07"}, ""}}));
    save(app, "unknown");
    ASSERT_SHOWS(app, "Altkleider & Schuhe / Tücher");
    ASSERT_SHOWS(app, "nameless");
    assert_layout(app);
}

static void test_a_very_long_unknown_name_stays_in_its_place() {
    const std::string name = "Elektrogroßgerätesammlung nach vorheriger telefonischer Anmeldung";
    AppDriver app(utc(2027, 1, 5, 12, 0),
                  response({{"a", {"2027-01-06", "2027-01-07"}, name},
                            {"b", {"2027-01-06", "2027-01-08"}, name + " B"},
                            {"paper", {"2027-01-06", "2027-01-08", "2027-01-09"}},
                            {"bio", {"2027-01-06", "2027-01-09"}},
                            {"c", {"2027-01-09"}, name}}));
    save(app, "long-names");
    const std::string problem = app.layout_problem();
    TEST_ASSERT_TRUE_MESSAGE(problem.find("overlap") == std::string::npos &&
                                 problem.find("not on") == std::string::npos,
                             problem.c_str());
}

// Every known type meets others in groups of one to four, large and on all cards.
static void test_no_text_is_cut_off_or_overlaps() {
    const size_t types = std::size(kKnown);
    for (const std::string language : {"de", "en"}) {
        for (size_t count = 1; count <= 4; ++count) {
            for (size_t first = 0; first < types; ++first) {
                std::vector<Dates> dates;
                for (size_t i = 0; i < count; ++i) {
                    // Thursday 10 December: the widest day and month
                    dates.push_back({kKnown[(first + i * 3) % types].key,
                                     {"2026-12-10", "2026-12-17", "2026-12-24", "2026-12-30"}});
                }
                AppDriver app(utc(2026, 11, 26, 12, 0), response(dates), language);
                const std::string problem = app.layout_problem();
                if (!problem.empty()) save(app, "problem");
                TEST_ASSERT_EQUAL_STRING("", problem.c_str());
                TEST_ASSERT_EQUAL(3 + count + 3 * (1 + count), app.visible_texts().size());
                if (first == 0) save(app, "count-" + std::to_string(count) + "-" + language);
            }
        }
    }
}

static void test_every_day_and_month_fits() {
    for (const std::string language : {"de", "en"}) {
        for (int month = 1; month <= 12; ++month) {
            for (int day = 20; day <= 26; ++day) {
                char date[16];
                std::snprintf(date, sizeof date, "2027-%02d-%02d", month, day);
                AppDriver app(utc(2026, 12, 31, 12, 0), response({{"bio", {date}}}), language);
                assert_layout(app);
            }
        }
    }
}

static void test_more_than_four_bins_on_one_day() {
    std::vector<Dates> dates;
    for (const Known& type : kKnown) dates.push_back({type.key, {"2027-01-06", "2027-01-13"}});
    dates.push_back({"x", {"2027-01-06"}, "Altkleider"});
    for (const std::string language : {"de", "en"}) {
        AppDriver app(utc(2027, 1, 5, 12, 0), response(dates), language);
        save(app, "all-types-" + language);
        assert_layout(app);
        TEST_ASSERT_EQUAL(3 + 15 + 1 + 4, app.visible_texts().size());
        ASSERT_SHOWS(app, "Altkleider");
        TEST_ASSERT_TRUE(app.shows(language == "de" ? "+11 weitere" : "+11 more"));
    }
}

static void test_counts_bins_that_do_not_fit() {
    std::vector<Dates> dates;
    for (int i = 0; i < 16; ++i) {
        dates.push_back({"x" + std::to_string(i), {"2027-01-06"}, "Art " + std::to_string(i)});
    }
    AppDriver app(utc(2027, 1, 5, 12, 0), response(dates));
    ASSERT_SHOWS(app, "+2 weitere");
}

static void test_says_when_no_dates_are_published() {
    AppDriver app(utc(2028, 1, 1, 12, 0), bremen());
    save(app, "no-dates");
    assert_texts(app, {"Noch keine neuen Termine veröffentlicht",
                       "Neue Termine erscheinen hier von selbst."});
    assert_layout(app);

}

static void test_says_in_english_when_no_dates_are_published() {
    AppDriver english(utc(2028, 1, 1, 12, 0), bremen(), "en");
    ASSERT_SHOWS(english, "No new dates published yet");
    assert_layout(english);
}

static void test_says_when_nothing_follows_the_next_collection() {
    AppDriver app(utc(2027, 6, 30, 12, 0), bremen());
    save(app, "last-collection");
    ASSERT_SHOWS(app, "Heute");
    ASSERT_SHOWS(app, "Weitere Termine sind noch nicht veröffentlicht");
    assert_layout(app);
}

static void test_shows_no_dates_without_a_known_time() {
    AppDriver app(std::nullopt, bremen());
    save(app, "time-unknown");
    assert_texts(app, {"Uhrzeit noch unbekannt"});

    app.platform.set_utc_time(utc(2027, 1, 4, 12, 0));
    app.run_for(100);
    ASSERT_SHOWS(app, "in 2 Tagen");
}

static void test_ignores_damaged_responses() {
    const std::string good = bremen();
    const std::string damaged[] = {
        good.substr(0, good.size() / 2),
        good.substr(0, good.size() - 1),
        good + "}",
        "<html>Bad gateway</html>",
        "{\"error\":\"Rate limit exceeded.\"}",
        "[]",
        response({{"paper", {"2027-02-30"}}}),
        response({{"paper", {"bald"}}}),
        "{\"collections\":{\"paper\":{\"dates\":[\"2027-01-06\"}]}}",
    };
    for (const std::string& text : damaged) {
        AppDriver app(utc(2027, 1, 4, 12, 0), text);
        TEST_ASSERT_TRUE_MESSAGE(app.shows("Montag, 4. Januar 2027"), text.substr(0, 60).c_str());
    }
}

void run_main_screen_tests() {
    RUN_TEST(test_shows_the_next_and_the_three_following_collections);
    RUN_TEST(test_shows_everything_in_english);
    RUN_TEST(test_a_collection_stays_until_midnight);
    RUN_TEST(test_tomorrow_across_the_turn_of_the_year);
    RUN_TEST(test_days_around_the_clock_changes);
    RUN_TEST(test_a_card_can_be_tomorrow);
    RUN_TEST(test_default_colors);
    RUN_TEST(test_every_waste_type_has_its_own_picture_and_name);
    RUN_TEST(test_shows_an_unknown_waste_type_with_the_delivered_name);
    RUN_TEST(test_a_very_long_unknown_name_stays_in_its_place);
    RUN_TEST(test_no_text_is_cut_off_or_overlaps);
    RUN_TEST(test_every_day_and_month_fits);
    RUN_TEST(test_more_than_four_bins_on_one_day);
    RUN_TEST(test_counts_bins_that_do_not_fit);
    RUN_TEST(test_says_when_no_dates_are_published);
    RUN_TEST(test_says_in_english_when_no_dates_are_published);
    RUN_TEST(test_says_when_nothing_follows_the_next_collection);
    RUN_TEST(test_shows_no_dates_without_a_known_time);
    RUN_TEST(test_ignores_damaged_responses);
}
