// Setup with a phone: what the display shows and what the web server answers.

#include "../support/app_driver.h"
#include "../support/responses.h"

#include <filesystem>
#include <set>

#include "wifi_qr.h"

using namespace tonnenticker;

namespace {

const std::time_t kNow = utc(2027, 1, 4, 11, 0);
constexpr char kOrigin[] = "http://4.3.2.1";
constexpr char kTownHall[] =
    "{\"country\":\"DE\",\"zip\":\"28195\",\"city\":\"Bremen\",\"street\":\"Am Markt\","
    "\"house_number\":\"21\"}";

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void assert_contains(const std::string& text, const std::string& part) {
    TEST_ASSERT_TRUE_MESSAGE(contains(text, part), ("Missing " + part + " in " + text).c_str());
}

void assert_contains_not(const std::string& text, const std::string& part) {
    TEST_ASSERT_FALSE_MESSAGE(contains(text, part), ("Unexpected " + part + " in " + text).c_str());
}

// At the code for the phone, with networks, the street directory and a provider in reach.
struct PhoneSetup : AppDriver {
    PcPlatform::Answer dates{{200}, bremen()};
    int address_checks = 0;

    explicit PhoneSetup(const std::string& language = "de", uint32_t random = 123456789)
        : AppDriver(kNow, "", language) {
        platform.set_random(random);
        platform.set_networks({{"Müllers Funknetz", "example-pass", -48},
                               {"Café Offen", "", -63},
                               {"Streikt", "example-broken", -75, false, /*broken=*/true},
                               {"Keller", "example-cellar", -60, /*hidden=*/true},
                               {"Alt\xFC", "example-latin1", -80}});
        platform.set_server([this](const HttpRequest& request) -> PcPlatform::Answer {
            if (contains(request.url, "/Localities?")) {
                return {{200}, file("test/fixtures/openplz_de_places_28195.json")};
            }
            if (contains(request.url, "/Streets?")) {
                return {{200}, file(contains(request.url, "&name=")
                                        ? "test/fixtures/openplz_de_streets_28195_am.json"
                                        : "test/fixtures/openplz_de_streets_28195.json")};
            }
            ++address_checks;
            return dates;
        });
        restart();
        run_for(2000);
        tap(language == "en" ? "Set up with a phone" : "Per Handy einrichten");
    }

    WebResponse ask(const WebRequest& request) {
        platform.send_web(request);
        run_for(10);
        std::optional<WebResponse> response = platform.receive_web();
        TEST_ASSERT_TRUE_MESSAGE(response, "The device does not answer");
        return *response;
    }

    std::string get(const std::string& target) {
        const WebResponse response = ask({"GET", target, "4.3.2.1"});
        TEST_ASSERT_EQUAL_MESSAGE(200, response.status, target.c_str());
        return response.body;
    }

    std::string post(const std::string& target, const std::string& json = "{}") {
        const WebResponse response =
            ask({"POST", target, "4.3.2.1", kOrigin, "application/json", json});
        TEST_ASSERT_EQUAL_MESSAGE(200, response.status, target.c_str());
        return response.body;
    }

    std::string value(const std::string& state, const std::string& name) {
        const std::string start = "\"" + name + "\":\"";
        const size_t at = state.find(start);
        TEST_ASSERT_TRUE_MESSAGE(at != std::string::npos, state.c_str());
        return state.substr(at + start.size(), state.find('"', at + start.size()) - at - start.size());
    }

    std::string save_anyway(const std::string& attempt) {
        return post("/save-anyway", "{\"attempt\":\"" + attempt + "\"}");
    }

    void connect() {
        post("/connect", "{\"ssid\":\"Müllers Funknetz\",\"password\":\"example-pass\"}");
        run_for(2500);
    }

    std::string stored(const char* key) {
        std::string value;
        platform.load(key, [&](std::string_view piece) { value += piece; });
        return value;
    }

    void save(const std::string& name) {
        std::filesystem::create_directories(".pio/screenshots");
        platform.save_png(".pio/screenshots/phone-" + name + ".png");
        TEST_ASSERT_EQUAL_STRING("", layout_problem().c_str());
    }
};

}  // namespace

static void test_the_display_shows_how_to_get_into_the_hotspot() {
    for (const std::string language : {"de", "en"}) {
        PhoneSetup app(language);
        TEST_ASSERT_TRUE(app.platform.hotspot().has_value());
        ASSERT_SHOWS(app, "Tonnenticker");
        TEST_ASSERT_TRUE(app.shows(app.platform.hotspot()->password));
        ASSERT_SHOWS(app, "http://4.3.2.1");
        TEST_ASSERT_EQUAL_STRING("Tonnenticker", app.platform.hotspot()->ssid.c_str());
        app.save(language + "-code");
    }
}

static void test_each_device_keeps_a_password_of_its_own() {
    std::set<std::string> passwords;
    for (const uint32_t random : {1u, 2u, 77u, 4000000000u}) {
        PhoneSetup app("de", random);
        const std::string password = app.platform.hotspot()->password;
        TEST_ASSERT_EQUAL(10, password.size());
        TEST_ASSERT_EQUAL(std::string::npos,
                          password.find_first_not_of("abcdefghjkmnpqrstuvwxyz23456789"));
        TEST_ASSERT_GREATER_THAN(3, std::set<char>(password.begin(), password.end()).size());
        passwords.insert(password);

        app.restart();
        TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
        app.run_for(2000);
        app.tap("Per Handy einrichten");
        TEST_ASSERT_TRUE(app.platform.hotspot()->password == password);
    }
    TEST_ASSERT_EQUAL(4, passwords.size());
}

static void test_the_code_escapes_special_characters() {
    TEST_ASSERT_EQUAL_STRING("WIFI:T:WPA;S:Tonnenticker;P:abc234;;",
                             wifi_qr_text("Tonnenticker", "abc234").c_str());
    TEST_ASSERT_EQUAL_STRING(R"(WIFI:T:WPA;S:a\;b\:c\,d;P:\"e\\f\";;)",
                             wifi_qr_text("a;b:c,d", "\"e\\f\"").c_str());
}

static void test_the_checks_of_phones_and_computers_lead_to_the_page() {
    PhoneSetup app;
    const struct {
        const char* host;
        const char* target;
    } kChecks[] = {{"captive.apple.com", "/hotspot-detect.html"},
                   {"www.apple.com", "/library/test/success.html"},
                   {"connectivitycheck.gstatic.com", "/generate_204"},
                   {"connectivitycheck.android.com", "/generate_204"},
                   {"www.google.com", "/gen_204"},
                   {"www.msftconnecttest.com", "/connecttest.txt"},
                   {"www.msftconnecttest.com", "/redirect"},
                   {"www.msftncsi.com", "/ncsi.txt"},
                   {"detectportal.firefox.com", "/canonical.html"},
                   {"detectportal.firefox.com", "/success.txt?ipv4"},
                   {"nmcheck.gnome.org", "/check_network_status.txt"},
                   {"example.com", "/"}};
    for (const auto& check : kChecks) {
        const WebResponse response = app.ask({"GET", check.target, check.host});
        TEST_ASSERT_EQUAL_MESSAGE(302, response.status, check.host);
        assert_contains(std::string(response.headers), "Location: http://4.3.2.1/\r\n");
    }
    // Only an open page counts as somebody at the phone.
    ASSERT_SHOWS(app, "http://4.3.2.1");

    const WebResponse page = app.ask({"GET", "/", "4.3.2.1"});
    TEST_ASSERT_EQUAL(200, page.status);
    TEST_ASSERT_GREATER_THAN(1000, page.file.size());
    assert_contains(std::string(page.headers), "text/html; charset=utf-8");
    assert_contains(std::string(page.headers), "Content-Security-Policy: default-src 'none'");
    TEST_ASSERT_EQUAL(404, app.ask({"GET", "/nothing", "4.3.2.1"}).status);
}

static void test_the_phone_leads_from_the_network_to_the_dates() {
    PhoneSetup app;
    std::string state = app.get("/state");
    assert_contains(state, "\"language\":\"de\"");
    assert_contains(state, "\"step\":\"wifi\"");
    assert_contains(state, "{\"ssid\":\"Müllers Funknetz\",\"signal\":4,\"secured\":true}");
    assert_contains(state, "{\"ssid\":\"Café Offen\",\"signal\":3,\"secured\":false}");
    app.run_for(100);
    ASSERT_SHOWS(app, "Weiter am Handy");
    ASSERT_SHOWS(app, "Schritt 1 von 2: WLAN");
    app.save("de-wifi");

    state = app.post("/connect", "{\"ssid\":\"Müllers Funknetz\",\"password\":\"example-pass\"}");
    assert_contains(state, "\"connecting\":true");
    ASSERT_SHOWS(app, "Verbinde");
    ASSERT_SHOWS(app, "Müllers Funknetz");
    app.save("de-connecting");
    app.run_for(2500);
    state = app.get("/state");
    assert_contains(state, "\"step\":\"address\"");
    assert_contains(state, "\"connecting\":false");
    app.run_for(100);
    ASSERT_SHOWS(app, "Schritt 2 von 2: Adresse");
    app.save("de-address");

    state = app.post("/address", kTownHall);
    assert_contains(state, "\"checking\":true");
    app.run_for(200);
    ASSERT_SHOWS(app, "Suche Termine");
    ASSERT_SHOWS(app, "Am Markt 21, 28195 Bremen");
    app.save("de-checking");
    app.run_for(1500);

    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_TRUE(app.platform.wifi_ssid() == "Müllers Funknetz");
    assert_contains(app.stored("address"), "\"street\":\"Am Markt\"");
    TEST_ASSERT_EQUAL(1, app.address_checks);

    // The phone has to learn the result before the hotspot vanishes.
    app.run_for(20000);
    state = app.get("/state");
    assert_contains(state, "\"step\":\"finished\"");
    assert_contains_not(state, "Markt");
    assert_contains_not(state, "Funknetz");
    // Neither another phone nor opening the page again says that somebody has seen it.
    app.ask({"GET", "/", "4.3.2.1"});
    app.get("/texts");
    app.post("/language", "{\"language\":\"de\"}");
    app.run_for(10000);
    TEST_ASSERT_TRUE(app.platform.hotspot().has_value());
    app.post("/finished");
    app.run_for(2000);
    TEST_ASSERT_TRUE(app.platform.hotspot().has_value());
    app.run_for(2000);
    TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
    ASSERT_SHOWS(app, "Wertstoff");
}

static void test_an_early_goodbye_does_not_count() {
    PhoneSetup app;
    app.post("/finished");
    app.connect();
    app.post("/finished");
    app.post("/address", kTownHall);
    app.run_for(20000);
    TEST_ASSERT_TRUE(app.platform.hotspot().has_value());
}

static void test_each_hotspot_can_be_recognised() {
    PhoneSetup app;
    std::set<std::string> sessions;
    for (int i = 0; i < 3; ++i) {
        const std::string session = app.value(app.get("/state"), "session");
        TEST_ASSERT_EQUAL(32, session.size());
        TEST_ASSERT_TRUE(app.value(app.post("/scan"), "session") == session);
        sessions.insert(session);
        app.run_for(16000);
        app.tap(kIconBack);
        app.run_for(2000);
        app.tap("Per Handy einrichten");
    }
    app.restart();
    app.run_for(2000);
    app.tap("Per Handy einrichten");
    sessions.insert(app.value(app.get("/state"), "session"));
    TEST_ASSERT_EQUAL(4, sessions.size());
}

static void test_only_the_address_just_checked_can_be_saved_anyway() {
    PhoneSetup app;
    app.connect();
    app.dates = {{404}};
    const auto check = [&](const std::string& street) {
        std::string json = kTownHall;
        json.replace(json.find("Am Markt"), std::string("Am Markt").size(), street);
        const std::string answer = app.post("/address", json);
        app.run_for(1500);
        return answer;
    };
    const std::string first = check("Am Markt");
    assert_contains(first, "\"accepted\":true");
    const std::string second = check("Wall");  // by another phone
    TEST_ASSERT_TRUE(app.value(first, "attempt") != app.value(second, "attempt"));

    for (const std::string& stale : {app.value(first, "attempt"), std::string()}) {
        assert_contains(app.save_anyway(stale), "\"step\":\"address\"");
        TEST_ASSERT_EQUAL_STRING("", app.stored("address").c_str());
    }
    assert_contains(app.save_anyway(app.value(second, "attempt")), "\"step\":\"finished\"");
    assert_contains(app.stored("address"), "\"street\":\"Wall\"");
}

static void test_a_check_during_another_one_is_not_accepted() {
    PhoneSetup app;
    app.connect();
    const std::string first = app.post("/address", kTownHall);
    const std::string second = app.post("/address", kTownHall);
    assert_contains_not(second, "accepted");
    TEST_ASSERT_TRUE(app.value(first, "attempt") == app.value(second, "attempt"));
}

static void test_the_display_explains_a_hotspot_that_does_not_open() {
    for (const std::string language : {"de", "en"}) {
        for (const bool network : {false, true}) {  // or only its servers
            PhoneSetup app(language);
            app.tap(kIconBack);
            app.platform.set_hotspot_works(network, false);
            app.tap(language == "en" ? "Set up with a phone" : "Per Handy einrichten");
            app.run_for(network ? 3000 : 100);
            const char* failed = language == "en" ? "No hotspot" : "Kein Hotspot";
            TEST_ASSERT_TRUE(app.shows(failed));
            ASSERT_SHOWS_NOT(app, "http://4.3.2.1");
            TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
            app.save(language + "-no-hotspot");

            const char* again = language == "en" ? "Try again" : "Nochmal";
            app.tap(again);
            app.run_for(3000);
            TEST_ASSERT_TRUE(app.shows(failed));
            app.platform.set_hotspot_works(true, true);
            app.tap(again);
            app.run_for(3000);
            ASSERT_SHOWS(app, "http://4.3.2.1");
            assert_contains(app.get("/state"), "\"step\":\"wifi\"");
        }
    }
    PhoneSetup app;
    app.tap(kIconBack);
    app.platform.set_hotspot_works(false, false);
    app.tap("Per Handy einrichten");
    app.tap("Am Display weiter");
    ASSERT_SHOWS(app, "WLAN wählen");
    ASSERT_SHOWS(app, "Café Offen");
}

static void test_the_hotspot_ends_although_the_phone_has_gone() {
    PhoneSetup app;
    app.connect();
    app.post("/address", kTownHall);
    app.run_for(2000);
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_TRUE(app.platform.hotspot().has_value());
    app.run_for(61000);
    TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
}

static void test_the_settings_end_the_hotspot_after_the_setup() {
    const auto finish = [](PhoneSetup& app) {
        app.connect();
        app.post("/address", kTownHall);
        app.run_for(2000);
        TEST_ASSERT_TRUE(app.platform.hotspot().has_value());
        // As on the board, where both share one web server
        TEST_ASSERT_FALSE(app.platform.home_address().has_value());
    };
    {
        PhoneSetup app;
        finish(app);
        ASSERT_SHOWS(app, "Wertstoff");
        app.tap(Point{160, 20});
        TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
        ASSERT_SHOWS(app, "http://tonnenticker.local");
        ASSERT_SHOWS(app, "http://192.0.2.17");
        ASSERT_SHOWS(app, "PIN");
        ASSERT_SHOWS_NOT(app, "WLAN getrennt");
        app.tap("WLAN ändern");
        app.run_for(2000);
        ASSERT_SHOWS(app, "WLAN wählen");
        ASSERT_SHOWS(app, "Café Offen");
    }
    // The same without dates, from the last page of the setup
    PhoneSetup app;
    app.dates = {{404}};
    finish(app);
    app.save_anyway(app.value(app.get("/state"), "attempt"));
    app.run_for(200);
    app.tap(Point{160, 20});
    ASSERT_SHOWS(app, "http://tonnenticker.local");
}

static void test_both_sides_explain_a_failure() {
    PhoneSetup app;
    app.post("/connect", "{\"ssid\":\"Müllers Funknetz\",\"password\":\"example-wrong\"}");
    app.run_for(2500);
    std::string state = app.get("/state");
    assert_contains(state, "\"title\":\"Falsches Passwort\"");
    assert_contains(state, "\"ssid\":\"Müllers Funknetz\"");
    assert_contains_not(state, "example-wrong");
    app.run_for(100);
    ASSERT_SHOWS(app, "Falsches Passwort");
    ASSERT_SHOWS_NOT(app, "Passwort ändern");  // but on the phone
    app.save("de-wrong-password");

    app.post("/connect", "{\"ssid\":\"Gibt es nicht\",\"password\":\"example-pass\"}");
    app.run_for(2500);
    assert_contains(app.get("/state"), "\"title\":\"Nicht erreichbar\"");
    app.post("/connect", "{\"ssid\":\"Streikt\",\"password\":\"example-broken\"}");
    app.run_for(2500);
    assert_contains(app.get("/state"), "\"title\":\"Keine Verbindung\"");

    app.connect();
    app.dates = {{400}};
    app.post("/address", kTownHall);
    app.run_for(1500);
    state = app.get("/state");
    assert_contains(state, "\"title\":\"Adresse unbekannt\"");
    assert_contains(state, "\"street\":\"Am Markt\"");  // to be corrected
    app.run_for(100);
    ASSERT_SHOWS(app, "Adresse unbekannt");
    app.save("de-unknown-address");
    TEST_ASSERT_EQUAL_STRING("", app.stored("address").c_str());

    app.dates = {{404}};
    app.post("/address", kTownHall);
    app.run_for(1500);
    state = app.get("/state");
    assert_contains(state, "\"save_anyway\":true");
    app.save_anyway(app.value(state, "attempt"));
    assert_contains(app.stored("address"), "\"street\":\"Am Markt\"");
    assert_contains(app.get("/state"), "\"step\":\"finished\"");
}

static void test_the_phone_gets_the_same_checks_as_the_display() {
    PhoneSetup app;
    const auto expect = [&](const char* target, const std::string& json, const char* problem) {
        assert_contains(app.post(target, json), "\"problem\":\"" + std::string(problem) + "\"");
    };
    expect("/connect", "{\"password\":\"example-pass\"}", "Bitte den Namen eingeben");
    expect("/connect", "{\"ssid\":\"Müllers Funknetz\",\"password\":\"short\"}",
           "Mindestens 8 Zeichen");
    expect("/connect", "{\"ssid\":\"" + std::string(33, 'x') + "\"}", "Der Name ist zu lang");
    TEST_ASSERT_EQUAL_STRING("", app.platform.wifi_ssid().c_str());

    app.connect();
    expect("/places", R"({"country":"DE","zip":"123"})", "Diese Postleitzahl passt nicht zum Land");
    expect("/address", R"({"country":"XX"})", "Land wählen");
    expect("/address", R"({"country":"DE","zip":"123"})", "Diese Postleitzahl passt nicht zum Land");
    expect("/address", R"({"country":"DE","zip":"28195"})", "Bitte den Ort eingeben");
    expect("/address", R"({"country":"DE","zip":"28195","city":"Bremen"})",
           "Bitte die Straße eingeben");
    expect("/address",
           R"({"country":"DE","zip":"28195","city":"B","street":"Am Markt","house_number":"12345678901"})",
           "Höchstens 10 Zeichen");
    expect("/address", R"({"country":"US","zip":"10001","city":"New York","street":"Am Markt"})",
           "Welche Uhrzeit gilt?");
    app.run_for(1500);
    TEST_ASSERT_EQUAL(0, app.address_checks);

    app.post("/address", R"({"country":"US","zip":"96813","city":"Honolulu","street":"Am Markt",)"
                         R"("zone":"Honolulu"})");
    app.run_for(1500);
    assert_contains(app.stored("address"), "\"timeZone\":\"HST10\"");
}

static void test_the_phone_gets_suggestions() {
    PhoneSetup app;
    app.connect();
    const std::string countries = app.get("/countries");
    assert_contains(countries, "[{\"code\":\"DE\",\"name\":\"Deutschland\",\"lookup\":true}");
    assert_contains(countries, "\"name\":\"USA\",\"zones\":[\"New York, Atlanta, Miami\",");

    assert_contains(app.post("/places", R"({"country":"DE","zip":"28195"})"), "\"searching\":true");
    app.run_for(1500);
    TEST_ASSERT_EQUAL_STRING(
        R"({"query":"DE 28195","searching":false,"failed":false,"names":["Bremen"]})",
                             app.get("/places").c_str());
    app.post("/streets", R"({"country":"DE","zip":"28195","city":"Bremen","street":"am m"})");
    app.run_for(2000);
    assert_contains(app.get("/streets"), "\"Am Markt\"");

    // Suggestions tell what they belong to, because another phone may ask in between.
    const std::string first = app.value(app.get("/streets"), "query");
    app.post("/places", R"({"country":"DE","zip":"21465"})");
    app.run_for(1500);
    const std::string other = app.get("/streets");
    TEST_ASSERT_TRUE(app.value(other, "query") != first);
    assert_contains(other, "\"names\":[]");
    assert_contains(app.get("/places"), "\"query\":\"DE 21465\"");
    // Also if the first postal code is back, but not the question
    app.post("/places", R"({"country":"DE","zip":"28195"})");
    TEST_ASSERT_TRUE(app.value(app.get("/streets"), "query") != first);

    // No suggestions elsewhere, and none is needed.
    assert_contains(app.post("/places", R"({"country":"FR","zip":"75001"})"), "\"names\":[]");
}

static void test_foreign_pages_cannot_change_anything() {
    PhoneSetup app;
    const std::string json = "{\"ssid\":\"Café Offen\",\"password\":\"\",\"language\":\"en\"}";
    const WebRequest kForeign[] = {
        {"POST", "/connect", "4.3.2.1", "http://example.com", "application/json", json},
        {"POST", "/connect", "4.3.2.1", "null", "application/json", json},
        {"POST", "/connect", "4.3.2.1", "", "application/json", json},
        {"POST", "/connect", "4.3.2.1", "https://4.3.2.1", "application/json", json},
        {"POST", "/connect", "4.3.2.1", "http://4.3.2.1.example.com", "application/json", json},
        // A form needs no permission from the browser
        {"POST", "/connect", "4.3.2.1", kOrigin, "text/plain", json},
        {"POST", "/connect", "4.3.2.1", kOrigin, "application/x-www-form-urlencoded", json},
        // DNS rebinding: the name of a foreign page suddenly leads here
        {"POST", "/connect", "example.com", "http://example.com", "application/json", json},
        {"POST", "/connect", "4.3.2.1:80", "http://4.3.2.1:80", "application/json", json},
        {"POST", "/language", "", "", "", json},
    };
    for (const WebRequest& request : kForeign) {
        TEST_ASSERT_EQUAL(403, app.ask(request).status);
    }
    const WebResponse rebound = app.ask({"GET", "/state", "example.com"});
    TEST_ASSERT_EQUAL(302, rebound.status);
    TEST_ASSERT_EQUAL_STRING("", rebound.body.c_str());
    // Nothing happens without POST either.
    for (const char* target : {"/connect", "/scan", "/language", "/address", "/save-anyway"}) {
        TEST_ASSERT_EQUAL(404, app.ask({"GET", target, "4.3.2.1"}).status);
    }
    app.run_for(3000);
    TEST_ASSERT_EQUAL_STRING("", app.platform.wifi_ssid().c_str());
    TEST_ASSERT_EQUAL_STRING("de", app.stored("language").c_str());
}

static void test_nonsense_is_refused() {
    PhoneSetup app;
    for (const char* body : {"", "nonsense", "[]", "{\"ssid\":\"Café Offen\"", "{\"ssid\":1}{}"}) {
        TEST_ASSERT_EQUAL(
            400, app.ask({"POST", "/connect", "4.3.2.1", kOrigin, "application/json", body}).status);
    }
    TEST_ASSERT_EQUAL(
        404, app.ask({"POST", "/nothing", "4.3.2.1", kOrigin, "application/json", "{}"}).status);
    // What does not belong to the current step changes nothing.
    app.post("/address", kTownHall);
    app.post("/save-anyway");
    app.post("/keep-wifi");
    app.post("/change-wifi");
    assert_contains(app.get("/state"), "\"step\":\"wifi\"");
    app.connect();
    app.post("/connect", "{\"ssid\":\"Café Offen\"}");
    app.post("/scan");
    app.run_for(2500);
    TEST_ASSERT_TRUE(app.platform.wifi_ssid() == "Müllers Funknetz");
    assert_contains(app.get("/state"), "\"step\":\"address\"");
}

static void test_the_state_tells_no_secrets() {
    PhoneSetup app;
    app.connect();
    app.post("/address", kTownHall);
    std::string everything = app.get("/state") + app.get("/texts") + app.get("/countries") +
                             app.get("/places") + app.get("/streets");
    assert_contains_not(everything, "example-pass");
    assert_contains_not(everything, app.platform.hotspot()->password);
    app.run_for(1500);
    assert_contains_not(app.get("/state"), "Markt");

    // Afterwards only the settings answer, and they refuse this address.
    app.post("/finished");
    app.run_for(5000);
    app.platform.send_web({"GET", "/state", "4.3.2.1"});
    app.run_for(100);
    const std::optional<WebResponse> refusal = app.platform.receive_web();
    TEST_ASSERT_TRUE(refusal.has_value());
    TEST_ASSERT_EQUAL(403, refusal->status);
}

static void test_leaving_at_the_display_works_at_any_time() {
    {
        PhoneSetup app;
        app.tap(kIconBack);
        TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
        ASSERT_SHOWS(app, "WLAN wählen");
    }
    {
        PhoneSetup app;
        app.get("/state");
        app.run_for(100);
        app.tap("Am Display weiter");
        TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
        ASSERT_SHOWS(app, "WLAN wählen");
    }
    {
        PhoneSetup app;
        app.post("/connect", "{\"ssid\":\"Café Offen\"}");
        app.tap("Am Display weiter");
        TEST_ASSERT_FALSE(app.platform.hotspot().has_value());
        ASSERT_SHOWS(app, "Verbinde");
        app.run_for(2500);
        ASSERT_SHOWS(app, "Land wählen");
    }
    {
        PhoneSetup app;
        app.post("/connect", "{\"ssid\":\"Müllers Funknetz\",\"password\":\"example-wrong\"}");
        app.run_for(2500);
        app.tap("Am Display weiter");
        ASSERT_SHOWS(app, "Passwort ändern");
    }
    {
        PhoneSetup app;
        app.connect();
        app.dates = {{400}};
        app.post("/address", kTownHall);
        app.run_for(200);
        app.tap("Am Display weiter");
        ASSERT_SHOWS(app, "Suche Termine");
        app.run_for(1500);
        ASSERT_SHOWS(app, "Adresse ändern");
        app.tap("Adresse ändern");
        ASSERT_SHOWS(app, "Am Markt");
    }
}

static void test_the_code_comes_back_when_the_phone_is_gone() {
    PhoneSetup app;
    app.get("/state");
    app.run_for(100);
    ASSERT_SHOWS(app, "Weiter am Handy");
    app.tap("QR-Code");
    ASSERT_SHOWS(app, "http://4.3.2.1");
    app.connect();
    app.get("/state");
    app.run_for(100);
    ASSERT_SHOWS(app, "Weiter am Handy");
    app.run_for(16000);
    ASSERT_SHOWS(app, "http://4.3.2.1");

    // A result stays until somebody has seen it.
    app.dates = {{400}};
    app.post("/address", kTownHall);
    app.run_for(20000);
    ASSERT_SHOWS(app, "Adresse unbekannt");
    app.tap("QR-Code");
    ASSERT_SHOWS(app, "http://4.3.2.1");
}

static void test_the_language_can_be_changed_on_the_phone() {
    PhoneSetup app;
    assert_contains(app.get("/texts"), "\"choose_wifi\":\"WLAN wählen\"");
    assert_contains(app.post("/language", "{\"language\":\"en\"}"), "\"language\":\"en\"");
    assert_contains(app.get("/texts"), "\"choose_wifi\":\"Choose Wi-Fi\"");
    app.run_for(100);
    ASSERT_SHOWS(app, "Use your phone");
    app.save("en-wifi");
    app.connect();
    app.get("/state");
    app.run_for(100);
    app.save("en-address");
    // It changes nothing else.
    assert_contains(app.post("/language", "{\"language\":\"de\"}"), "\"step\":\"address\"");
    app.post("/language", "{\"language\":\"xx\"}");
    TEST_ASSERT_EQUAL_STRING("de", app.stored("language").c_str());
}

static void test_every_network_can_be_chosen() {
    PhoneSetup app;
    // A name that is no UTF-8 cannot be written in JSON.
    assert_contains(app.get("/state"), "\"ssid\":\"Alt?\"");
    app.post("/connect", "{\"ssid\":\"Alt?\",\"password\":\"example-latin1\"}");
    app.run_for(2500);
    TEST_ASSERT_TRUE(app.platform.wifi_ssid() == "Alt\xFC");

    // Back to the networks, then without a change to the address again
    assert_contains(app.post("/change-wifi"), "\"stored\":\"Alt?\"");
    assert_contains(app.post("/keep-wifi"), "\"step\":\"address\"");
    app.post("/change-wifi");
    app.run_for(2000);
    app.post("/connect", "{\"ssid\":\"Keller\",\"password\":\"example-cellar\"}");
    app.run_for(2500);
    TEST_ASSERT_EQUAL_STRING("Keller", app.platform.wifi_ssid().c_str());
}

void run_phone_tests() {
    RUN_TEST(test_the_display_shows_how_to_get_into_the_hotspot);
    RUN_TEST(test_each_device_keeps_a_password_of_its_own);
    RUN_TEST(test_the_code_escapes_special_characters);
    RUN_TEST(test_the_checks_of_phones_and_computers_lead_to_the_page);
    RUN_TEST(test_the_phone_leads_from_the_network_to_the_dates);
    RUN_TEST(test_an_early_goodbye_does_not_count);
    RUN_TEST(test_each_hotspot_can_be_recognised);
    RUN_TEST(test_only_the_address_just_checked_can_be_saved_anyway);
    RUN_TEST(test_a_check_during_another_one_is_not_accepted);
    RUN_TEST(test_the_display_explains_a_hotspot_that_does_not_open);
    RUN_TEST(test_the_hotspot_ends_although_the_phone_has_gone);
    RUN_TEST(test_the_settings_end_the_hotspot_after_the_setup);
    RUN_TEST(test_both_sides_explain_a_failure);
    RUN_TEST(test_the_phone_gets_the_same_checks_as_the_display);
    RUN_TEST(test_the_phone_gets_suggestions);
    RUN_TEST(test_foreign_pages_cannot_change_anything);
    RUN_TEST(test_nonsense_is_refused);
    RUN_TEST(test_the_state_tells_no_secrets);
    RUN_TEST(test_leaving_at_the_display_works_at_any_time);
    RUN_TEST(test_the_code_comes_back_when_the_phone_is_gone);
    RUN_TEST(test_the_language_can_be_changed_on_the_phone);
    RUN_TEST(test_every_network_can_be_chosen);
}
