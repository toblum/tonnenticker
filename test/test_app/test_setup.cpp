#include "../support/app_driver.h"
#include "../support/responses.h"

#include <filesystem>
#include <fstream>

using namespace tonnenticker;

namespace {

const std::string kLongSsid = "Gemeinschaftsnetz-Testhaus-EG-22";  // 32 characters

std::vector<PcNetwork> neighbourhood() {
    return {{"Nachbar 7", "example-neighbour", -82},
            {"Müllers Funknetz", "example-pass", -48},
            {"Café Offen", "", -63},
            {kLongSsid, "example-long", -71},
            {"Keller", "example-cellar", -60, /*hidden=*/true},
            {"Streikt", "example-broken", -75, false, /*broken=*/true}};
}

// At the list of networks, as if the language had been chosen before.
struct WifiSetup : AppDriver {
    explicit WifiSetup(const std::string& language = "de")
        : AppDriver(std::nullopt, "", language) {
        platform.set_networks(neighbourhood());
        run_for(2000);
    }

    void save(const std::string& name) {
        std::filesystem::create_directories(".pio/screenshots");
        platform.save_png(".pio/screenshots/setup-" + name + ".png");
        TEST_ASSERT_EQUAL_STRING("", layout_problem().c_str());
    }

    void enter_password(const std::string& password) {
        type(password);
        tap("Verbinden");
    }

    size_t position(const std::string& text) const {
        const std::vector<std::string> texts = visible_texts();
        return std::find(texts.begin(), texts.end(), text) - texts.begin();
    }
};

}  // namespace

static void test_a_new_device_asks_for_the_language_first() {
    AppDriver app(std::nullopt, "", "");
    ASSERT_SHOWS(app, "Deutsch");
    ASSERT_SHOWS(app, "English");
    TEST_ASSERT_EQUAL_STRING("", app.layout_problem().c_str());

    app.tap("English");

    ASSERT_SHOWS(app, "Choose Wi-Fi");
}

static void test_after_a_restart_the_setup_goes_on_where_it_was() {
    AppDriver app(std::nullopt, "", "");
    app.platform.set_networks(neighbourhood());
    app.restart();
    ASSERT_SHOWS(app, "Deutsch");

    app.tap("English");
    app.restart();
    ASSERT_SHOWS(app, "Choose Wi-Fi");

    app.run_for(2000);
    app.tap("Café Offen");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Wi-Fi connected");
    app.restart();
    ASSERT_SHOWS(app, "Wi-Fi connected");
    ASSERT_SHOWS(app, "Café Offen");
}

static void test_the_language_can_still_be_changed() {
    WifiSetup app;
    app.tap(kIconBack);
    app.tap("English");
    ASSERT_SHOWS(app, "Choose Wi-Fi");
}

static void test_lists_networks_with_the_strongest_first() {
    WifiSetup app;
    ASSERT_SHOWS(app, "Müllers Funknetz");
    TEST_ASSERT_LESS_THAN(app.position("Café Offen"), app.position("Müllers Funknetz"));
    TEST_ASSERT_LESS_THAN(app.position("Nachbar 7"), app.position("Café Offen"));
    ASSERT_SHOWS_NOT(app, "Keller");
}

static void test_a_network_with_several_access_points_appears_once() {
    WifiSetup app;
    app.platform.set_networks({{"Mesh", "example-mesh", -80}, {"Mesh", "example-mesh", -50}});
    app.tap(kIconRefresh);
    app.run_for(2000);
    const std::vector<std::string> texts = app.visible_texts();
    TEST_ASSERT_EQUAL(1, std::count(texts.begin(), texts.end(), "Mesh"));
}

static void test_the_list_can_be_reloaded() {
    WifiSetup app;
    app.platform.set_networks({{"Neuer Router", "example-pass"}});
    app.tap(kIconRefresh);
    ASSERT_SHOWS(app, "Suche nach WLANs …");
    app.run_for(2000);
    ASSERT_SHOWS(app, "Neuer Router");
    ASSERT_SHOWS_NOT(app, "Café Offen");
}

static void test_says_when_there_is_no_network() {
    WifiSetup app;
    app.platform.set_networks({});
    app.tap(kIconRefresh);
    app.run_for(2000);
    ASSERT_SHOWS(app, "Kein WLAN gefunden. Das Gerät braucht ein Netz mit 2,4 GHz.");
    ASSERT_SHOWS(app, "Anderes WLAN eintragen");
}

static void test_a_long_list_can_be_scrolled() {
    WifiSetup app;
    ASSERT_SHOWS_NOT(app, "Anderes WLAN eintragen");
    app.drag({160, 220}, {160, 60});
    app.drag({160, 220}, {160, 60});
    ASSERT_SHOWS(app, "Anderes WLAN eintragen");
}

static void test_connects_with_the_right_password() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    ASSERT_SHOWS(app, "Passwort für Müllers Funknetz");
    app.enter_password("example-pass");
    ASSERT_SHOWS(app, "Verbinde");
    app.run_for(3000);
    ASSERT_SHOWS(app, "WLAN verbunden");
    ASSERT_SHOWS(app, "Müllers Funknetz");
}

static void test_connects_to_an_open_network_without_asking() {
    WifiSetup app;
    app.tap("Café Offen");
    ASSERT_SHOWS(app, "Verbinde");
}

static void test_a_wrong_password_can_be_corrected() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.enter_password("example-pasx");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Falsches Passwort");

    app.tap("Passwort ändern");
    app.tap(kIconBackspace);
    app.enter_password("s");
    app.run_for(3000);
    ASSERT_SHOWS(app, "WLAN verbunden");
}

static void test_a_network_out_of_reach_has_its_own_message() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.platform.set_networks({});
    app.enter_password("example-pass");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Nicht erreichbar");
    ASSERT_SHOWS_NOT(app, "Falsches Passwort");

    app.platform.set_networks(neighbourhood());
    app.tap("Nochmal");
    app.run_for(3000);
    ASSERT_SHOWS(app, "WLAN verbunden");
}

static void test_a_network_that_refuses_has_its_own_message() {
    WifiSetup app;
    app.tap("Streikt");
    app.enter_password("example-broken");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Keine Verbindung");

    app.tap("Anderes WLAN");
    app.run_for(2000);
    ASSERT_SHOWS(app, "Müllers Funknetz");
}

static void test_says_when_the_network_works_but_cannot_be_stored() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.platform.set_storage_broken(true);
    app.enter_password("example-pass");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Nicht gespeichert");
    assert_layout(app);

    app.platform.set_storage_broken(false);
    app.tap("Nochmal");
    app.run_for(3000);
    ASSERT_SHOWS(app, "WLAN verbunden");
}

static void test_a_failed_attempt_is_not_stored() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.enter_password("example-wrong");
    app.run_for(3000);
    app.restart();
    ASSERT_SHOWS(app, "WLAN wählen");
}

static void test_a_hidden_network_can_be_entered() {
    WifiSetup app;
    app.drag({160, 220}, {160, 60});
    app.drag({160, 220}, {160, 60});
    app.tap("Anderes WLAN eintragen");
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Bitte den Namen eingeben");
    app.type("Keller");
    ASSERT_SHOWS(app, "Name des WLANs");
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Passwort, falls nötig, für Keller");
    app.enter_password("example-cellar");
    app.run_for(3000);
    ASSERT_SHOWS(app, "WLAN verbunden");
    ASSERT_SHOWS(app, "Keller");
}

static void test_the_password_is_hidden_until_wanted() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.type("Test1");
    app.run_for(2000);
    ASSERT_SHOWS(app, "*****");

    app.tap(kIconShow);
    ASSERT_SHOWS(app, "Test1");
    app.save("password");

    app.tap(kIconHide);
    ASSERT_SHOWS_NOT(app, "Test1");
}

static void test_impossible_passwords_are_rejected_at_once() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.enter_password("test");
    ASSERT_SHOWS(app, "Mindestens 8 Zeichen");
    app.enter_password(std::string(60, 'x'));
    ASSERT_SHOWS(app, "Höchstens 63 Zeichen");
    app.tap(kIconBackspace);
    app.tap("Verbinden");
    ASSERT_SHOWS(app, "Verbinde");
}

static void test_the_keyboard_has_every_printable_ascii_character() {
    std::string all;
    for (char c = ' '; c <= '~'; ++c) all += c;
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.tap(kIconShow);
    for (size_t start = 0; start < all.size(); start += 16) {
        const std::string part = all.substr(start, 16);
        app.type(part);
        TEST_ASSERT_TRUE_MESSAGE(app.shows(part), part.c_str());
        for (size_t i = 0; i < part.size(); ++i) app.tap(kIconBackspace);
    }
}

static void test_the_keyboard_has_umlauts_and_accents() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.tap(kIconShow);
    for (const std::string text : {"Müßiggänger", "ÄÖÜ Čapek", "Łódź", "Ørsted œuvre", "Şişli İzmir",
                                   "ĢēÞórŸ"}) {
        app.type(text);
        TEST_ASSERT_TRUE_MESSAGE(app.shows(text), text.c_str());
        for (int i = 0; i < 14; ++i) app.tap(kIconBackspace);
    }
}

static void test_shift_holds_for_one_letter_or_until_released() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.tap(kIconShow);
    for (const char* key : {kIconShift, "A", "b", kIconShift, kIconShift, "C", "D", kIconShift, "e"}) {
        app.tap(key);
    }
    ASSERT_SHOWS(app, "AbCDe");
}

static void test_english_has_its_own_layout() {
    WifiSetup app("en");
    app.tap("Müllers Funknetz");
    TEST_ASSERT_LESS_THAN(locate("z")->y, locate("y")->y);
}

static void test_the_finger_can_slide_to_the_right_key() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.tap(kIconShow);
    const lv_point_t a = *locate("a"), d = *locate("d");
    app.drag({a.x, a.y}, {d.x, d.y});
    ASSERT_SHOWS(app, "d");
}

static void test_holding_backspace_clears_the_text() {
    WifiSetup app;
    app.tap("Müllers Funknetz");
    app.tap(kIconShow);
    app.type("example");
    const lv_point_t key = *locate(kIconBackspace);
    app.platform.press({key.x, key.y});
    app.run_for(2000);
    app.platform.release();
    app.run_for(100);
    app.type("neu");
    ASSERT_SHOWS(app, "neu");
}

static void test_the_wifi_can_be_changed_later() {
    WifiSetup app;
    app.tap("Café Offen");
    app.run_for(3000);
    app.tap("WLAN ändern");
    app.run_for(2000);
    ASSERT_SHOWS(app, "Müllers Funknetz");

    // The old one remains until the new one works.
    app.tap("Müllers Funknetz");
    app.enter_password("example-wrong");
    app.run_for(3000);
    app.tap("Anderes WLAN");
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "WLAN verbunden");
    ASSERT_SHOWS(app, "Café Offen");
}

static void test_shows_when_the_connection_is_lost() {
    WifiSetup app;
    app.tap("Café Offen");
    app.run_for(3000);
    app.platform.set_networks({});
    app.run_for(100);
    ASSERT_SHOWS(app, "WLAN getrennt");
    app.platform.set_networks(neighbourhood());
    app.run_for(100);
    ASSERT_SHOWS(app, "WLAN verbunden");
}

static void test_names_in_foreign_characters_can_be_chosen() {
    WifiSetup app;
    app.platform.set_networks({{"Zuhause \xF0\x9F\x8F\xA0", "", -50}, {"\xFF\xFE defekt", "", -60}});
    app.tap(kIconRefresh);
    app.run_for(2000);
    ASSERT_SHOWS(app, "?? defekt");
    app.tap("Zuhause ?");
    app.run_for(3000);
    ASSERT_SHOWS(app, "WLAN verbunden");
}

static void test_every_page_fits_in_both_languages() {
    for (const std::string language : {"de", "en"}) {
        const bool german = language == "de";
        const auto go = [&](WifiSetup& app, const char* de, const char* en) {
            app.tap(german ? de : en);
        };
        {
            WifiSetup app(language);
            app.tap(kIconRefresh);
            app.save(language + "-scanning");
            app.platform.set_networks({});
            app.run_for(2000);
            app.save(language + "-empty");
            go(app, "Anderes WLAN eintragen", "Enter another network");
            app.type("Kell");
            app.save(language + "-ssid");
        }
        WifiSetup app(language);
        app.save(language + "-networks");
        app.tap("Müllers Funknetz");
        app.type("example-wrong");
        app.run_for(2000);
        app.save(language + "-letters");
        for (const char* page : {"123", "#=<", "äöé", "1/3", "2/3"}) {
            app.tap(page);
            app.save(language + "-keys-" + (*page == '#' ? "symbols" : page[1] == '/' ? std::string(1, page[0]) : page));
        }
        app.tap("abc");
        const lv_point_t key = *locate("g");
        app.platform.press({key.x, key.y});
        app.run_for(100);
        app.platform.save_png(".pio/screenshots/setup-" + language + "-pressed.png");
        app.platform.release();
        app.run_for(100);
        app.tap(kIconBackspace);
        go(app, "Verbinden", "Connect");
        app.run_for(1000);
        app.save(language + "-connecting");
        app.run_for(3000);
        app.save(language + "-wrong-password");
        go(app, "Anderes WLAN", "Other network");
        app.run_for(2000);
        app.tap("Streikt");
        app.type("example-broken");
        go(app, "Verbinden", "Connect");
        app.run_for(3000);
        app.save(language + "-failed");
        app.platform.set_networks({});
        go(app, "Nochmal", "Try again");
        app.run_for(3000);
        app.save(language + "-not-found");
        app.platform.set_networks(neighbourhood());
        go(app, "Anderes WLAN", "Other network");
        app.run_for(2000);
        app.tap("Café Offen");
        app.run_for(3000);
        app.save(language + "-connected");
        app.platform.set_networks({});
        app.run_for(100);
        app.save(language + "-offline");
    }
}

static void test_screen_can_be_saved_as_an_image() {
    AppDriver app(std::nullopt, "", "");
    const std::string path = ".pio/screenshots/setup-language.png";
    std::filesystem::create_directories(".pio/screenshots");
    std::filesystem::remove(path);

    TEST_ASSERT_TRUE(app.platform.save_png(path));

    std::ifstream file(path, std::ios::binary);
    char header[24] = {};
    file.read(header, sizeof header);
    TEST_ASSERT_EQUAL_MEMORY("\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR\0\0\x01\x40\0\0\0\xf0", header, 24);
}

void run_setup_tests() {
    RUN_TEST(test_a_new_device_asks_for_the_language_first);
    RUN_TEST(test_after_a_restart_the_setup_goes_on_where_it_was);
    RUN_TEST(test_the_language_can_still_be_changed);
    RUN_TEST(test_lists_networks_with_the_strongest_first);
    RUN_TEST(test_a_network_with_several_access_points_appears_once);
    RUN_TEST(test_the_list_can_be_reloaded);
    RUN_TEST(test_says_when_there_is_no_network);
    RUN_TEST(test_a_long_list_can_be_scrolled);
    RUN_TEST(test_connects_with_the_right_password);
    RUN_TEST(test_connects_to_an_open_network_without_asking);
    RUN_TEST(test_a_wrong_password_can_be_corrected);
    RUN_TEST(test_a_network_out_of_reach_has_its_own_message);
    RUN_TEST(test_a_network_that_refuses_has_its_own_message);
    RUN_TEST(test_says_when_the_network_works_but_cannot_be_stored);
    RUN_TEST(test_a_failed_attempt_is_not_stored);
    RUN_TEST(test_a_hidden_network_can_be_entered);
    RUN_TEST(test_the_password_is_hidden_until_wanted);
    RUN_TEST(test_impossible_passwords_are_rejected_at_once);
    RUN_TEST(test_the_keyboard_has_every_printable_ascii_character);
    RUN_TEST(test_the_keyboard_has_umlauts_and_accents);
    RUN_TEST(test_shift_holds_for_one_letter_or_until_released);
    RUN_TEST(test_english_has_its_own_layout);
    RUN_TEST(test_the_finger_can_slide_to_the_right_key);
    RUN_TEST(test_holding_backspace_clears_the_text);
    RUN_TEST(test_the_wifi_can_be_changed_later);
    RUN_TEST(test_shows_when_the_connection_is_lost);
    RUN_TEST(test_names_in_foreign_characters_can_be_chosen);
    RUN_TEST(test_every_page_fits_in_both_languages);
    RUN_TEST(test_screen_can_be_saved_as_an_image);
}
