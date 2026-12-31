// Settings: the list at the display and the web page at home.

#include "../support/app_driver.h"
#include "../support/responses.h"

#include <filesystem>
#include <set>

using namespace tonnenticker;

namespace {

const std::time_t kNow = utc(2027, 1, 4, 11, 0);
constexpr char kHost[] = "tonnenticker.local";
constexpr char kTownHall[] =
    "{\"street\":\"Am Markt\",\"houseNumber\":\"21\",\"zip\":\"28195\",\"city\":\"Bremen\","
    "\"country\":\"DE\"}";
constexpr char kNewAddress[] =
    "{\"country\":\"AT\",\"zip\":\"8010\",\"city\":\"Graz\",\"street\":\"Hauptplatz\","
    "\"house_number\":\"1\"}";
const Point kFreeSpot{160, 60};

// Set up and at the main screen, online.
struct Home : AppDriver {
    explicit Home(const std::string& language = "de", std::time_t now = kNow)
        : AppDriver(now, bremen(), language) {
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

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void assert_contains(const std::string& text, const std::string& part) {
    TEST_ASSERT_TRUE_MESSAGE(contains(text, part), ("Missing " + part + " in " + text).c_str());
}

void assert_contains_not(const std::string& text, const std::string& part) {
    TEST_ASSERT_FALSE_MESSAGE(contains(text, part), ("Unexpected " + part + " in " + text).c_str());
}

std::string other_than(const std::string& pin) { return pin == "123456" ? "654321" : "123456"; }

}  // namespace

static void test_the_display_shows_where_the_page_is_and_a_pin() {
    for (const std::string language : {"de", "en"}) {
        Home app(language);
        app.save(language + "-main");
        app.tap(kFreeSpot);
        app.save(language + "-display");
        ASSERT_SHOWS(app, "http://tonnenticker.local");
        ASSERT_SHOWS(app, "http://192.0.2.17");
        TEST_ASSERT_EQUAL(6, app.pin().size());
        app.tap(kIconBack);
        TEST_ASSERT_TRUE(app.shows(language == "en" ? "Wednesday" : "Mittwoch"));
    }
}

static void test_the_settings_open_from_the_reminder_but_not_with_done() {
    Home app("de", utc(2027, 1, 5, 18, 0));
    app.save("reminder");
    app.tap("Abholung erledigt");
    TEST_ASSERT_EQUAL_STRING("", app.pin().c_str());
    app.tap("Erledigt");
    ASSERT_SHOWS(app, "Abholung erledigt");
    app.run_for(1100);  // not the second tap of a double tap
    app.tap(kIconSettings);
    TEST_ASSERT_EQUAL(6, app.pin().size());
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Abholung erledigt");
}

static void test_the_settings_close_by_themselves() {
    Home app;
    app.new_pin();
    app.run_for(100 * 1000);
    app.tap(Point{160, 20});  // means nothing, but somebody is there
    app.run_for(100 * 1000);
    ASSERT_SHOWS(app, "Einstellungen");
    app.run_for(25 * 1000);
    ASSERT_SHOWS(app, "Mittwoch");
}

static void test_the_browser_does_not_disturb_the_question_whether_to_erase_everything() {
    Home app;
    app.log_in();
    const std::string pin = app.new_pin();
    app.tap("Auf Werkseinstellungen zurücksetzen");
    app.post("/settings", "{\"color_5\":\"#ff0000\"}");
    ASSERT_SHOWS(app, "Alles entfernen");
    app.token.clear();
    TEST_ASSERT_FALSE(Home::token_in(app.try_pin(pin)).empty());
    app.run_for(100);
    ASSERT_SHOWS(app, "Alles entfernen");
    app.tap("Abbrechen");
    TEST_ASSERT_EQUAL(6, app.pin().size());
    TEST_ASSERT_TRUE(pin != app.pin());
}

static void test_the_browser_does_not_disturb_a_change_of_the_wifi() {
    for (const bool good : {true, false}) {
        Home app;
        app.log_in();
        app.tap(kFreeSpot);
        if (!good) app.dates = {{400}};
        app.post("/address", kNewAddress);
        assert_contains(app.get("/state"), "\"checking\":true");
        app.tap("WLAN ändern");
        assert_contains(app.get("/state"), "\"checking\":true");
        app.run_for(2000);
        assert_contains(app.get("/state"), "\"checking\":false");
        app.tap("Beispielnetz");
        app.type("example-");
        app.post("/settings", "{\"color_5\":\"#ff0000\"}");
        app.run_for(100);
        assert_contains(app.post("/address", kNewAddress), "\"problem\"");  // one after the other
        app.type("pass");
        app.tap("Verbinden");
        app.run_for(3000);
        ASSERT_SHOWS(app, "Mittwoch");
        TEST_ASSERT_GREATER_THAN(500, count_color(app, 0xFF0000, {0, 60, kScreenWidth, 90}));
        assert_contains(app.get("/settings"), good ? "Graz" : "Bremen");  // still logged in
    }
}

static void test_a_check_keeps_its_number_while_the_display_connects() {
    for (const bool key : {false, true}) {
        for (const bool good : {true, false}) {
            Home app;
            app.log_in();
            app.platform.set_answer_time(20000);
            if (!good) app.dates = {{key ? 401 : 400}};
            const std::string started = key ? app.post("/api-key", "{\"key\":\"example-key\"}")
                                            : app.post("/address", kNewAddress);
            assert_contains(started, "\"attempt\":\"1\"");
            app.tap(kFreeSpot);
            app.tap("WLAN ändern");
            app.run_for(2000);
            app.tap("Beispielnetz");
            app.type("example-pass");
            app.tap("Verbinden");
            app.run_for(3000);
            ASSERT_SHOWS(app, "Mittwoch");  // connected
            std::string state = app.get("/state");
            assert_contains(state, "\"attempt\":\"1\"");
            assert_contains(state, "\"checking\":true");
            app.run_for(15000);
            state = app.get("/state");
            assert_contains(state, "\"checking\":false");
            assert_contains(state, "\"attempt\":\"1\"");
            assert_contains(state, good ? "\"saved\":\"1\"" : "\"saved\":\"0\"");
            TEST_ASSERT_EQUAL(!good, contains(state, "\"failure\""));
        }
    }
}

static void test_a_factory_reset_ends_logins_and_erases_the_settings() {
    Home app;
    app.log_in();
    app.post("/settings", "{\"color_5\":\"#ff0000\"}");
    app.post("/api-key", "{\"key\":\"example-key\"}");
    app.run_for(1500);
    TEST_ASSERT_FALSE(app.stored("settings").empty());
    TEST_ASSERT_FALSE(app.stored("api_key").empty());
    app.tap(kFreeSpot);
    app.tap("Auf Werkseinstellungen zurücksetzen");
    app.hold("Zum Löschen drei Sekunden halten", 3300);
    ASSERT_SHOWS(app, "English");
    for (const char* key : {"settings", "api_key", "address", "response"}) {
        TEST_ASSERT_TRUE_MESSAGE(app.stored(key).empty(), key);
    }
    app.platform.store_wifi("Beispielnetz");  // somebody else sets it up again
    app.run_for(1000);
    TEST_ASSERT_TRUE(app.platform.home_address().has_value());
    TEST_ASSERT_FALSE(app.allowed(app.token));
}

static void test_without_a_connection_there_is_no_address() {
    Home app;
    app.platform.set_online(false);
    app.tap(kFreeSpot);
    app.save("offline");
    ASSERT_SHOWS(app, "WLAN getrennt");
    TEST_ASSERT_EQUAL_STRING("", app.pin().c_str());
    app.platform.set_online(true);
    app.run_for(100);
    ASSERT_SHOWS(app, "http://tonnenticker.local");
}

static void test_the_list_stays_where_it_is_when_the_connection_comes_back() {
    Home app;
    app.platform.set_online(false);
    app.tap(kFreeSpot);
    ASSERT_SHOWS(app, "WLAN getrennt");
    const int row = locate("WLAN ändern")->y;
    app.press("WLAN ändern");
    app.run_for(50);
    app.platform.set_online(true);
    app.run_for(100);
    app.platform.release();
    app.run_for(2000);
    ASSERT_SHOWS(app, "WLAN wählen");
    app.tap(kIconBack);
    app.tap(kFreeSpot);
    ASSERT_SHOWS(app, "http://tonnenticker.local");
    TEST_ASSERT_EQUAL(row, locate("WLAN ändern")->y);
}

static void test_each_visit_brings_another_pin() {
    Home app;
    std::set<std::string> pins;
    for (int i = 0; i < 5; ++i) pins.insert(app.new_pin());
    TEST_ASSERT_EQUAL(5, pins.size());
}

static void test_nothing_can_be_read_or_changed_without_the_pin() {
    Home app;
    const std::string before = app.stored("settings");
    for (const std::string authorization : {"", "Bearer ", "Bearer 00000000000000000000000000000000"}) {
        for (const char* target : {"/settings", "/state", "/countries", "/places", "/streets", "/no"}) {
            WebRequest request{"GET", target, kHost};
            request.authorization = authorization;
            const WebResponse response = app.ask(request);
            TEST_ASSERT_EQUAL_MESSAGE(401, response.status, target);
            TEST_ASSERT_EQUAL_STRING("", response.body.c_str());
        }
        for (const char* target : {"/settings", "/address", "/api-key", "/save-anyway", "/places",
                                   "/streets", "/logout", "/no"}) {
            WebRequest request = Home::to_post(target, "{\"language\":\"en\",\"key\":\"\"}");
            request.authorization = authorization;
            const WebResponse response = app.ask(request);
            TEST_ASSERT_EQUAL_MESSAGE(401, response.status, target);
            TEST_ASSERT_EQUAL_STRING("", response.body.c_str());
        }
    }
    // What everybody can read says nothing about this device.
    app.new_pin();
    for (const char* target : {"/hello", "/texts/de", "/texts/en"}) {
        const std::string text = app.get(target);
        for (const std::string& secret : {std::string("Markt"), std::string("28195"),
                                         std::string("2027"), app.pin()}) {
            assert_contains_not(text, secret);
        }
    }
    TEST_ASSERT_TRUE(app.ask({"GET", "/", kHost}).file.size() > 1000);
    TEST_ASSERT_EQUAL_STRING(before.c_str(), app.stored("settings").c_str());
    ASSERT_SHOWS(app, "Einstellungen");
}

static void test_the_pin_opens_the_page_once() {
    Home app;
    const std::string pin = app.new_pin();
    const std::string answer = app.try_pin(pin);
    app.token = Home::token_in(answer);
    assert_contains_not(answer, pin);
    app.run_for(200);
    ASSERT_SHOWS(app, "Mittwoch");  // the PIN is gone from the display
    const std::string settings = app.get("/settings");
    assert_contains(settings, "\"street\":\"Am Markt\"");
    assert_contains(settings, "\"reminder_start\":\"15:00\"");
    assert_contains(settings, "{\"name\":\"Papier\",\"color\":\"#1f6fd6\",\"here\":true,\"hidden\":false}");
    assert_contains(settings, "{\"name\":\"Altglas\",\"color\":\"#12a5a0\",\"here\":false,\"hidden\":false}");
    assert_contains_not(settings, pin);
    app.token.clear();
    assert_contains(app.try_pin(pin), "Diese PIN gilt nicht mehr");
}

static void test_a_pin_expires() {
    Home app;
    const std::string pin = app.new_pin();
    app.tap(kIconBack);  // it can be typed in another room
    app.pass_hours(9.0 / 60);
    const std::string wrong = app.try_pin(other_than(pin));
    assert_contains(wrong, "Falsche PIN");
    app.pass_hours(2.0 / 60);
    assert_contains(app.try_pin(pin), "Diese PIN gilt nicht mehr");
}

static void test_wrong_pins_slow_down_only_whoever_guesses() {
    Home app;
    const std::string pin = app.new_pin();
    app.tap(kIconBack);
    for (const int wait : {2, 4, 8, 16, 32, 60, 60}) {
        assert_contains(app.try_pin(other_than(pin), 7), "in " + std::to_string(wait) + " Sekunden");
        app.run_for((wait - 1) * 1000);
        // Too early, so not even the right one counts, and asking does not make it longer.
        assert_contains(app.try_pin(pin, 7), "in 1 Sekunden");
        app.run_for(1000);
    }
    TEST_ASSERT_EQUAL(32, Home::token_in(app.try_pin(pin, 8)).size());

    // Whoever goes to the display gets in, however many tries there have been.
    const std::string next = app.new_pin();
    for (uint32_t peer = 1; peer <= 40; ++peer) app.try_pin(other_than(next), peer);
    // Too many. Waiting would not help, so it says what does.
    const std::string refusal = app.try_pin(next, 41);
    assert_contains(refusal, "neue PIN");
    assert_contains_not(refusal, "Sekunden");
    assert_contains(app.try_pin(other_than(next), 5), "Sekunden");
    TEST_ASSERT_EQUAL(32, Home::token_in(app.try_pin(app.new_pin(), 7)).size());
}

static void test_a_login_ends_after_an_hour_a_restart_or_on_request() {
    Home app;
    app.log_in();
    const std::string first = app.token;
    app.pass_hours(0.5);
    app.token.clear();
    app.log_in();
    const std::string second = app.token;
    TEST_ASSERT_FALSE(first == second);
    TEST_ASSERT_TRUE(app.allowed(first));
    app.pass_hours(0.6);
    TEST_ASSERT_FALSE(app.allowed(first));
    TEST_ASSERT_TRUE(app.allowed(second));
    app.post("/logout", "{}");
    TEST_ASSERT_FALSE(app.allowed(second));

    app.token.clear();
    app.log_in();
    const std::string third = app.token;
    const std::string session = app.get("/hello");
    app.restart();
    TEST_ASSERT_FALSE(app.allowed(third));
    TEST_ASSERT_FALSE(app.get("/hello") == session);

    // At most two at a time
    std::vector<std::string> tokens;
    for (int i = 0; i < 3; ++i) {
        app.token.clear();
        app.log_in();
        tokens.push_back(app.token);
    }
    TEST_ASSERT_FALSE(app.allowed(tokens[0]));
    TEST_ASSERT_TRUE(app.allowed(tokens[1]) && app.allowed(tokens[2]));
}

static void test_requests_from_foreign_pages_are_refused() {
    Home app;
    app.log_in();
    const std::string json = "{\"language\":\"en\"}";
    const std::string own = std::string("http://") + kHost;
    for (const WebRequest& request : std::vector<WebRequest>{
             {"POST", "/settings", kHost, "http://example.com", "application/json", json},
             {"POST", "/settings", kHost, "null", "application/json", json},
             {"POST", "/settings", kHost, "", "application/json", json},
             {"POST", "/settings", kHost, "http://192.0.2.17", "application/json", json},
             {"POST", "/settings", kHost, own + ".example.com", "application/json", json},
             {"POST", "/settings", kHost, own, "text/plain", json},
             {"POST", "/settings", kHost, own, "application/x-www-form-urlencoded", json},
             // Its name suddenly leads here
             {"POST", "/settings", "example.com", "http://example.com", "application/json", json},
             {"GET", "/settings", "example.com"},
             {"GET", "/", "example.com"},
             {"GET", "/hello", "example.com"},
             {"GET", "/hello", ""},
             {"GET", "/hello", "192.0.2.18"},
             {"GET", "/hello", "tonnenticker-2.local"},
             {"GET", "/hello", "4.3.2.1"}}) {
        TEST_ASSERT_EQUAL_MESSAGE(403, app.ask(request).status, (request.host + request.origin).c_str());
    }
    ASSERT_SHOWS(app, "Mittwoch");
    TEST_ASSERT_EQUAL(200, app.ask({"POST", "/settings", "192.0.2.17", "http://192.0.2.17",
                                    "application/json", json}).status);
    ASSERT_SHOWS(app, "Wednesday");
}

static void test_changes_show_at_once_and_survive_a_restart() {
    Home app("de", utc(2027, 1, 5, 18, 0));  // paper and recyclables tomorrow
    ASSERT_SHOWS(app, "Heute rausstellen");
    app.log_in();
    ASSERT_SHOWS(app, "Heute rausstellen");
    app.post("/settings", "{\"color_5\":\"#ff0000\",\"hidden_6\":\"1\",\"led_brightness\":\"40\"}");
    for (int round = 0; round < 2; ++round) {
        app.save("changed-" + std::to_string(round));
        ASSERT_SHOWS(app, "Papier");
        ASSERT_SHOWS_NOT(app, "Wertstoff");
        TEST_ASSERT_GREATER_THAN(1000, count_color(app, 0xFF0000, {0, 60, kScreenWidth, 90}));
        int brightest = 0;
        for (int i = 0; i < 100; ++i) {
            app.run_for(50);
            brightest = std::max<int>(brightest, app.platform.led().red);
            TEST_ASSERT_EQUAL(0, app.platform.led().green + app.platform.led().blue);
        }
        TEST_ASSERT_INT_WITHIN(12, 102, brightest);
        app.restart();
    }

    app.token.clear();
    app.log_in();
    app.post("/settings", "{\"reminder_start\":\"19:30\"}");
    app.post("/settings", "{\"language\":\"en\"}");
    ASSERT_SHOWS(app, "Tomorrow");
    TEST_ASSERT_EQUAL(0, app.platform.led().red);
    assert_contains(app.get("/settings"), "\"reminder_start\":\"19:30\"");
    app.restart();
    ASSERT_SHOWS(app, "Tomorrow");
    app.set_time(utc(2027, 1, 5, 18, 31));
    ASSERT_SHOWS(app, "Put out today");
    app.token.clear();
    app.log_in();
    app.post("/settings", "{\"hidden_6\":\"0\",\"reminder_end\":\"00:00\"}");
    ASSERT_SHOWS(app, "Recyclables");
}

static void test_a_change_closes_the_settings_at_the_display() {
    Home app;
    app.log_in();
    app.new_pin();
    app.post("/settings", "{\"language\":\"en\"}");
    ASSERT_SHOWS(app, "Wednesday");
}

static void test_a_wrong_setting_changes_nothing() {
    Home app;
    app.log_in();
    const std::string before = app.get("/settings");
    for (const std::string wrong :
         {"\"reminder_start\":\"24:00\"", "\"reminder_start\":\"9:00\"", "\"reminder_end\":\"12:60\"",
          "\"reminder_end\":\"\"", "\"led_brightness\":\"101\"", "\"led_brightness\":\"-1\"",
          "\"led_brightness\":\"5x\"", "\"color_5\":\"red\"", "\"color_5\":\"#12345g\"",
          "\"color_5\":\"#-12345\"", "\"color_15\":\"#123456\"", "\"color_\":\"#123456\"",
          "\"hidden_5\":\"yes\"", "\"hidden_99\":\"1\"", "\"language\":\"fr\"", "\"other\":\"1\""}) {
        const std::string answer = app.post("/settings", "{\"color_4\":\"#111111\"," + wrong + "}");
        assert_contains(answer, "\"problem\"");
        TEST_ASSERT_EQUAL_STRING_MESSAGE(before.c_str(), app.get("/settings").c_str(), wrong.c_str());
    }
    TEST_ASSERT_EQUAL(400, app.ask(Home::to_post("/settings", "{\"color_4\":1}")).status);
    app.platform.set_storage_broken(true);
    assert_contains(app.post("/settings", "{\"color_4\":\"#111111\"}"), "Speicher");
    TEST_ASSERT_EQUAL_STRING(before.c_str(), app.get("/settings").c_str());
}

static void test_the_address_changes_only_if_there_are_dates() {
    Home app;
    app.log_in();
    assert_contains(app.post("/address", "{\"country\":\"DE\",\"zip\":\"1\"}"), "Postleitzahl");
    TEST_ASSERT_EQUAL(0, app.requests.size());

    app.dates = {{400}};
    assert_contains(app.post("/address", kNewAddress), "\"checking\":true");
    assert_contains(app.post("/address", kNewAddress), "beschäftigt");
    app.run_for(1500);
    assert_contains(app.get("/state"), "Adresse unbekannt");
    TEST_ASSERT_EQUAL_STRING(kTownHall, app.stored("address").c_str());
    assert_contains(app.get("/settings"), "Am Markt");
    ASSERT_SHOWS(app, "Mittwoch");

    app.dates = {{200}, response({{"paper", {"2027-01-05"}}})};
    app.post("/address", kNewAddress);
    app.run_for(1500);
    assert_contains_not(app.get("/state"), "failure");
    ASSERT_SHOWS(app, "Morgen");
    app.restart();
    app.run_for(1500);
    ASSERT_SHOWS(app, "Morgen");
    app.token.clear();
    app.log_in();
    assert_contains(app.get("/settings"), "Hauptplatz");
}

static void test_an_address_without_dates_can_be_saved_anyway() {
    Home app;
    app.log_in();
    app.dates = {{404}};
    const std::string state = app.post("/address", kNewAddress);
    app.run_for(1500);
    assert_contains(app.get("/state"), "\"save_anyway\":true");
    assert_contains(app.post("/save-anyway", "{\"attempt\":\"77\"}"), "\"problem\"");
    TEST_ASSERT_EQUAL_STRING(kTownHall, app.stored("address").c_str());
    app.post("/save-anyway", "{\"attempt\":\"1\"}");
    app.run_for(200);
    assert_contains(app.stored("address"), "Hauptplatz");
    ASSERT_SHOWS(app, "Noch keine neuen Termine veröffentlicht");
}

// In another time zone. Organic waste tomorrow, where paper and recyclables were due before.
constexpr char kLisbon[] =
    "{\"country\":\"PT\",\"zip\":\"1100-365\",\"city\":\"Lisboa\",\"street\":\"Praça do Município\","
    "\"house_number\":\"1\",\"zone\":\"Lisboa, Porto, Funchal\"}";

// Set up in Bremen, with the collection tomorrow done. The dates depend on the address.
struct Moving : Home {
    const std::string lisbon_dates = response({Dates{"bio", {"2027-01-06"}}});

    Moving() : Home("de", utc(2027, 1, 5, 18, 0)) {
        platform.set_server([this](const HttpRequest& request) {
            requests.push_back(request);
            const bool lisbon = request.json.find("Lisboa") != std::string::npos;
            return PcPlatform::Answer{{200}, lisbon ? lisbon_dates : bremen()};
        });
        tap("Abholung erledigt");
        run_for(1100);
        log_in();
    }
    bool moved() { return stored("address").find("Lisboa") != std::string::npos; }
    // What is stored must belong to one of the two addresses, whichever it is.
    void assert_consistent(const std::string& message) {
        if (!moved()) return;
        const bool rest = stored("response").find("paper") != std::string::npos ||
                          !stored("done").empty() || stored("address").find("WET0") == std::string::npos;
        TEST_ASSERT_FALSE_MESSAGE(rest, message.c_str());
    }
};

static void test_a_power_cut_never_mixes_two_addresses() {
    bool finished = false;
    for (int writes = 0; !finished; ++writes) {
        TEST_ASSERT_LESS_THAN(20, writes);
        Moving app;
        const std::string message = "power cut after writes: " + std::to_string(writes);
        app.platform.cut_power_after(writes);
        app.post("/address", kLisbon);
        app.run_for(1500);
        app.assert_consistent(message);
        const bool moved = app.moved();
        finished = moved && !app.stored("fetch").empty();
        app.platform.set_online(false);
        app.restart();
        TEST_ASSERT_TRUE_MESSAGE(!moved || !app.shows("Papier"), message.c_str());
        app.platform.set_online(true);
        app.pass_hours(0.1);
        TEST_ASSERT_TRUE_MESSAGE(app.shows("Heute rausstellen") || !moved, message.c_str());
        TEST_ASSERT_TRUE_MESSAGE(app.shows(moved ? "Bio" : "Papier"), message.c_str());
    }
}

static void test_a_failed_write_keeps_the_address() {
    int failures = 0;
    for (int number = 0; number < 5; ++number) {
        Moving app;
        const std::string message = "failed write: " + std::to_string(number);
        app.platform.fail_write(number);
        app.post("/address", kLisbon);
        app.run_for(1500);
        app.assert_consistent(message);
        const bool reported = app.get("/state").find("\"failure\"") != std::string::npos;
        TEST_ASSERT_EQUAL_MESSAGE(!app.moved(), reported, message.c_str());
        TEST_ASSERT_TRUE_MESSAGE(app.shows(app.moved() ? "Bio" : "Papier"), message.c_str());
        failures += reported;
    }
    TEST_ASSERT_EQUAL(5, failures);
}

static void test_another_address_has_nothing_done_yet() {
    Home app("de", utc(2027, 1, 5, 18, 0));
    app.tap("Abholung erledigt");
    app.run_for(1100);
    app.log_in();
    app.post("/api-key", "{\"key\":\"first-example-key\"}");
    app.run_for(1500);
    ASSERT_SHOWS(app, "Erledigt");  // the same collection as before

    app.post("/address", kNewAddress);  // paper is due on the same day there
    app.run_for(1500);
    ASSERT_SHOWS(app, "Heute rausstellen");
    app.restart();
    ASSERT_SHOWS(app, "Heute rausstellen");
}

static void test_without_the_time_the_old_dates_vanish_with_the_old_address() {
    Moving app;
    app.set_time(std::nullopt);
    app.post("/address", kLisbon);
    app.run_for(1500);
    TEST_ASSERT_TRUE(app.moved());
    ASSERT_SHOWS_NOT(app, "Papier");
    app.set_time(utc(2027, 1, 5, 18, 0));
    app.run_for(1500);
    ASSERT_SHOWS(app, "Bio");
    ASSERT_SHOWS(app, "Heute rausstellen");
}

static void test_a_stale_save_anyway_is_refused() {
    Home app;
    app.log_in();
    const std::string first = app.token;
    app.token.clear();
    app.log_in();
    const std::string second = app.token;
    app.dates = {{404}};
    app.token = first;
    app.post("/address", kNewAddress);
    app.run_for(1500);
    app.token = second;
    app.post("/address", kLisbon);
    app.run_for(1500);

    app.token = first;
    assert_contains(app.post("/save-anyway", "{\"attempt\":\"1\"}"), "\"problem\":\"Inzwischen");
    TEST_ASSERT_EQUAL_STRING(kTownHall, app.stored("address").c_str());
    app.token = second;
    assert_contains_not(app.post("/save-anyway", "{\"attempt\":\"2\"}"), "problem");
    assert_contains(app.stored("address"), "Lisboa");
    // There is nothing left to save.
    assert_contains(app.post("/save-anyway", "{\"attempt\":\"2\"}"), "\"problem\"");
}

static void test_an_answer_with_only_past_dates_erases_nothing() {
    Home app;
    app.log_in();
    const std::string before = app.stored("response");
    const std::string same =
        "{\"country\":\"DE\",\"zip\":\"28195\",\"city\":\"Bremen\",\"street\":\"Am Markt\","
        "\"house_number\":\"21\"}";
    app.dates = {{200}, response({{"paper", {"2026-12-01"}}})};
    app.post("/api-key", "{\"key\":\"first-example-key\"}");
    app.run_for(1500);
    TEST_ASSERT_EQUAL_STRING("first-example-key", app.stored("api_key").c_str());
    ASSERT_SHOWS(app, "Mittwoch");
    app.post("/address", same);
    app.run_for(1500);
    assert_contains(app.get("/state"), "\"saved\":\"2\"");
    ASSERT_SHOWS(app, "Mittwoch");
    TEST_ASSERT_EQUAL_STRING(before.c_str(), app.stored("response").c_str());
    app.restart();
    ASSERT_SHOWS(app, "Mittwoch");

    app.token.clear();
    app.log_in();
    app.post("/address", kNewAddress);  // the dates of another one are no better than none
    app.run_for(1500);
    ASSERT_SHOWS(app, "Noch keine neuen Termine veröffentlicht");
    TEST_ASSERT_TRUE(app.stored("response").find("2027") == std::string::npos);
}

// Every way in which a failure can vanish before its own page has seen it
static void test_only_the_attempt_that_was_saved_counts_as_saved() {
    Home app;
    app.log_in();
    const std::string first = app.token;
    app.token.clear();
    app.log_in();
    const std::string second = app.token;
    app.dates = {{400}};
    app.token = first;
    assert_contains(app.post("/address", kNewAddress), "\"attempt\":\"1\"");
    app.run_for(1500);
    assert_contains(app.get("/state"), "\"saved\":\"0\"");
    app.token = second;
    assert_contains(app.post("/remove-api-key", "{}"), "\"attempt\":\"2\"");
    app.token = first;
    assert_contains(app.get("/state"), "\"saved\":\"2\"");

    app.dates = {{404}};
    app.post("/address", kNewAddress);
    app.run_for(1500);
    app.platform.set_storage_broken(true);
    app.post("/save-anyway", "{\"attempt\":\"3\"}");
    assert_contains(app.get("/state"), "\"saved\":\"2\"");
    app.platform.set_storage_broken(false);
    app.post("/address", kNewAddress);
    app.run_for(1500);
    assert_contains(app.post("/save-anyway", "{\"attempt\":\"4\"}"), "\"saved\":\"4\"");
}

static Color brightest(AppDriver& app) {
    Color most{0, 0, 0};
    for (int i = 0; i < 140; ++i) {
        app.run_for(50);
        const Color now = app.platform.led();
        most = {std::max(most.red, now.red), std::max(most.green, now.green), std::max(most.blue, now.blue)};
    }
    return most;
}

static void test_the_led_goes_on_while_the_settings_are_open() {
    Home app("de", utc(2027, 1, 5, 13, 59, 40));  // the reminder begins at 15:00 in Bremen
    app.new_pin();
    TEST_ASSERT_EQUAL(0, brightest(app).blue);
    app.run_for(15 * 1000);
    TEST_ASSERT_GREATER_THAN(100, brightest(app).blue);
    ASSERT_SHOWS(app, "Einstellungen");

    app.set_time(utc(2027, 1, 6, 10, 59, 40));  // and ends at 12:00 the day after
    TEST_ASSERT_GREATER_THAN(100, brightest(app).blue);
    app.run_for(15 * 1000);
    const Color after = brightest(app);
    TEST_ASSERT_EQUAL(0, after.red + after.green + after.blue);
    ASSERT_SHOWS(app, "Einstellungen");
}

static void test_the_led_follows_the_address_while_the_settings_are_open() {
    Moving app;
    app.new_pin();
    TEST_ASSERT_EQUAL(0, brightest(app).green);  // done
    app.post("/address", kLisbon);
    app.run_for(1500);
    const Color bio = brightest(app);
    TEST_ASSERT_GREATER_THAN(100, bio.green);
    TEST_ASSERT_GREATER_THAN(bio.blue, bio.green);

    // Nothing is due tomorrow at the next one.
    app.platform.set_server([](const HttpRequest&) {
        return PcPlatform::Answer{{200}, response({Dates{"paper", {"2027-01-20"}}})};
    });
    app.post("/address", kNewAddress);
    app.run_for(1500);
    TEST_ASSERT_EQUAL(0, brightest(app).green);
    ASSERT_SHOWS(app, "Einstellungen");
}

static void test_the_language_is_saved_or_nothing_changes() {
    Home app;
    app.log_in();
    const std::string both = "{\"language\":\"en\",\"led_brightness\":\"40\"}";
    assert_contains(app.post("/settings", both), "\"problem\"");  // two writes, so not at once
    assert_contains(app.get("/settings"), "\"led_brightness\":100");
    app.platform.set_storage_broken(true);
    assert_contains(app.post("/settings", "{\"language\":\"en\"}"), "Speicher");
    assert_contains(app.get("/settings"), "\"language\":\"de\"");
    ASSERT_SHOWS(app, "Mittwoch");
}

static void test_saving_the_same_address_keeps_what_is_known() {
    Home app("de", utc(2027, 1, 5, 18, 0));
    app.tap("Abholung erledigt");
    app.run_for(1100);
    app.log_in();
    const std::string same =
        "{\"country\":\"DE\",\"zip\":\"28195\",\"city\":\"Bremen\",\"street\":\"Am Markt\","
        "\"house_number\":\"21\"}";
    app.post("/address", same);
    app.run_for(1500);
    ASSERT_SHOWS(app, "Erledigt");
    app.dates = {{404}};
    app.post("/address", same);
    app.run_for(1500);
    app.post("/save-anyway", "{\"attempt\":\"2\"}");
    app.run_for(200);
    ASSERT_SHOWS(app, "Papier");
}

static void test_only_a_working_api_key_is_saved_and_none_is_ever_shown() {
    Home app;
    app.log_in();
    assert_contains(app.get("/settings"), "\"api_key\":false");
    for (const char* wrong : {"short", "with a blank", "line\\nbreak", "umlaut-ä-key"}) {
        assert_contains(app.post("/api-key", std::string("{\"key\":\"") + wrong + "\"}"),
                        "So sieht kein API-Key aus");
    }
    TEST_ASSERT_EQUAL(0, app.requests.size());

    app.post("/api-key", "{\"key\":\" first-example-key \"}");
    app.run_for(1500);
    TEST_ASSERT_EQUAL_STRING("ApiKey first-example-key", app.requests.back().authorization.c_str());
    assert_contains(app.get("/settings"), "\"api_key\":true");

    for (const auto& [status, reason] : std::vector<std::pair<int, std::string>>{
             {401, "API-Key falsch"}, {429, "Zu viele Anfragen"}, {500, "Dienst fehlerhaft"}, {0, "Kein Internet"}}) {
        app.dates = {{status}};
        app.post("/api-key", "{\"key\":\"second-example-key\"}");
        app.run_for(1500);
        TEST_ASSERT_EQUAL_STRING("ApiKey second-example-key", app.requests.back().authorization.c_str());
        assert_contains(app.get("/state"), reason);
        TEST_ASSERT_EQUAL_STRING("first-example-key", app.stored("api_key").c_str());
    }
    ASSERT_SHOWS(app, "Mittwoch");
    // The one stored goes with a new address, not the one refused.
    app.dates = {{200}, bremen()};
    app.post("/address", kNewAddress);
    TEST_ASSERT_EQUAL_STRING("ApiKey first-example-key", app.requests.back().authorization.c_str());
    app.run_for(1500);

    // Without dates a key can be right all the same.
    app.dates = {{404}};
    app.post("/api-key", "{\"key\":\"third-example-key\"}");
    app.run_for(1500);
    TEST_ASSERT_EQUAL_STRING("third-example-key", app.stored("api_key").c_str());
    ASSERT_SHOWS(app, "Papier");

    std::string everything;
    for (const char* target : {"/settings", "/state", "/hello", "/countries", "/texts/de"}) {
        everything += app.get(target);
    }
    for (const char* secret : {"example-key", "example-pass", "Beispielnetz"}) {
        assert_contains_not(everything, secret);
    }
    for (const char* blank : {"{}", "{\"key\":\"\"}", "{\"key\":\" \"}", "{\"other\":\"x\"}"}) {
        assert_contains(app.post("/api-key", blank), "So sieht kein API-Key aus");
        TEST_ASSERT_EQUAL_STRING("third-example-key", app.stored("api_key").c_str());
    }
    app.platform.set_storage_broken(true);
    assert_contains(app.post("/remove-api-key", "{}"), "Speicher");
    app.platform.set_storage_broken(false);
    assert_contains(app.get("/settings"), "\"api_key\":true");
    assert_contains_not(app.post("/remove-api-key", "{}"), "problem");
    TEST_ASSERT_EQUAL_STRING("", app.stored("api_key").c_str());
    assert_contains(app.get("/settings"), "\"api_key\":false");
}

static void test_a_key_that_stops_working_is_reported() {
    Home app;
    app.platform.store("api_key", "old-example-key");
    app.dates = {{401}};
    app.restart();
    app.pass_hours(25);
    app.log_in();
    assert_contains(app.get("/settings"), "\"api_key_rejected\":true");
    app.dates = {{200}, bremen()};
    app.post("/api-key", "{\"key\":\"new-example-key\"}");
    app.run_for(1500);
    assert_contains(app.get("/settings"), "\"api_key_rejected\":false");
}

static void test_suggests_streets() {
    Home app;
    app.log_in();
    app.dates = {{200}, file("test/fixtures/openplz_de_streets_28195_am.json")};
    app.post("/streets", "{\"country\":\"DE\",\"zip\":\"28195\",\"city\":\"Bremen\",\"street\":\"am m\"}");
    app.run_for(3000);
    assert_contains(app.get("/streets"), "Am Markt");
}

static void test_strange_names_do_not_break_the_answers() {
    Home app;
    app.platform.store("address", "{\"street\":\"A \\\"b\\\" \\\\ </script>\\u0001\",\"houseNumber\":\"1\","
                                  "\"zip\":\"28195\",\"city\":\"Bremen\",\"country\":\"DE\"}");
    app.log_in();
    assert_contains(app.get("/settings"), "\"street\":\"A \\\"b\\\" \\\\ </script>\\u0001\"");
}

static void test_damaged_settings_fall_back_to_the_standard() {
    Home app;
    app.platform.store("settings", "reminder_start 99999\nreminder_end x\nled_brightness 30\nhidden 99\n"
                                   "color 5\ncolor 5 1000000\nfuture 1 2 3\n\ncolor 4 00ff0");
    app.restart();
    app.log_in();
    const std::string settings = app.get("/settings");
    assert_contains(settings, "\"reminder_start\":\"15:00\"");
    assert_contains(settings, "\"reminder_end\":\"12:00\"");
    assert_contains(settings, "\"led_brightness\":30");
    assert_contains(settings, "\"#1f6fd6\"");
}

static void test_the_hotspot_shuts_the_page_at_home() {
    AppDriver app(kNow, "", "de");
    app.platform.set_networks({{"Beispielnetz", "example-pass"}});
    app.run_for(2000);
    app.tap("Per Handy einrichten");
    app.platform.store_wifi("Beispielnetz");
    app.platform.send_web({"GET", "/", kHost});
    app.run_for(10);
    TEST_ASSERT_EQUAL(302, app.platform.receive_web()->status);
}

void run_settings_tests() {
    RUN_TEST(test_the_display_shows_where_the_page_is_and_a_pin);
    RUN_TEST(test_the_settings_open_from_the_reminder_but_not_with_done);
    RUN_TEST(test_the_settings_close_by_themselves);
    RUN_TEST(test_the_browser_does_not_disturb_the_question_whether_to_erase_everything);
    RUN_TEST(test_the_browser_does_not_disturb_a_change_of_the_wifi);
    RUN_TEST(test_a_check_keeps_its_number_while_the_display_connects);
    RUN_TEST(test_a_factory_reset_ends_logins_and_erases_the_settings);
    RUN_TEST(test_without_a_connection_there_is_no_address);
    RUN_TEST(test_the_list_stays_where_it_is_when_the_connection_comes_back);
    RUN_TEST(test_each_visit_brings_another_pin);
    RUN_TEST(test_nothing_can_be_read_or_changed_without_the_pin);
    RUN_TEST(test_the_pin_opens_the_page_once);
    RUN_TEST(test_a_pin_expires);
    RUN_TEST(test_wrong_pins_slow_down_only_whoever_guesses);
    RUN_TEST(test_a_login_ends_after_an_hour_a_restart_or_on_request);
    RUN_TEST(test_requests_from_foreign_pages_are_refused);
    RUN_TEST(test_changes_show_at_once_and_survive_a_restart);
    RUN_TEST(test_a_change_closes_the_settings_at_the_display);
    RUN_TEST(test_a_wrong_setting_changes_nothing);
    RUN_TEST(test_the_address_changes_only_if_there_are_dates);
    RUN_TEST(test_an_address_without_dates_can_be_saved_anyway);
    RUN_TEST(test_saving_the_same_address_keeps_what_is_known);
    RUN_TEST(test_a_power_cut_never_mixes_two_addresses);
    RUN_TEST(test_a_failed_write_keeps_the_address);
    RUN_TEST(test_another_address_has_nothing_done_yet);
    RUN_TEST(test_without_the_time_the_old_dates_vanish_with_the_old_address);
    RUN_TEST(test_a_stale_save_anyway_is_refused);
    RUN_TEST(test_the_language_is_saved_or_nothing_changes);
    RUN_TEST(test_an_answer_with_only_past_dates_erases_nothing);
    RUN_TEST(test_only_the_attempt_that_was_saved_counts_as_saved);
    RUN_TEST(test_the_led_goes_on_while_the_settings_are_open);
    RUN_TEST(test_the_led_follows_the_address_while_the_settings_are_open);
    RUN_TEST(test_only_a_working_api_key_is_saved_and_none_is_ever_shown);
    RUN_TEST(test_a_key_that_stops_working_is_reported);
    RUN_TEST(test_suggests_streets);
    RUN_TEST(test_strange_names_do_not_break_the_answers);
    RUN_TEST(test_damaged_settings_fall_back_to_the_standard);
    RUN_TEST(test_the_hotspot_shuts_the_page_at_home);
}
