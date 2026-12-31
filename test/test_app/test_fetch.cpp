#include "../support/app_driver.h"
#include "../support/responses.h"

#include <filesystem>

#include "dates_request.h"
#include "location.h"
#include "schedule.h"

using namespace tonnenticker;

static const Location kTownHall{{"Am Markt", "21", "28195", "Bremen", "DE"}, kDefaultTimeZone, ""};

// Noon in UTC: the everyday view, and far from midnight
static const std::time_t kStart = utc(2027, 1, 4, 11, 0);
constexpr uint32_t kFetchSecond = 5 * 3600;  // of the day, chosen by chance: 5:00 UTC

static PcPlatform::Answer ok(const std::string& body) { return {{200}, body}; }
static PcPlatform::Answer failed(int status) { return {{status}, "{\"error\":\"Example\"}"}; }

// A device with an address, and a server that answers it.
struct Device {
    AppDriver app;
    PcPlatform::Answer answer;
    std::vector<std::time_t> requests;  // when they were made
    HttpRequest latest;

    explicit Device(PcPlatform::Answer answer, const std::string& stored = "",
                    std::optional<std::time_t> time = kStart, bool online = true,
                    const Location& location = kTownHall)
        : app(time, stored), answer(std::move(answer)) {
        app.platform.set_random(kFetchSecond);
        app.platform.set_online(online);
        app.platform.set_server([this](const HttpRequest& request) {
            requests.push_back(app.platform.utc_time().value_or(0));
            latest = request;
            return this->answer;
        });
        app.platform.store_wifi("Test");
        save_location(app.platform, location);
        app.restart();
        app.run_for(1500);
    }
};

static void save(const AppDriver& app, const std::string& name) {
    std::filesystem::create_directories(".pio/screenshots");
    TEST_ASSERT_TRUE(app.platform.save_png(".pio/screenshots/fetch-" + name + ".png"));
}

static std::string paper(const std::vector<std::string>& dates) {
    return response({{"paper", dates}});
}

static void test_fetches_the_dates_of_the_address() {
    Device device(ok(bremen()));

    ASSERT_SHOWS(device.app, "Mittwoch");
    ASSERT_SHOWS(device.app, "Wertstoff");
    TEST_ASSERT_EQUAL(1, device.requests.size());
    TEST_ASSERT_EQUAL_STRING("https://binable.app/api/fetch", device.latest.url.c_str());
    TEST_ASSERT_EQUAL_STRING("{\"street\":\"Am Markt\",\"houseNumber\":\"21\",\"zip\":\"28195\","
                             "\"city\":\"Bremen\",\"country\":\"DE\"}",
                             device.latest.json.c_str());
    TEST_ASSERT_EQUAL_STRING("", device.latest.authorization.c_str());
}

static void test_sends_special_characters_and_the_api_key() {
    const Location location{{"Weg \"A\\B\"", "1 a", "1010", "Wörth\n", "AT"}, "", "test-key"};
    Device device(ok(bremen()), "", kStart, true, location);

    TEST_ASSERT_EQUAL_STRING("{\"street\":\"Weg \\\"A\\\\B\\\"\",\"houseNumber\":\"1 a\","
                             "\"zip\":\"1010\",\"city\":\"Wörth\\u000a\",\"country\":\"AT\"}",
                             device.latest.json.c_str());
    TEST_ASSERT_EQUAL_STRING("ApiKey test-key", device.latest.authorization.c_str());
}

static void test_does_nothing_without_an_address() {
    AppDriver app(kStart, bremen());
    int requests = 0;
    app.platform.set_online(true);
    app.platform.set_server([&](const HttpRequest&) {
        ++requests;
        return failed(500);
    });
    app.pass_hours(24);
    TEST_ASSERT_EQUAL(0, requests);
}

static void test_uses_the_time_zone_of_the_address() {
    Location lisbon = kTownHall;
    lisbon.time_zone = "WET0WEST,M3.5.0/1,M10.5.0";
    // 15:00 in Lisbon, one hour later than in Bremen
    Device device(ok(""), paper({"2027-01-05"}), utc(2027, 1, 4, 14, 59, 50), false, lisbon);
    ASSERT_SHOWS_NOT(device.app, "Heute rausstellen");
    device.app.run_for(10000);
    ASSERT_SHOWS(device.app, "Heute rausstellen");
}

static void test_fetches_once_a_day_at_the_random_time() {
    Device device(ok(bremen()));
    device.app.pass_hours(4 * 24);

    TEST_ASSERT_EQUAL(5, device.requests.size());
    for (int day = 1; day <= 4; ++day) {
        TEST_ASSERT_INT_WITHIN(10, utc(2027, 1, 4 + day, 5, 0), device.requests[day]);
    }
}

static void test_a_restart_changes_neither_the_time_nor_the_number_of_requests() {
    Device device(ok(bremen()));
    device.app.platform.set_random(7);
    for (int i = 0; i < 24; ++i) {
        device.app.restart();
        device.app.pass_hours(1);
        device.app.run_for(1500);  // a restart would interrupt a running request
    }
    TEST_ASSERT_EQUAL(2, device.requests.size());
    TEST_ASSERT_INT_WITHIN(10, utc(2027, 1, 5, 5, 0), device.requests[1]);
}

static void test_new_dates_replace_the_old_ones() {
    Device device(ok(paper({"2027-01-20"})), paper({"2027-01-06"}));
    ASSERT_SHOWS(device.app, "20. Januar");
    ASSERT_SHOWS_NOT(device.app, "6. Januar");
}

static void test_repeats_failed_requests_less_and_less_often() {
    Device device(failed(500), bremen());
    device.app.pass_hours(3 * 24);

    const std::vector<std::time_t>& requests = device.requests;
    TEST_ASSERT_INT_WITHIN(10, 5 * 60, requests[1] - requests[0]);
    for (size_t i = 2; i < requests.size(); ++i) {
        const std::time_t before = requests[i - 1] - requests[i - 2];
        const std::time_t gap = requests[i] - requests[i - 1];
        TEST_ASSERT_GREATER_OR_EQUAL(before - 10, gap);
        TEST_ASSERT_LESS_THAN(6 * 3600 + 11, gap);
    }
    TEST_ASSERT_LESS_THAN(20, requests.size());
    ASSERT_SHOWS(device.app, "Dienstag");  // the stored dates are still there
}

static void test_a_restart_does_not_shorten_the_wait_after_a_failure() {
    Device device(failed(500));
    for (int i = 0; i < 28; ++i) {
        device.app.restart();
        device.app.run_for(10000);
    }
    TEST_ASSERT_EQUAL(1, device.requests.size());
    device.app.pass_hours(0.1);
    TEST_ASSERT_EQUAL(2, device.requests.size());
}

static void test_a_success_returns_to_the_daily_time() {
    Device device(failed(500));
    device.app.pass_hours(1);
    device.answer = ok(bremen());
    device.app.pass_hours(2);
    ASSERT_SHOWS(device.app, "Mittwoch");
    const size_t requests = device.requests.size();
    device.app.pass_hours(20);
    TEST_ASSERT_EQUAL(requests + 1, device.requests.size());
    TEST_ASSERT_INT_WITHIN(10, utc(2027, 1, 5, 5, 0), device.requests.back());
}

static void test_waits_as_long_as_the_server_says() {
    const std::time_t reset = kStart + 5 * 3600;
    const HttpResult limits[] = {
        {429, "18000"},
        {429, "Mon, 04 Jan 2027 16:00:00 GMT"},
        {429, std::to_string(reset)},
        {429, "", std::to_string(reset)},
        {503, "18000"},
    };
    for (const HttpResult& limit : limits) {
        Device device({limit, "{\"error\":\"Rate limit exceeded.\"}"}, bremen());
        device.app.pass_hours(2.4);
        device.app.restart();
        device.app.pass_hours(2.5);
        TEST_ASSERT_EQUAL_MESSAGE(1, device.requests.size(), limit.retry_after.c_str());
        device.answer = ok(bremen());
        device.app.pass_hours(0.2);
        TEST_ASSERT_EQUAL_MESSAGE(2, device.requests.size(), limit.retry_after.c_str());
    }
}

static void test_a_rate_limit_without_a_usable_time() {
    for (const char* text : {"", "soon", "-5", "99999999999999999999"}) {
        Device device({{429, text}, ""});
        device.app.pass_hours(0.9);
        TEST_ASSERT_EQUAL_MESSAGE(1, device.requests.size(), text);
        device.app.pass_hours(24 * 8);
        TEST_ASSERT_GREATER_THAN_MESSAGE(1, device.requests.size(), text);
    }
}

static void test_a_bad_response_never_replaces_future_dates() {
    const std::string good = bremen();
    const PcPlatform::Answer bad[] = {
        ok(""), ok("{}"), ok("<html>Login</html>"), ok(response({})), ok(paper({})),
        ok(paper({"2026-12-01"})),  // only past dates
        ok(good.substr(0, good.size() - 1)), failed(400), failed(401), failed(404), failed(429),
        failed(500), failed(0), {{0}, good}, {{500}, good},
    };
    for (const PcPlatform::Answer& answer : bad) {
        Device device(answer, paper({"2027-01-06"}));
        TEST_ASSERT_EQUAL(1, device.requests.size());
        ASSERT_SHOWS(device.app, "6. Januar");
        device.app.restart();
        ASSERT_SHOWS(device.app, "6. Januar");
        device.app.pass_hours(1);  // and it is not taken for a success
        TEST_ASSERT_GREATER_THAN(1, answer.result.status == 429 ? 2 : device.requests.size());
    }
}

// The names would fill the memory of the device, and so would the dates.
static void test_an_endless_response_is_refused_as_a_whole() {
    std::vector<Dates> many_types, many_dates{{"paper", {"2027-01-07"}}};
    for (int i = 0; i < 200; ++i) many_types.push_back({"t" + std::to_string(i), {"2027-01-07"}});
    for (int i = 0; i < 5000; ++i) many_dates[0].dates.push_back("2027-01-07");
    std::vector<Dates> long_names;
    for (int i = 0; i < 30; ++i) {
        long_names.push_back(
            {"t" + std::to_string(i) + std::string(240, 'k'), {"2027-01-07"}, std::string(250, 'n')});
    }
    std::vector<Dates> only_names = many_types;
    for (Dates& type : only_names) type.dates.clear();
    only_names.push_back({"paper", {"2027-01-07"}});
    for (const auto& types : {many_types, many_dates, long_names, only_names}) {
        Device device(ok(response(types)), paper({"2027-01-06"}));
        ASSERT_SHOWS(device.app, "6. Januar");
    }
}

static void test_a_full_calendar_is_no_problem() {
    std::vector<Dates> types;
    for (const Known& type : kKnown) {
        types.push_back({type.key, {}});
        for (int week = 0; week < 53; ++week) {
            const std::time_t day = kStart + (3 + 7 * week) * 86400;
            char date[11];
            std::strftime(date, sizeof date, "%Y-%m-%d", std::gmtime(&day));
            types.back().dates.push_back(date);
        }
    }
    Device device(ok(response(types)));
    ASSERT_SHOWS(device.app, "7. Januar");
    device.app.restart();
    ASSERT_SHOWS(device.app, "7. Januar");
}

static void test_escaped_characters_count_towards_the_longest_text() {
    std::string name;
    for (int i = 0; i < 1000; ++i) name += "\\u00e4\\n";
    Device device(ok(response({{"x", {"2027-01-07"}, name}})), paper({"2027-01-06"}));
    ASSERT_SHOWS(device.app, "6. Januar");
}

static void test_a_partly_broken_response_is_refused_as_a_whole() {
    const auto dates = [](const std::string& value) {
        return "{\"typeMap\":{},\"collections\":{\"paper\":{\"dates\":" + value + "}}}";
    };
    const std::string good = dates("[\"2027-01-07\"]");
    const auto with = [&](const std::string& value) {
        return good.substr(0, good.size() - 1) + ",\"next\":" + value + "}";
    };
    const auto refused = [](const std::string& body) {
        Device device(ok(body), paper({"2027-01-06"}));
        TEST_ASSERT_TRUE_MESSAGE(device.app.shows("6. Januar"), body.c_str());
    };
    for (const char* value : {"[\"2027-01-07\",null]", "[\"2027-01-07\",5]", "[\"2027-01-07\",{}]",
                              "[\"2027-01-07\",[\"2027-01-08\"]]", "{\"a\":\"2027-01-07\"}", "null",
                              "\"2027-01-07\"", "[\"2027-01-07\"],\"next\":{\"a\":tru}"}) {
        refused(dates(value));
    }
    refused("{\"typeMap\":null," + good.substr(good.find("\"coll")));
    refused("{\"typeMap\":{\"x\":5}," + good.substr(good.find("\"coll")));
    refused("[" + good + "]");
    refused("{\"collections\":{\"bio\":null,\"paper\":{\"dates\":[\"2027-01-07\"]}}}");
    refused("{\"collections\":{\"bio\":{},\"paper\":{\"dates\":[\"2027-01-07\"]}}}");
    refused("{\"collections\":{\"paper\":{\"dates\":[\"2027-01-07\"]},\"bio\":{\"next\":null}}}");
    refused("{\"typeMap\":{\"x\":\"line\nbreak\"}," + good.substr(good.find("\"coll")));
    for (const char* value : {"tru", "truee", "nul", "-", "01", "1.", ".5", "1e", "1-2", "+1"}) {
        refused(with(value));
    }
    for (const char* value : {"true", "false", "null", "0", "-0.5", "12e+3", "1.25E-7"}) {
        Device device(ok(with(value)), paper({"2027-01-06"}));
        TEST_ASSERT_TRUE_MESSAGE(device.app.shows("7. Januar"), value);
    }
}

static void test_dates_that_cannot_be_stored_are_fetched_again() {
    Device device(ok(paper({"2027-01-07"})), paper({"2027-01-06"}), kStart, false);
    device.app.platform.set_storage_broken(true);
    device.app.platform.set_online(true);
    device.app.run_for(1500);
    ASSERT_SHOWS(device.app, "7. Januar");
    device.app.pass_hours(0.1);
    TEST_ASSERT_EQUAL(2, device.requests.size());

    device.app.platform.set_storage_broken(false);
    device.app.pass_hours(0.3);
    TEST_ASSERT_EQUAL(3, device.requests.size());
    device.app.pass_hours(10);  // stored now, so there is no reason to ask again today
    TEST_ASSERT_EQUAL(3, device.requests.size());
    device.app.platform.set_online(false);
    device.app.restart();
    ASSERT_SHOWS(device.app, "7. Januar");
}

// Copying the name once per date would need far more memory than the device has.
static void test_a_repeated_date_with_a_long_name_needs_little_memory() {
    Schedule schedule;
    schedule.bins.push_back({WasteType::kUnknown, std::string(250, 'n'), std::string(250, 'k')});
    schedule.pickups.assign(800, {*parse_day("2027-01-07"), 0});
    const std::vector<Collection> collections = upcoming(schedule, *parse_day("2027-01-01"), 1);
    TEST_ASSERT_EQUAL(1, collections.size());
    TEST_ASSERT_EQUAL(1, collections[0].bins.size());
    TEST_ASSERT_EQUAL(1, collections[0].bins.capacity());
}

static void test_an_unknown_type_called_like_a_known_one_stays_unknown() {
    Device device(ok(response({{"x1", {"2027-01-06"}, "paper"}, {"x2", {"2027-01-06"}, "paper"}})));
    const std::vector<std::string> before = device.app.visible_texts();
    ASSERT_SHOWS(device.app, "paper");
    device.app.platform.set_online(false);
    device.app.restart();
    assert_texts(device.app, before);
}

static void test_no_dates_yet_is_not_a_failure_once_the_old_ones_are_over() {
    for (const PcPlatform::Answer& answer : {ok(paper({"2026-12-30"})), failed(404)}) {
        Device device(answer, paper({"2026-12-30"}));
        device.app.pass_hours(5 * 24);
        TEST_ASSERT_EQUAL(6, device.requests.size());
        assert_texts(device.app, {"Noch keine neuen Termine veröffentlicht",
                                  "Neue Termine erscheinen hier von selbst."});
    }
}

static void test_stored_dates_survive_a_restart_without_internet() {
    Device device(ok(response({{"paper", {"2026-12-09", "2027-01-06"}},
                               {"textiles", {"2027-01-07"}, "Alt\\\"kleider"}})));
    device.app.platform.set_online(false);
    device.app.restart();
    assert_texts(device.app,
                 {"Mittwoch", "in 2 Tagen", "6. Januar", "Papier", "Do 7. Jan", "Alt\"kleider"});
}

// After a power cut the clock is unknown until the internet is back.
static void test_shows_the_stored_dates_without_a_known_time() {
    Device device(ok(bremen()));
    device.app.pass_hours(2 * 24);  // after noon on the 6th
    device.app.platform.set_online(false);
    device.app.platform.set_utc_time(std::nullopt);
    device.app.restart();
    save(device.app, "time-unknown");
    assert_texts(device.app, {"Mittwoch", "6. Januar", "Papier", "Wertstoff", "Di 12. Jan",
                              "Weihnachtsbaum", "Mi 13. Jan", "Restmüll", "Bio",
                              "Uhrzeit noch unbekannt"});
    assert_layout(device.app);
    TEST_ASSERT_EQUAL(0, device.app.platform.led().blue);

    device.app.platform.set_online(true);
    device.app.set_time(utc(2027, 1, 7, 12, 0));
    ASSERT_SHOWS(device.app, "in 5 Tagen");
}

static void test_starting_offline_fetches_as_soon_as_possible() {
    Device device(ok(bremen()), "", std::nullopt, false);
    device.app.pass_hours(10);
    device.app.platform.set_online(true);
    device.app.run_for(2000);
    TEST_ASSERT_EQUAL(0, device.requests.size());  // the time is still missing

    device.app.set_time(kStart);
    device.app.run_for(1500);
    TEST_ASSERT_EQUAL(1, device.requests.size());
    ASSERT_SHOWS(device.app, "Mittwoch");
}

static void test_a_missed_request_is_made_up_for_when_the_network_is_back() {
    Device device(ok(bremen()));
    device.app.platform.set_online(false);
    device.app.pass_hours(30);
    TEST_ASSERT_EQUAL(1, device.requests.size());
    device.app.platform.set_online(true);
    device.app.run_for(1500);
    TEST_ASSERT_EQUAL(2, device.requests.size());
}

static void test_says_after_three_days_that_the_dates_are_old() {
    for (const bool english : {false, true}) {
        Device device(ok(bremen()));
        const char* hint =
            english ? "Last updated on 4 January" : "Zuletzt aktualisiert am 4. Januar";
        device.app.platform.store("language", english ? "en" : "de");
        device.answer = failed(500);
        device.app.restart();
        device.app.pass_hours(71.9);
        TEST_ASSERT_FALSE(device.app.shows(hint));
        device.app.pass_hours(0.2);
        save(device.app, english ? "outdated-en" : "outdated-de");
        TEST_ASSERT_TRUE(device.app.shows(hint));
        assert_layout(device.app);
        device.app.restart();
        TEST_ASSERT_TRUE(device.app.shows(hint));

        device.answer = ok(bremen());
        device.app.pass_hours(6);
        TEST_ASSERT_FALSE(device.app.shows(hint));
    }
}

static void test_the_hint_fits_with_few_dates_and_with_none() {
    for (const auto& dates : {paper({"2027-01-20"}), paper({"2027-01-06"})}) {
        Device device(ok(dates));
        device.app.platform.set_online(false);
        device.app.pass_hours(4 * 24);
        save(device.app, dates == paper({"2027-01-20"}) ? "outdated-last" : "outdated-none");
        ASSERT_SHOWS(device.app, "Zuletzt aktualisiert am 4. Januar");
        assert_layout(device.app);
    }
}

// The uptime starts again at zero after 49 days.
static void test_time_and_networks_survive_a_wrap_of_the_uptime() {
    PcPlatform platform;
    platform.set_networks({{"Test", "example-pass"}});
    platform.advance(UINT32_MAX - 1000);
    platform.set_utc_time(kStart);
    platform.start_wifi_scan();
    platform.start_wifi("Test", "example-pass");
    TEST_ASSERT_FALSE(platform.poll_wifi_scan().has_value());
    TEST_ASSERT_FALSE(platform.poll_wifi().has_value());
    platform.advance(3000);
    TEST_ASSERT_TRUE(platform.poll_wifi_scan().has_value());
    TEST_ASSERT_TRUE(platform.poll_wifi().has_value());
    platform.advance(UINT32_MAX - 2999);
    TEST_ASSERT_EQUAL(kStart + UINT32_MAX / 1000, *platform.utc_time());
}

static void test_recovers_from_a_clock_that_was_wrong() {
    Device device(ok(bremen()), "", utc(2030, 1, 1, 12, 0));
    TEST_ASSERT_EQUAL(1, device.requests.size());
    device.app.set_time(kStart);
    device.app.run_for(1500);
    TEST_ASSERT_EQUAL(2, device.requests.size());
    ASSERT_SHOWS(device.app, "Mittwoch");
}

// The setup checks an address with this before storing it, and says what is wrong.
static void test_tells_apart_why_there_are_no_dates() {
    const struct {
        PcPlatform::Answer answer;
        FetchError error;
    } cases[] = {
        {failed(404), FetchError::kNoResult},
        {ok(paper({})), FetchError::kNoResult},
        {failed(400), FetchError::kUnknownAddress},
        {failed(401), FetchError::kInvalidApiKey},
        {failed(429), FetchError::kRateLimited},
        {failed(502), FetchError::kProviderFailed},
        {ok("<html>Login</html>"), FetchError::kProviderFailed},
        {failed(0), FetchError::kOffline},
    };
    PcPlatform platform;
    platform.set_online(true);
    HttpClient client(platform);
    DatesRequest request(platform, client);
    const auto fetch = [&](const PcPlatform::Answer& answer) {
        platform.set_server([&](const HttpRequest&) { return answer; });
        TEST_ASSERT_TRUE(request.start(kTownHall));
        TEST_ASSERT_FALSE(request.poll().has_value());
        platform.advance(1000);
        client.update();
        return *request.poll();
    };
    for (const auto& expected : cases) {
        const DatesRequest::Result result = fetch(expected.answer);
        TEST_ASSERT_FALSE(result.schedule.has_value());
        TEST_ASSERT_EQUAL(static_cast<int>(expected.error), static_cast<int>(result.error));
    }
    TEST_ASSERT_TRUE(fetch(ok(bremen())).schedule.has_value());
}

static void test_the_first_dates_do_not_interrupt_the_setup() {
    Device device(failed(500));
    device.answer = ok(paper({"2027-01-06"}));
    device.app.tap("WLAN ändern");
    for (int i = 0; i < 100; ++i) {  // somebody is there all the time
        device.app.pass_seconds(240);
        ASSERT_SHOWS(device.app, "WLAN wählen");
        device.app.tap(Point{160, 20});
    }

    device.app.tap(kIconBack);
    device.app.pass_hours(1);
    ASSERT_SHOWS(device.app, "Papier");
}

void run_fetch_tests() {
    RUN_TEST(test_the_first_dates_do_not_interrupt_the_setup);
    RUN_TEST(test_tells_apart_why_there_are_no_dates);
    RUN_TEST(test_fetches_the_dates_of_the_address);
    RUN_TEST(test_sends_special_characters_and_the_api_key);
    RUN_TEST(test_does_nothing_without_an_address);
    RUN_TEST(test_uses_the_time_zone_of_the_address);
    RUN_TEST(test_fetches_once_a_day_at_the_random_time);
    RUN_TEST(test_a_restart_changes_neither_the_time_nor_the_number_of_requests);
    RUN_TEST(test_new_dates_replace_the_old_ones);
    RUN_TEST(test_repeats_failed_requests_less_and_less_often);
    RUN_TEST(test_a_restart_does_not_shorten_the_wait_after_a_failure);
    RUN_TEST(test_a_success_returns_to_the_daily_time);
    RUN_TEST(test_waits_as_long_as_the_server_says);
    RUN_TEST(test_a_rate_limit_without_a_usable_time);
    RUN_TEST(test_a_bad_response_never_replaces_future_dates);
    RUN_TEST(test_an_endless_response_is_refused_as_a_whole);
    RUN_TEST(test_a_full_calendar_is_no_problem);
    RUN_TEST(test_escaped_characters_count_towards_the_longest_text);
    RUN_TEST(test_a_partly_broken_response_is_refused_as_a_whole);
    RUN_TEST(test_dates_that_cannot_be_stored_are_fetched_again);
    RUN_TEST(test_a_repeated_date_with_a_long_name_needs_little_memory);
    RUN_TEST(test_an_unknown_type_called_like_a_known_one_stays_unknown);
    RUN_TEST(test_no_dates_yet_is_not_a_failure_once_the_old_ones_are_over);
    RUN_TEST(test_stored_dates_survive_a_restart_without_internet);
    RUN_TEST(test_shows_the_stored_dates_without_a_known_time);
    RUN_TEST(test_starting_offline_fetches_as_soon_as_possible);
    RUN_TEST(test_a_missed_request_is_made_up_for_when_the_network_is_back);
    RUN_TEST(test_says_after_three_days_that_the_dates_are_old);
    RUN_TEST(test_the_hint_fits_with_few_dates_and_with_none);
    RUN_TEST(test_time_and_networks_survive_a_wrap_of_the_uptime);
    RUN_TEST(test_recovers_from_a_clock_that_was_wrong);
}
