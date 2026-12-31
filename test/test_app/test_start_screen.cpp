#include "../support/app_driver.h"

#include <filesystem>
#include <fstream>

using namespace tonnenticker;

void setUp() {}
void tearDown() {}

static void test_shows_local_time_and_date() {
    AppDriver app(utc(2027, 3, 8, 13, 59));

    ASSERT_SHOWS(app, "14:59");
    ASSERT_SHOWS(app, "Montag, 8. März 2027");
}

static void test_time_moves_on() {
    AppDriver app(utc(2027, 3, 8, 22, 59, 58));
    ASSERT_SHOWS(app, "23:59");

    app.run_for(3000);

    ASSERT_SHOWS(app, "00:00");
    ASSERT_SHOWS(app, "Dienstag, 9. März 2027");
}

static void test_follows_daylight_saving_time() {
    AppDriver app(utc(2027, 3, 28, 0, 59, 58));
    ASSERT_SHOWS(app, "01:59");

    app.run_for(3000);

    ASSERT_SHOWS(app, "03:00");
}

static void test_says_when_the_time_is_unknown() {
    AppDriver app(std::nullopt);
    ASSERT_SHOWS(app, "--:--");
    ASSERT_SHOWS(app, "Uhrzeit noch unbekannt");

    app.platform.set_utc_time(utc(2027, 3, 8, 13, 59));
    app.run_for(100);

    ASSERT_SHOWS(app, "14:59");
    ASSERT_SHOWS_NOT(app, "Uhrzeit noch unbekannt");
}

static void test_tapping_the_button_switches_the_language() {
    AppDriver app(utc(2027, 3, 8, 13, 59));

    app.tap("English");
    ASSERT_SHOWS(app, "Monday, 8 March 2027");
    ASSERT_SHOWS_NOT(app, "Montag, 8. März 2027");

    app.tap("Deutsch");
    ASSERT_SHOWS(app, "Montag, 8. März 2027");
}

static void test_tapping_elsewhere_changes_nothing() {
    AppDriver app(utc(2027, 3, 8, 13, 59));

    app.tap(Point{5, 5});

    ASSERT_SHOWS(app, "Montag, 8. März 2027");
}

static void test_screen_can_be_saved_as_an_image() {
    AppDriver app(utc(2027, 3, 8, 13, 59));
    const std::string path = ".pio/screenshots/start-screen.png";
    std::filesystem::create_directories(".pio/screenshots");
    std::filesystem::remove(path);

    TEST_ASSERT_TRUE(app.platform.save_png(path));

    std::ifstream file(path, std::ios::binary);
    char header[24] = {};
    file.read(header, sizeof header);
    TEST_ASSERT_EQUAL_MEMORY("\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR\0\0\x01\x40\0\0\0\xf0", header, 24);
}

void run_main_screen_tests();
void run_reminder_tests();
void run_fetch_tests();

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_shows_local_time_and_date);
    RUN_TEST(test_time_moves_on);
    RUN_TEST(test_follows_daylight_saving_time);
    RUN_TEST(test_says_when_the_time_is_unknown);
    RUN_TEST(test_tapping_the_button_switches_the_language);
    RUN_TEST(test_tapping_elsewhere_changes_nothing);
    RUN_TEST(test_screen_can_be_saved_as_an_image);
    run_main_screen_tests();
    run_reminder_tests();
    run_fetch_tests();
    return UNITY_END();
}
