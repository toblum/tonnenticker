#include "../support/app_driver.h"
#include "../support/responses.h"

#include <filesystem>
#include <tuple>

#include "location.h"
#include "setup.h"

using namespace tonnenticker;

namespace {

const std::time_t kNow = utc(2027, 1, 4, 11, 0);

PcPlatform::Answer ok(const std::string& body) { return {{200}, body}; }

std::string directory(const std::vector<std::string>& names) {
    std::string json;
    for (const std::string& name : names) {
        json += (json.empty() ? "" : ",") + std::string("{\"name\":\"") + name +
                "\",\"district\":{\"name\":\"Kreis\"}}";
    }
    return "[" + json + "]";
}

// At the choice of the country, with a street directory and a provider that knows every address.
struct AddressSetup : AppDriver {
    std::vector<HttpRequest> requests;
    PcPlatform::Answer places = ok(file("test/fixtures/openplz_de_places_28195.json"));
    PcPlatform::Answer all_streets = ok(file("test/fixtures/openplz_de_streets_28195.json"));
    PcPlatform::Answer some_streets = ok(file("test/fixtures/openplz_de_streets_28195_am.json"));
    PcPlatform::Answer dates = ok(bremen());

    explicit AddressSetup(const std::string& language = "de",
                          std::optional<std::time_t> time = kNow)
        : AppDriver(time, "", language) {
        platform.store_wifi("Test");
        platform.set_online(true);
        platform.set_server([this](const HttpRequest& request) {
            requests.push_back(request);
            const auto asks = [&](const char* part) {
                return request.url.find(part) != std::string::npos;
            };
            return asks("/Localities?")            ? places
                   : asks("/Streets?") && asks("&name=") ? some_streets
                   : asks("/Streets?")             ? all_streets
                                                   : dates;
        });
        restart();
    }

    void type_zip(const std::string& country, const std::string& zip) {
        tap(country);
        type(zip);
        run_for(1500);
    }

    // To the page before the check
    void enter_town_hall() {
        type_zip("Deutschland", "28195");
        type("am m");
        run_for(2000);
        tap("Am Markt");
        type("21");
    }

    void check() {
        tap("Prüfen");
        run_for(1500);
    }

    std::string stored(const char* key) {
        std::string value;
        platform.load(key, [&](std::string_view piece) { value += piece; });
        return value;
    }

    std::string stored_address() {
        const std::optional<Location> location = load_location(platform);
        return location ? to_json(location->address) : "";
    }

    int count_requests(const std::string& part) const {
        return std::count_if(requests.begin(), requests.end(), [&](const HttpRequest& request) {
            return request.url.find(part) != std::string::npos;
        });
    }

    void save(const std::string& name) {
        std::filesystem::create_directories(".pio/screenshots");
        platform.save_png(".pio/screenshots/address-" + name + ".png");
        TEST_ASSERT_EQUAL_STRING("", layout_problem().c_str());
    }
};

const std::string kTownHallJson =
    "{\"street\":\"Am Markt\",\"houseNumber\":\"21\",\"zip\":\"28195\",\"city\":\"Bremen\","
    "\"country\":\"DE\"}";

}  // namespace

static void test_leads_from_the_country_to_the_dates() {
    AddressSetup app;
    ASSERT_SHOWS(app, "Land wählen");
    app.enter_town_hall();
    ASSERT_SHOWS(app, "Hausnummer, Am Markt");
    app.tap("Prüfen");
    ASSERT_SHOWS(app, "Suche Termine");
    app.run_for(1500);

    ASSERT_SHOWS(app, "Mittwoch");
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_EQUAL_STRING(kTownHallJson.c_str(), app.requests.back().json.c_str());
    TEST_ASSERT_EQUAL_STRING(kTownHallJson.c_str(), app.stored_address().c_str());

    // The dates of the check are enough for today, also after a restart.
    app.restart();
    app.run_for(60000);
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_EQUAL(1, app.count_requests("binable"));
}

static void test_a_unique_place_needs_no_tap() {
    AddressSetup app;
    app.tap("Deutschland");
    ASSERT_SHOWS(app, "Postleitzahl");
    app.type("2819");
    ASSERT_SHOWS(app, "Postleitzahl");
    app.type("5");
    ASSERT_SHOWS(app, "Suche Ort");
    app.run_for(1000);
    ASSERT_SHOWS(app, "Straße in 28195 Bremen");
}

static void test_a_postal_code_with_several_places_asks_which() {
    AddressSetup app;
    app.places = ok(file("test/fixtures/openplz_de_places_21465.json"));
    app.type_zip("Deutschland", "21465");
    ASSERT_SHOWS(app, "Ort wählen");
    app.tap("Wentorf bei Hamburg");
    ASSERT_SHOWS(app, "Straße in 21465 Wentorf bei Hamburg");
    app.run_for(100);
    TEST_ASSERT_EQUAL(1, app.count_requests("&locality=%5EWentorf%20bei%20Hamburg"));

    app.tap(kIconBack);
    app.tap("Anderen Ort eintragen");
    app.type("Neudorf");
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Straße in 21465 Neudorf");
}

static void test_districts_of_a_town_count_as_one_place() {
    AddressSetup app;
    app.places = ok(file("test/fixtures/openplz_at_places_8010.json"));
    app.type_zip("Österreich", "8010");
    const std::vector<std::string>& texts = *shown_tiles();
    TEST_ASSERT_EQUAL(1, std::count(texts.begin(), texts.end(), "Graz"));
}

static void test_numbers_of_a_swiss_town_count_as_one_place() {
    AddressSetup app;
    app.places = ok(directory({"Lausanne 25", "Lausanne 26"}));
    app.type_zip("Schweiz", "1000");
    ASSERT_SHOWS(app, "Straße in 1000 Lausanne");
}

static void test_a_directory_that_never_ends_is_refused() {
    AddressSetup app;
    app.all_streets = app.some_streets = ok(directory(std::vector<std::string>(1500, "Am X")));
    app.type_zip("Deutschland", "28195");
    app.run_for(1500);
    ASSERT_SHOWS(app, "Gerade keine Vorschläge, bitte ganz eintippen");
}

static void test_damaged_characters_in_the_directory_do_no_harm() {
    AddressSetup app;
    // The first byte of an umlaut, followed by something else or by nothing
    app.all_streets = ok(directory({"\xC3" "Allee", "Weg \xC3", "Alter Weg", "Weg \xE0\x80\x80",
                                    "Weg \xED\xA0\x80", "Weg \xF0\x80\x80\x80",
                                    "Weg \xF4\x90\x80\x80", "Weg \xE2\x80\x93"}));
    app.type_zip("Deutschland", "28195");
    app.run_for(1500);
    TEST_ASSERT_TRUE(locate("Alter Weg"));
    TEST_ASSERT_TRUE(locate("Weg \xE2\x80\x93"));
    TEST_ASSERT_FALSE(locate("Weg \xC3"));
    // Overlong, half of a pair, overlong again, beyond the last character
    for (const char* name : {"Weg \xE0\x80\x80", "Weg \xED\xA0\x80", "Weg \xF0\x80\x80\x80",
                             "Weg \xF4\x90\x80\x80"}) {
        TEST_ASSERT_FALSE(locate(name));
    }
    app.type("al");
    ASSERT_SHOWS(app, "Alter Weg");
}

static void test_a_late_answer_does_not_change_what_a_row_means() {
    AddressSetup app;
    app.type_zip("Deutschland", "28195");
    app.run_for(1500);
    app.type("a");
    app.some_streets = ok(directory({"Am Anfang", "Am Brill", "Am Dom", "Am Wandrahm"}));
    app.platform.set_answer_time(3000);
    app.type("m");
    app.run_for(600);  // the search is on its way, the list still shows earlier streets
    app.tap("+4");
    TEST_ASSERT_EQUAL_STRING("Am Wandrahm", shown_tiles()->at(5).c_str());
    app.run_for(4000);
    app.tap_in_list("Am Wandrahm");
    ASSERT_SHOWS(app, "Hausnummer, Am Wandrahm");
}

static void test_places_do_not_survive_a_change_of_the_country() {
    AddressSetup app;
    app.places = ok(file("test/fixtures/openplz_de_places_21465.json"));
    app.type_zip("Deutschland", "21465");
    ASSERT_SHOWS(app, "Ort wählen");
    app.tap(kIconBack);
    app.tap(kIconBack);
    app.tap_in_list("Belgien");
    app.type("1000");
    ASSERT_SHOWS(app, "Ort");
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Postleitzahl");
}

static void test_a_suggestion_that_is_too_long_is_not_ignored() {
    AddressSetup app;
    const std::string name = "Sankt Beispiel an der Langen Musterau im Oberen Hinterland";
    app.places = ok(directory({name}));
    app.type_zip("Deutschland", "28195");
    ASSERT_SHOWS(app, "Höchstens 50 Zeichen");
    app.tap("Weiter");  // the field has cut it
    app.type("Test");
    app.tap("Weiter");
    app.check();
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_TRUE(app.stored("address").find("\"Sankt Beispiel an der Langen") !=
                     std::string::npos);
}

static void test_suggests_streets_while_typing() {
    AddressSetup app;
    app.type_zip("Deutschland", "28195");
    app.run_for(1500);
    app.type("am");
    app.run_for(2000);
    ASSERT_SHOWS(app, "Am Brill");
    ASSERT_SHOWS(app, "Am Dom");
    ASSERT_SHOWS(app, "+5");
    const int requests = app.count_requests("/Streets?");

    // All of them are known by now.
    app.type(" wa");
    ASSERT_SHOWS(app, "Am Wall");
    ASSERT_SHOWS(app, "Am Wandrahm");
    app.run_for(2000);
    TEST_ASSERT_EQUAL(requests, app.count_requests("/Streets?"));

    app.tap(kIconBackspace);
    app.tap(kIconBackspace);
    app.tap("+5");
    ASSERT_SHOWS(app, "Straße wählen");
    app.tap("Am Landherrnamt");
    ASSERT_SHOWS(app, "Hausnummer, Am Landherrnamt");
}

static void test_a_small_place_has_suggestions_from_the_first_letter() {
    AddressSetup app;
    app.all_streets = ok(directory({"Dorfstr.", "Straße des Friedens", "Große Gasse", "Älplerweg"}));
    app.type_zip("Deutschland", "28195");
    app.run_for(1500);
    ASSERT_SHOWS(app, "Dorfstraße");
    for (const auto& [typed, street] :
         {std::pair{"d", "Dorfstraße"}, std::pair{"dorfstras", "Dorfstraße"},
          std::pair{"Dorfstr.", "Dorfstraße"}, std::pair{"strasse des", "Straße des Friedens"},
          std::pair{"grosse g", "Große Gasse"}, std::pair{"alp", "Älplerweg"}}) {
        app.type(typed);
        TEST_ASSERT_TRUE_MESSAGE(app.shows(street), typed);
        for (size_t i = 0; i < std::strlen(typed); ++i) app.tap(kIconBackspace);
    }
    app.run_for(2000);
    TEST_ASSERT_EQUAL(1, app.count_requests("/Streets?"));
}

static void test_one_request_covers_quick_typing() {
    AddressSetup app;
    app.type_zip("Deutschland", "28195");
    app.run_for(2000);
    const int requests = app.count_requests("/Streets?");
    app.type("am mark");  // quicker than any answer
    app.run_for(3000);
    ASSERT_SHOWS(app, "Am Markt");
    TEST_ASSERT_LESS_OR_EQUAL(requests + 2, app.count_requests("/Streets?"));
}

static void test_everything_can_be_typed_if_the_lookup_fails() {
    const std::vector<PcPlatform::Answer> failures = {
        {{0}, ""}, {{500}, "Error"}, {{200}, "<html>"}, {{200}, "[{\"name\":\"Bre"}, {{429}, ""}};
    for (const PcPlatform::Answer& failure : failures) {
        AddressSetup app;
        app.places = app.all_streets = app.some_streets = failure;
        app.type_zip("Deutschland", "28195");
        ASSERT_SHOWS(app, "Suche nicht erreichbar. Ort:");
        app.type("Bremen");
        app.tap("Weiter");
        app.type("Am Markt");
        app.run_for(2000);
        ASSERT_SHOWS(app, "Gerade keine Vorschläge, bitte ganz eintippen");
        app.tap("Weiter");
        app.type("21");
        app.check();
        ASSERT_SHOWS(app, "Wertstoff");
        TEST_ASSERT_EQUAL_STRING(kTownHallJson.c_str(), app.stored_address().c_str());
    }
}

static void test_a_slow_lookup_holds_nobody_up() {
    AddressSetup app;
    app.platform.set_answer_time(30000);
    app.tap("Deutschland");
    app.type("28195");
    app.tap("Selbst eintippen");
    app.type("Bremen");
    app.tap("Weiter");
    app.type("Am Markt");
    app.tap("Weiter");
    app.type("21");
    app.tap("Prüfen");
    app.run_for(61000);
    ASSERT_SHOWS(app, "Wertstoff");
}

static void test_a_slow_lookup_gives_up_by_itself() {
    AddressSetup app;
    app.platform.set_answer_time(30000);
    app.tap("Deutschland");
    app.type("28195");
    app.run_for(9000);
    ASSERT_SHOWS(app, "Suche nicht erreichbar. Ort:");
}

static void test_an_unknown_postal_code_can_still_be_used() {
    AddressSetup app;
    app.places = ok("[]");
    app.type_zip("Deutschland", "99999");
    ASSERT_SHOWS(app, "Postleitzahl nicht gefunden. Ort:");
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Postleitzahl");
    ASSERT_SHOWS(app, "99999");
}

static void test_umlauts_accents_and_additions_to_the_house_number() {
    AddressSetup app;
    app.type_zip("Deutschland", "28195");
    app.type("Allée Çöß");
    app.tap("Weiter");
    app.type("12a-c/3 x");
    app.check();
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_EQUAL_STRING(
        "{\"street\":\"Allée Çöß\",\"houseNumber\":\"12a-c/3 x\",\"zip\":\"28195\",\"city\":"
        "\"Bremen\",\"country\":\"DE\"}",
        app.stored_address().c_str());
}

static void test_the_overview_shows_every_name() {
    AddressSetup app;
    app.dates = {{400}};
    app.tap_in_list("Belgien");
    app.type("1000");
    app.type("București");
    app.tap("Weiter");
    app.type("Șoseaua Ōtani");
    ASSERT_SHOWS(app, "Straße in 1000 București");
    app.tap("Weiter");
    app.type("1");
    app.check();
    app.tap("Adresse ändern");
    ASSERT_SHOWS(app, "București");
    ASSERT_SHOWS(app, "Șoseaua Ōtani");
    app.save("de-overview-romanian");

    // From a browser it may contain anything.
    save_location(app.platform, {{"Улиц Мира", "1", "1000", "Bruxelles", "BE"}, kDefaultTimeZone, ""});
    app.restart();
    app.run_for(1500);
    app.tap("Adresse ändern");
    ASSERT_SHOWS(app, "???? ????");
    app.save("de-overview-unknown-letters");
}

static void test_all_sides_have_the_same_limits_for_an_address() {
    const std::string page = file("lib/core/src/web/address.html");
    for (const auto& [id, limit] : {std::pair{"city", kLongestCity}, std::pair{"street", kLongestStreet},
                                    std::pair{"house_number", kLongestHouseNumber}}) {
        const std::string input = std::string("<input id=\"") + id + "\" autocomplete=\"off\" maxlength=\"" +
                                  std::to_string(limit) + "\"";
        TEST_ASSERT_TRUE_MESSAGE(page.find(input) != std::string::npos, input.c_str());
    }
    AddressSetup app;
    std::string longest;
    for (size_t i = 0; i < kLongestStreet; ++i) longest += "ß";  // counts as one character
    app.some_streets = app.all_streets = ok(directory({longest + "x"}));
    app.type_zip("Deutschland", "28195");
    app.type("ß");
    app.run_for(2000);
    app.tap(Point{100, 70});  // the suggestion
    app.type("1");
    app.check();
    ASSERT_SHOWS(app, "Der Name ist zu lang");
    app.tap("Weiter");  // the field has cut it
    app.check();
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_TRUE(load_location(app.platform)->address.street == longest);
}

static void test_missing_parts_are_asked_for() {
    AddressSetup app;
    app.tap("Deutschland");
    app.type("281");
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Diese Postleitzahl passt nicht zum Land");
    app.type("95");
    app.run_for(1500);
    app.tap(kIconShift);
    app.tap(" ");
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Bitte die Straße eingeben");
    app.tap(kIconBack);
    for (int i = 0; i < 6; ++i) app.tap(kIconBackspace);
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Bitte den Ort eingeben");
}

static void test_every_country_can_be_chosen() {
    const char* const countries[] = {
        "Andorra", "Australien", "Belgien", "Bulgarien", "Dänemark", "Deutschland", "Estland",
        "Finnland", "Frankreich", "Griechenland", "Irland", "Island", "Italien", "Japan", "Kanada",
        "Kroatien", "Lettland", "Liechtenstein", "Litauen", "Luxemburg", "Malta", "Monaco",
        "Neuseeland", "Niederlande", "Norwegen", "Polen", "Portugal", "Rumänien", "San Marino",
        "Schweden", "Schweiz", "Slowakei", "Slowenien", "Spanien", "Südafrika", "Tschechien",
        "Türkei", "Ungarn", "USA", "Vereinigtes Königreich", "Zypern", "Österreich"};
    TEST_ASSERT_EQUAL(42, std::size(countries));
    AddressSetup app;
    for (const char* country : countries) {
        TEST_ASSERT_TRUE_MESSAGE(locate(country), country);
    }
    // The likely ones need no scrolling.
    for (const char* country : {"Deutschland", "Österreich", "Schweiz", "Liechtenstein"}) {
        TEST_ASSERT_TRUE_MESSAGE(app.shows(country), country);
    }
}

static void test_countries_can_be_searched() {
    AddressSetup app;
    app.tap(kIconSearch);
    app.type("po");
    ASSERT_SHOWS(app, "Polen");
    ASSERT_SHOWS(app, "Portugal");
    app.tap("Portugal");
    ASSERT_SHOWS(app, "Welche Uhrzeit gilt?");
    app.tap("Ponta Delgada, Horta");
    ASSERT_SHOWS(app, "Postleitzahl");

    app.tap(kIconBack);
    app.tap(kIconBack);
    app.tap(kIconSearch);
    app.type("xx");
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Kein passendes Land");
}

static void test_postal_codes_follow_the_country() {
    // country, typed, sent
    const std::tuple<const char*, const char*, const char*> examples[] = {
        {"Polen", "00950", "00-950"},   {"Schweden", "11120", "111 20"},
        {"Lettland", "1050", "LV-1050"}, {"Japan", "1000001", "100-0001"},
        {"Niederlande", "1012 js", "1012 JS"}, {"Irland", "D02 X285", "D02 X285"}};
    for (const auto& [country, typed, sent] : examples) {
        AddressSetup app;
        app.tap(kIconSearch);
        app.type(country);
        app.tap("Weiter");
        app.type(typed);
        if (locate("Weiter") && app.shows("Postleitzahl")) app.tap("Weiter");
        ASSERT_SHOWS(app, "Ort");
        app.type("Test");
        app.tap("Weiter");
        ASSERT_SHOWS_NOT(app, "Vorschläge kommen beim Tippen");
        app.type("Test");
        app.tap("Weiter");
        app.check();
        TEST_ASSERT_EQUAL_MESSAGE(0, app.count_requests("openplz"), country);
        const std::string expected = std::string("\"zip\":\"") + sent + "\"";
        TEST_ASSERT_TRUE_MESSAGE(app.stored("address").find(expected) != std::string::npos,
                                 app.stored("address").c_str());
    }
}

// Local time in winter and summer, compared with known offsets from UTC
static void test_the_time_zone_follows_the_country() {
    struct Example {
        const char* country;
        const char* zone;
        const char* zip;
        int january;  // minutes east of UTC
        int july;
    };
    const Example examples[] = {
        {"Deutschland", nullptr, "28195", 60, 120},
        {"Vereinigtes Königreich", nullptr, "SW1A 2AA", 0, 60},
        {"Irland", nullptr, "D02 X285", 0, 60},
        {"Island", nullptr, "101", 0, 0},
        {"Finnland", nullptr, "00100", 120, 180},
        {"Türkei", nullptr, "34000", 180, 180},
        {"Japan", nullptr, "1000001", 540, 540},
        {"Spanien", "Las Palmas, Santa Cruz", "35001", 0, 60},
        {"Portugal", "Ponta Delgada, Horta", "9500150", -60, 0},
        {"USA", "New York, Atlanta, Miami", "10007", -300, -240},
        {"USA", "Phoenix, Tucson", "10007", -420, -420},
        {"USA", "Honolulu", "10007", -600, -600},
        {"Kanada", "Vancouver, Victoria, Whitehorse", "V5Y 1V4", -420, -420},
        {"Kanada", "St. John’s", "V5Y 1V4", -210, -150},
        {"Kanada", "Blanc-Sablon", "G0G 1C0", -240, -240},
        {"Kanada", "Rankin Inlet, Resolute", "X0C 0G0", -360, -300},
        {"Kanada", "Cambridge Bay", "X0B 0C0", -420, -360},
        {"Australien", "Sydney, Melbourne, Hobart", "2000", 660, 600},
        {"Australien", "Brisbane", "2000", 600, 600},
        {"Australien", "Darwin", "2000", 570, 570},
        {"Neuseeland", "Chatham Islands", "8016", 825, 765},
    };
    const auto offset = [](std::time_t time) {
        std::tm local{};
        localtime_r(&time, &local);
        return static_cast<int>((timegm(&local) - time) / 60);
    };
    for (const Example& example : examples) {
        AddressSetup app;
        app.tap(kIconSearch);
        app.type(example.country);
        app.tap("Weiter");
        if (example.zone) app.tap_in_list(example.zone);
        TEST_ASSERT_TRUE_MESSAGE(app.shows("Postleitzahl"), example.country);
        app.type(example.zip);
        if (app.shows("Postleitzahl")) app.tap("Weiter");  // no fixed length
        app.run_for(1500);
        if (app.shows("Ort")) {
            app.type("Test");
            app.tap("Weiter");
        }
        app.type("Test");
        app.tap("Weiter");
        app.check();
        app.restart();
        const std::string name = std::string(example.country) + " " + (example.zone ? example.zone : "");
        TEST_ASSERT_EQUAL_MESSAGE(example.january, offset(utc(2027, 1, 15, 12, 0)), name.c_str());
        TEST_ASSERT_EQUAL_MESSAGE(example.july, offset(utc(2027, 7, 15, 12, 0)), name.c_str());
    }
}

static void test_every_failure_has_a_message_and_keeps_the_input() {
    struct Failure {
        PcPlatform::Answer answer;
        const char* title;
        const char* hint;
    };
    PcPlatform::Answer limited{{429}, ""};
    limited.result.retry_after = "1700";
    const Failure failures[] = {
        {{{400}, "{}"}, "Adresse unbekannt",
         "Stimmt die Schreibweise? Sonst fehlen für diesen Ort noch Daten."},
        {{{404}, "{}"}, "Keine Termine",
         "Stimmt die Hausnummer? Zum Jahreswechsel fehlen oft noch Termine."},
        {ok(response({{"paper", {}}})), "Keine Termine",
         "Stimmt die Hausnummer? Zum Jahreswechsel fehlen oft noch Termine."},
        {limited, "Zu viele Anfragen", "Bitte in etwa 29 Minuten noch einmal versuchen."},
        {{{429}, ""}, "Zu viele Anfragen", "Bitte später noch einmal versuchen."},
        {{{0}, ""}, "Kein Internet",
         "Die Termine waren nicht erreichbar. Hat der Router Internet?"},
        {{{500}, ""}, "Dienst fehlerhaft",
         "Der Dienst binable hat gerade ein Problem. Bitte später noch einmal versuchen."},
    };
    for (const Failure& failure : failures) {
        AddressSetup app;
        app.dates = failure.answer;
        app.enter_town_hall();
        app.check();
        TEST_ASSERT_TRUE_MESSAGE(app.shows(failure.title), failure.title);
        TEST_ASSERT_TRUE_MESSAGE(app.shows(failure.hint), failure.hint);
        ASSERT_SHOWS(app, "Am Markt 21, 28195 Bremen");
        TEST_ASSERT_EQUAL_STRING("", app.layout_problem().c_str());
        TEST_ASSERT_EQUAL_STRING("", app.stored("address").c_str());

        app.dates = ok(bremen());
        const bool no_dates = !std::strcmp(failure.title, "Keine Termine");
        TEST_ASSERT_EQUAL(no_dates, app.shows("Trotzdem speichern"));
        app.tap(no_dates ? "Adresse ändern" : "Nochmal");
        if (no_dates) app.tap("Prüfen");
        app.run_for(1500);
        ASSERT_SHOWS(app, "Wertstoff");
    }
}

static void test_an_address_without_dates_can_be_saved_anyway() {
    for (const PcPlatform::Answer& none :
         {PcPlatform::Answer{{404}, "{}"}, ok(response({{"paper", {}}}))}) {
        AddressSetup app;
        app.dates = none;
        app.enter_town_hall();
        app.check();
        app.tap("Trotzdem speichern");
        ASSERT_SHOWS(app, "Noch keine neuen Termine veröffentlicht");
        TEST_ASSERT_EQUAL_STRING(kTownHallJson.c_str(), app.stored_address().c_str());
        app.restart();
        ASSERT_SHOWS(app, "Noch keine neuen Termine veröffentlicht");
        TEST_ASSERT_EQUAL(1, app.count_requests("binable"));

        // It keeps asking once a day.
        app.pass_hours(24);
        TEST_ASSERT_EQUAL(2, app.count_requests("binable"));
        app.dates = ok(bremen());
        app.pass_hours(24);
        TEST_ASSERT_EQUAL(3, app.count_requests("binable"));
        ASSERT_SHOWS(app, "Wertstoff");
    }
}

static void test_says_when_the_address_could_not_be_stored() {
    AddressSetup app;
    app.enter_town_hall();
    app.platform.set_storage_broken(true);
    app.check();
    ASSERT_SHOWS(app, "Nicht gespeichert");
    ASSERT_SHOWS(app, "Die Adresse stimmt, aber der Speicher des Geräts funktioniert nicht.");
    ASSERT_SHOWS(app, "Am Markt 21, 28195 Bremen");
    app.save("de-failure-not-stored");

    app.dates = {{404}, "{}"};
    app.tap("Nochmal");
    app.run_for(1500);
    app.tap("Trotzdem speichern");
    ASSERT_SHOWS(app, "Nicht gespeichert");

    app.platform.set_storage_broken(false);
    app.dates = ok(bremen());
    app.tap("Nochmal");
    app.run_for(1500);
    ASSERT_SHOWS(app, "Wertstoff");
    app.restart();
    ASSERT_SHOWS(app, "Wertstoff");
}

static void test_a_wrong_address_can_be_corrected() {
    AddressSetup app;
    app.dates = {{400}, "{}"};
    app.enter_town_hall();
    app.tap(kIconBackspace);
    app.check();
    app.tap("Adresse ändern");
    for (const char* part : {"Am Markt", "2", "28195", "Bremen", "Deutschland"}) {
        TEST_ASSERT_TRUE_MESSAGE(app.shows(part), part);
    }
    app.tap("2");
    app.type("1");
    app.tap("Weiter");
    ASSERT_SHOWS(app, "21");

    app.tap("Am Markt");
    app.run_for(2500);
    ASSERT_SHOWS(app, "Straße in 28195 Bremen");
    for (int i = 0; i < 5; ++i) app.tap(kIconBackspace);
    app.type("wall");
    app.run_for(1000);
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Zum Ändern antippen");

    app.dates = ok(bremen());
    app.check();
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_TRUE(app.stored("address").find("\"Am wall\",\"houseNumber\":\"21\"") !=
                     std::string::npos);
}

static void test_without_internet_the_wifi_can_be_changed_without_losing_the_address() {
    AddressSetup app;
    app.enter_town_hall();
    app.platform.set_online(false);
    app.check();
    ASSERT_SHOWS(app, "Kein Internet");
    app.platform.set_networks({{"Neu", ""}});
    app.tap("WLAN ändern");
    app.run_for(2000);
    app.tap("Neu");
    app.platform.set_online(true);
    app.run_for(2500);
    ASSERT_SHOWS(app, "Am Markt");
    app.check();
    ASSERT_SHOWS(app, "Wertstoff");
}

static void test_going_back_keeps_what_was_typed() {
    AddressSetup app;
    app.enter_town_hall();
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Straße in 28195 Bremen");
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Ort");
    ASSERT_SHOWS(app, "Bremen");
    app.tap("Weiter");
    app.tap("Weiter");
    ASSERT_SHOWS(app, "Hausnummer, Am Markt");
    ASSERT_SHOWS(app, "21");
}

static void test_waits_for_the_clock_without_asking_again() {
    AddressSetup app("de", std::nullopt);
    app.enter_town_hall();
    app.check();
    ASSERT_SHOWS(app, "Gleich fertig");
    ASSERT_SHOWS(app, "Warte auf die Uhrzeit aus dem Internet.");
    app.save("de-waiting");
    app.set_time(kNow);
    ASSERT_SHOWS(app, "Wertstoff");
    app.run_for(5000);
    TEST_ASSERT_EQUAL(1, app.count_requests("binable"));
}

// The device has an address, but the first dates have never arrived.
static void test_a_stored_address_can_be_changed_during_a_fetch() {
    AddressSetup app;
    save_location(app.platform, {{"Alt", "1", "28195", "Bremen", "DE"}, kDefaultTimeZone, ""});
    app.platform.set_answer_time(5000);
    app.restart();
    ASSERT_SHOWS(app, "Alt 1, 28195 Bremen");
    app.tap("Adresse ändern");
    app.run_for(6000);
    ASSERT_SHOWS(app, "Zum Ändern antippen");  // the dates of the old address do not interrupt
    app.tap("1");
    app.type("2");
    app.tap("Weiter");
    app.tap("Prüfen");
    app.run_for(6000);
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_TRUE(app.stored("address").find("\"12\"") != std::string::npos);
}

// The setup vanishes while its street lookup is still running.
static void test_a_forgotten_lookup_does_not_block_later_requests() {
    AddressSetup app;
    save_location(app.platform, {{"Alt", "1", "28195", "Bremen", "DE"}, kDefaultTimeZone, ""});
    app.platform.set_answer_time(5000);
    app.restart();
    app.tap("Adresse ändern");
    app.run_for(6000);
    app.tap("Alt");
    app.run_for(500);
    app.tap(kIconBack);
    app.tap(kIconBack);
    ASSERT_SHOWS(app, "Wertstoff");
    TEST_ASSERT_EQUAL(1, app.count_requests("/Streets?"));
    TEST_ASSERT_EQUAL(1, app.count_requests("binable"));
    app.pass_hours(25);
    TEST_ASSERT_EQUAL(2, app.count_requests("binable"));
}

static void test_the_wifi_is_named_when_it_is_lost() {
    AddressSetup app;
    save_location(app.platform, {{"Am Markt", "21", "28195", "Bremen", "DE"}, "", ""});
    app.platform.set_online(false);
    app.restart();
    ASSERT_SHOWS(app, "WLAN getrennt");
    ASSERT_SHOWS(app, "Test");
    app.save("de-offline");
}

static void test_every_address_page_fits_in_both_languages() {
    for (const std::string language : {"de", "en"}) {
        const bool german = language == "de";
        const auto t = [&](const char* de, const char* en) { return german ? de : en; };
        AddressSetup app(language);
        app.save(language + "-countries");
        app.drag({160, 220}, {160, 80});
        app.save(language + "-countries-more");
        app.tap(kIconSearch);
        app.save(language + "-search");
        app.type("s");
        app.save(language + "-search-s");
        app.tap(kIconBack);
        app.tap(kIconSearch);
        app.type(t("aus", "aus"));
        app.tap(t("Australien", "Australia"));
        app.save(language + "-time-zones");
        app.tap(kIconBack);
        app.tap(t("Deutschland", "Germany"));
        app.type("281");
        app.save(language + "-zip");
        app.places = ok(file("test/fixtures/openplz_at_places_8010.json"));
        app.type("95");
        app.save(language + "-searching-place");
        app.run_for(1500);
        app.save(language + "-places");
        app.tap("Graz");
        app.tap(kIconBack);
        app.tap(kIconBack);
        app.places = {{0}, ""};
        app.tap(kIconBackspace);
        app.type("6");
        app.run_for(1500);
        app.save(language + "-city");
        app.tap(kIconBack);
        app.places = ok(file("test/fixtures/openplz_de_places_28195.json"));
        app.tap(kIconBackspace);
        app.type("5");
        app.run_for(1100);
        app.save(language + "-street-searching");
        app.run_for(1500);
        app.type("a");
        app.save(language + "-street-a");
        app.type("m");
        app.run_for(1500);
        app.save(language + "-street-am");
        app.tap("+5");
        app.save(language + "-streets");
        app.tap(kIconBack);
        app.type(" m");
        app.save(language + "-street-am-m");
        app.type("x");
        app.save(language + "-street-none");
        app.tap(kIconBackspace);
        app.tap("Am Markt");
        app.type("21");
        app.save(language + "-house-number");
        app.dates = {{400}, "{}"};
        app.tap(t("Prüfen", "Check"));
        app.save(language + "-checking");
        for (const auto& [name, status] : {std::pair{"unknown", 400}, std::pair{"no-result", 404},
                                           std::pair{"limit", 429}, std::pair{"offline", 0},
                                           std::pair{"api-key", 401}, std::pair{"service", 500}}) {
            if (status != 400) {
                app.dates = {{status, status == 429 ? "1700" : ""}, ""};
                if (locate(t("Nochmal", "Try again"))) {
                    app.tap(t("Nochmal", "Try again"));
                } else {  // no dates
                    app.tap(t("Adresse ändern", "Edit address"));
                    app.tap(t("Prüfen", "Check"));
                }
            }
            app.run_for(1500);
            app.save(language + "-failure-" + name);
        }
        app.tap(t("Adresse ändern", "Edit address"));
        app.save(language + "-overview");
        app.tap(t("Deutschland", "Germany"));
        app.tap(kIconSearch);
        app.type(t("span", "spain"));
        app.tap(t("Spanien", "Spain"));
        app.tap("Las Palmas, Santa Cruz");
        app.type("35001");
        app.type("Las Palmas de Gran Canaria");
        app.tap(t("Weiter", "Next"));
        app.save(language + "-street-plain");
        app.type("Avenida de los Juegos Panamericanos");
        app.tap(t("Weiter", "Next"));
        app.type("1234-1236a");
        app.tap(t("Prüfen", "Check"));
        app.run_for(1500);
        app.save(language + "-failure-long");
        app.tap(t("Adresse ändern", "Edit address"));
        app.save(language + "-overview-long");
    }
}

void run_address_tests() {
    RUN_TEST(test_leads_from_the_country_to_the_dates);
    RUN_TEST(test_a_unique_place_needs_no_tap);
    RUN_TEST(test_a_postal_code_with_several_places_asks_which);
    RUN_TEST(test_districts_of_a_town_count_as_one_place);
    RUN_TEST(test_numbers_of_a_swiss_town_count_as_one_place);
    RUN_TEST(test_a_directory_that_never_ends_is_refused);
    RUN_TEST(test_damaged_characters_in_the_directory_do_no_harm);
    RUN_TEST(test_a_late_answer_does_not_change_what_a_row_means);
    RUN_TEST(test_places_do_not_survive_a_change_of_the_country);
    RUN_TEST(test_a_suggestion_that_is_too_long_is_not_ignored);
    RUN_TEST(test_a_slow_lookup_gives_up_by_itself);
    RUN_TEST(test_a_forgotten_lookup_does_not_block_later_requests);
    RUN_TEST(test_suggests_streets_while_typing);
    RUN_TEST(test_a_small_place_has_suggestions_from_the_first_letter);
    RUN_TEST(test_one_request_covers_quick_typing);
    RUN_TEST(test_everything_can_be_typed_if_the_lookup_fails);
    RUN_TEST(test_a_slow_lookup_holds_nobody_up);
    RUN_TEST(test_an_unknown_postal_code_can_still_be_used);
    RUN_TEST(test_umlauts_accents_and_additions_to_the_house_number);
    RUN_TEST(test_the_overview_shows_every_name);
    RUN_TEST(test_all_sides_have_the_same_limits_for_an_address);
    RUN_TEST(test_missing_parts_are_asked_for);
    RUN_TEST(test_every_country_can_be_chosen);
    RUN_TEST(test_countries_can_be_searched);
    RUN_TEST(test_postal_codes_follow_the_country);
    RUN_TEST(test_the_time_zone_follows_the_country);
    RUN_TEST(test_every_failure_has_a_message_and_keeps_the_input);
    RUN_TEST(test_an_address_without_dates_can_be_saved_anyway);
    RUN_TEST(test_says_when_the_address_could_not_be_stored);
    RUN_TEST(test_a_wrong_address_can_be_corrected);
    RUN_TEST(test_without_internet_the_wifi_can_be_changed_without_losing_the_address);
    RUN_TEST(test_going_back_keeps_what_was_typed);
    RUN_TEST(test_waits_for_the_clock_without_asking_again);
    RUN_TEST(test_a_stored_address_can_be_changed_during_a_fetch);
    RUN_TEST(test_the_wifi_is_named_when_it_is_lost);
    RUN_TEST(test_every_address_page_fits_in_both_languages);
}
