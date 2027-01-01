// A new firmware from the browser: what gets installed, what is refused, and the way back.

#include "../support/home.h"

#include <set>

#include "firmware_image.h"
#include "firmware_update.h"

using namespace tonnenticker;

namespace {

struct Parts {
    std::string version = "1.4.0";
    std::string project = kFirmwareProject;
    char chip = 0;
    char hash_appended = 1;
    size_t size = 200'000;
};

// As esptool builds it, see "Firmware Image Format" in its documentation.
std::string build_image(const Parts& parts = {}) {
    std::string head(24, '\0');
    head[0] = '\xE9';
    head[1] = 2;  // segments
    head[12] = parts.chip;
    head[23] = parts.hash_appended;
    std::string description(256, '\0');
    description.replace(0, 4, "\x32\x54\xCD\xAB");
    description.replace(16, parts.version.size(), parts.version);
    description.replace(48, parts.project.size(), parts.project);
    std::string code;
    for (size_t i = 0; code.size() < parts.size; ++i) code += static_cast<char>(i * 31 + i / 256);
    std::string image = head;
    uint8_t checksum = 0xEF;
    for (const std::string& segment : {description, code}) {
        image += std::string("\x20\x00\x40\x3F", 4);
        for (int shift = 0; shift < 32; shift += 8) image += static_cast<char>(segment.size() >> shift);
        image += segment;
        for (const char c : segment) checksum ^= static_cast<uint8_t>(c);
    }
    image.append(15 - image.size() % 16, '\0');
    image += static_cast<char>(checksum);
    const std::array<uint8_t, 32> hash = sha256(image);
    return image.append(hash.begin(), hash.end());
}

struct Browser : Home {
    using Home::Home;
    std::string upload_id = "1";  // the page makes a new one for each upload

    WebRequest to_update() {
        WebRequest request = to_post("/update?" + upload_id, "");
        request.content_type = "application/octet-stream";
        request.authorization = "Bearer " + token;
        return request;
    }
    // The answer, or nothing if the browser has vanished on the way.
    std::optional<WebResponse> send(const std::string& file, size_t stop_after = SIZE_MAX) {
        platform.send_file(to_update(), file, stop_after);
        std::optional<WebResponse> response;
        for (int i = 0; i < 1000 && !response; ++i) {
            run_for(5);
            response = platform.receive_web();
        }
        return response;
    }
    std::string upload(const std::string& file) {
        const std::optional<WebResponse> response = send(file);
        TEST_ASSERT_TRUE_MESSAGE(response, "The device does not answer");
        TEST_ASSERT_EQUAL(200, response->status);
        return response->body;
    }
    void install(const std::string& version) {
        log_in();
        Parts parts;
        parts.version = version;
        assert_contains(upload(build_image(parts)), "\"version\":\"" + version + "\"");
        run_for(7500);
        token.clear();
        assert_contains(get("/hello"), "\"version\":\"" + version + "\",\"trial\":true");
    }
    std::string state() {
        const std::string hello = get("/hello");
        return hello.substr(hello.find("\"version\""));
    }
};

}  // namespace

static void test_an_update_is_seen_everywhere_and_keeps_everything() {
    for (const std::string language : {"de", "en"}) {
        Browser app(language, utc(2027, 1, 5, 18, 0));  // reminder
        app.tap(language == "de" ? "Abholung erledigt" : "Mark as done");
        app.run_for(1100);  // not the second tap of a double tap
        app.log_in();
        app.post("/settings", "{\"color_5\":\"#aa00aa\",\"reminder_start\":\"16:00\"}");
        std::vector<std::string> before;
        const auto stored = [&] {
            std::vector<std::string> values;
            for (const char* key : {"settings", "address", "response", "done", "language", "today",
                                    "fetch", "local_number"}) {
                values.push_back(app.stored(key));
            }
            return values;
        };
        before = stored();
        const std::vector<std::string> texts = app.visible_texts();

        const std::string image = build_image();
        app.platform.send_file(app.to_update(), image);
        app.run_for(60);
        app.save(language + "-update");
        ASSERT_SHOWS(app, "Update");
        ASSERT_SHOWS(app, "Version 1.4.0");
        ASSERT_SHOWS(app, language == "de" ? "Bitte nicht ausstecken." : "Please do not unplug the device.");
        TEST_ASSERT_TRUE(app.platform.file_sent() < image.size());
        app.run_for(400);
        TEST_ASSERT_EQUAL_STRING("{\"version\":\"1.4.0\"}", app.platform.receive_web()->body.c_str());
        // The answer has got lost, and the browser tries again.
        TEST_ASSERT_EQUAL_STRING("{\"version\":\"1.4.0\"}", app.upload(image).c_str());
        app.save(language + "-update-restart");
        ASSERT_SHOWS(app, language == "de" ? "Neustart" : "Restart");

        const std::string session = app.get("/hello");
        app.run_for(7500);
        app.token.clear();
        TEST_ASSERT_FALSE(app.get("/hello") == session);
        TEST_ASSERT_EQUAL_STRING("\"version\":\"1.4.0\",\"trial\":true,\"returned\":false}",
                                 app.state().c_str());
        TEST_ASSERT_TRUE(stored() == before);
        TEST_ASSERT_TRUE(app.visible_texts() == texts);
        app.new_pin();
        app.save(language + "-version");
        ASSERT_SHOWS(app, "Version 1.4.0");

        // From now on it stays, whatever happens.
        app.run_for(30 * 1000);
        TEST_ASSERT_EQUAL_STRING("\"version\":\"1.4.0\",\"trial\":false,\"returned\":false}",
                                 app.state().c_str());
        app.restart();
        TEST_ASSERT_EQUAL_STRING("\"version\":\"1.4.0\",\"trial\":false,\"returned\":false}",
                                 app.state().c_str());
    }
}

static void test_only_the_same_upload_gets_the_same_answer_again() {
    Browser app;
    app.log_in();
    const std::string image = build_image();
    assert_contains(app.upload(image), "\"version\":\"1.4.0\"");
    assert_contains(app.upload(image), "\"version\":\"1.4.0\"");
    Parts parts;
    parts.version = "1.5.0";
    for (const char* id : {"2", ""}) {
        app.upload_id = id;
        const std::string answer = app.upload(build_image(parts));
        assert_contains(answer, "gerade beschäftigt");
        assert_contains_not(answer, "version");
    }
    app.run_for(7500);
    app.token.clear();
    assert_contains(app.state(), "\"version\":\"1.4.0\",\"trial\":true");
}

static void test_only_with_a_login_from_the_own_page_and_as_a_file() {
    Browser app;
    app.token = std::string(32, '0');
    const std::string image = build_image();
    TEST_ASSERT_EQUAL(401, app.send(image)->status);
    app.log_in();
    const auto status = [&](const char* target, const char* origin, const char* host) {
        WebRequest request = app.to_update();
        request.target = target;
        request.origin = origin;
        request.host = host;
        app.platform.send_file(request, image);
        app.run_for(10);
        return app.platform.receive_web()->status;
    };
    const std::string own = std::string("http://") + kHost;
    TEST_ASSERT_EQUAL(403, status("/update", "http://example.com", kHost));
    TEST_ASSERT_EQUAL(403, status("/update", "", kHost));
    TEST_ASSERT_EQUAL(403, status("/update", "http://example.com", "example.com"));
    TEST_ASSERT_EQUAL(404, status("/settings", own.c_str(), kHost));
    TEST_ASSERT_EQUAL(404, app.ask(Home::to_post("/update", "{}")).status);
    TEST_ASSERT_EQUAL(404, app.ask({"GET", "/update", kHost}).status);
    TEST_ASSERT_EQUAL(0, app.platform.free_slot().size());
    ASSERT_SHOWS(app, "Mittwoch");
}

static void test_what_does_not_fit_is_refused_before_anything_is_written() {
    Browser app;
    app.log_in();
    Parts other_project, other_chip, no_hash, too_large;
    other_project.project = "arduino-lib-builder";
    other_chip.chip = 9;  // ESP32-S3
    no_hash.hash_appended = 0;
    too_large.size = 0x1F0000;
    const std::string image = build_image();
    const struct {
        std::string file;
        const char* problem;
    } kCases[] = {
        {"", "keine Firmware-Datei"},
        {"PK", "keine Firmware-Datei"},
        {std::string("PK\3\4") + std::string(100'000, 'x'), "keine Firmware-Datei"},
        {std::string(0x1000, '\xFF') + image, "keine Firmware-Datei"},  // from address 0x0
        {image.substr(0, 111), "keine Firmware-Datei"},
        {build_image(other_project), "anderes Gerät"},
        {build_image(other_chip), "anderes Gerät"},
        {build_image(no_hash), "anderes Gerät"},
        {std::string("\xE9") + std::string(1000, '\0'), "anderes Gerät"},
        {build_image(too_large), "zu groß"},
    };
    for (const auto& test : kCases) {
        if (test.file.empty()) continue;  // see the web server for a file without any content
        const std::string answer = app.upload(test.file);
        assert_contains(answer, "\"problem\":\"");
        assert_contains(answer, test.problem);
        app.run_for(50);
        ASSERT_SHOWS(app, "Mittwoch");
        TEST_ASSERT_EQUAL(0, app.platform.free_slot().size());
    }
    app.post("/settings", "{\"language\":\"en\"}");
    assert_contains(app.upload(build_image(other_project)), "another device");
    assert_contains(app.state(), "\"version\":\"unreleased\",\"trial\":false,\"returned\":false");
}

static void test_a_damaged_file_leaves_everything_as_it_is() {
    Browser app;
    app.log_in();
    const std::string image = build_image();
    std::string flipped = image, no_hash = image;
    flipped[100'000] ^= 1;
    no_hash[image.size() - 1] ^= 1;
    for (const std::string& file : {flipped, no_hash, image.substr(0, image.size() - 1),
                                    image.substr(0, 4096), image + "x", image + image}) {
        assert_contains(app.upload(file), "beschädigt oder unvollständig");
        app.run_for(50);
        ASSERT_SHOWS(app, "Mittwoch");
    }
    app.platform.damage_slot(true);  // the file is fine, but not what is in the flash
    assert_contains(app.upload(image), "beschädigt");
    app.platform.damage_slot(false);
    app.platform.break_slot_after(50'000);
    assert_contains(app.upload(image), "Speicher des Geräts");
    app.restart();
    assert_contains(app.state(), "\"version\":\"unreleased\",\"trial\":false,\"returned\":false");
}

static void test_an_update_lights_the_display_at_night() {
    Settings settings;
    settings.night_mode = 1;
    Browser app("de", utc(2027, 1, 4, 23, 0), settings);
    app.log_in();
    app.pass_seconds(40);
    TEST_ASSERT_EQUAL(0, app.platform.backlight());
    app.upload(build_image());
    app.run_for(500);
    TEST_ASSERT_EQUAL(255, app.platform.backlight());
    ASSERT_SHOWS(app, "Neustart");
}

static void test_an_interrupted_update_leaves_everything_as_it_is() {
    Browser app;
    const std::string image = build_image();
    for (const size_t size : {1u, 111u, 112u, 100'000u, unsigned(image.size() - 1)}) {
        app.log_in();
        TEST_ASSERT_FALSE(app.send(image, size));
        ASSERT_SHOWS(app, "Update");
        app.platform.hang_up();
        app.run_for(50);
        ASSERT_SHOWS(app, "Mittwoch");
        app.post("/settings", "{\"led_brightness\":\"50\"}");  // everything works as before

        app.platform.send_file(app.to_update(), image, size);
        app.run_for(7500);
        app.restart();  // a power cut
        app.token.clear();
        ASSERT_SHOWS(app, "Mittwoch");
        assert_contains(app.state(), "\"version\":\"unreleased\",\"trial\":false,\"returned\":false");
    }
    app.install("2.0.0");
}

static void test_a_firmware_that_does_not_start_properly_gives_way_to_the_one_before() {
    Browser app;
    app.install("1.4.0");
    app.run_for(20 * 1000);
    app.restart();  // it has crashed, or the power was gone
    TEST_ASSERT_EQUAL_STRING("\"version\":\"unreleased\",\"trial\":false,\"returned\":true}",
                             app.state().c_str());
    app.run_for(60 * 1000);
    app.restart();
    assert_contains(app.state(), "\"returned\":true");  // still to be seen later

    // The next try starts from there.
    app.install("1.4.1");
    app.run_for(31 * 1000);
    app.restart();
    TEST_ASSERT_EQUAL_STRING("\"version\":\"1.4.1\",\"trial\":false,\"returned\":false}",
                             app.state().c_str());
}

static void test_a_firmware_without_a_working_page_does_not_stay() {
    Browser app;
    app.install("1.4.0");
    app.platform.set_hotspot_works(true, false);
    app.run_for(60 * 1000);
    // The WiFi goes away for a moment, as it does in the middle of every restart.
    app.platform.set_online(false);
    app.run_for(50);
    app.platform.set_online(true);
    app.platform.set_hotspot_works(true, true);
    app.restart();
    assert_contains(app.state(), "\"returned\":true");

    // No WiFi is not its fault.
    app.install("1.4.0");
    app.platform.set_online(false);
    app.run_for(31 * 1000);
    app.restart();
    app.platform.set_online(true);
    app.run_for(50);
    assert_contains(app.state(), "\"version\":\"1.4.0\",\"trial\":false");
}

static void test_the_setup_with_a_phone_proves_the_page_only_if_it_works() {
    for (const bool hotspot : {true, false}) {
        for (const bool servers : {true, false}) {
            Browser app;
            app.install("1.4.0");
            app.platform.set_hotspot_works(hotspot, servers);
            app.tap(kFreeSpot);
            app.tap("WLAN ändern");
            app.tap("Per Handy einrichten");
            app.run_for(40 * 1000);
            app.platform.set_hotspot_works(true, true);
            app.restart();
            assert_contains(app.state(), hotspot && servers ? "\"returned\":false" : "\"returned\":true");
        }
    }
}

// Improv, see test_improv.cpp
static void test_nobody_touches_the_wifi_over_usb_during_an_update() {
    const auto packet = [](const std::string& data) {
        std::string bytes = std::string("IMPROV\x01\x03") + static_cast<char>(data.size()) + data;
        uint8_t sum = 0;
        for (const char byte : bytes) sum += static_cast<uint8_t>(byte);
        return bytes + static_cast<char>(sum) + "\n";
    };
    const std::string connect = packet(std::string("\x01\x0A\x04") + "Name" + "\x04" + "pass");
    const std::string scan = packet(std::string("\x04\x00", 2));
    const std::string refused = std::string("IMPROV\x01\x02\x01\x03");  // unable to connect
    Browser app;
    app.log_in();
    app.platform.set_networks({{"Beispielnetz", "example-pass"}, {"Name", "pass"}});
    const std::string image = build_image();
    app.platform.send_file(app.to_update(), image);
    app.run_for(60);
    for (int i = 0; i < 2; ++i) {  // while it arrives, and until the restart
        for (const std::string& command : {connect, scan}) {
            app.platform.receive_usb();
            app.platform.send_usb(command);
            app.run_for(20);
            const std::string answer = app.platform.receive_usb();
            TEST_ASSERT_TRUE(contains(answer, refused));
        }
        if (i == 0) TEST_ASSERT_TRUE(app.platform.file_sent() < image.size());
        app.run_for(3000);
        TEST_ASSERT_FALSE(contains(app.platform.receive_usb(), "Beispielnetz"));
        TEST_ASSERT_EQUAL_STRING("Beispielnetz", app.platform.wifi_ssid().c_str());
    }
    ASSERT_SHOWS(app, "Neustart");
    app.run_for(5000);
    assert_contains(app.state(), "\"version\":\"1.4.0\",\"trial\":true");
    app.platform.send_usb(scan);
    app.run_for(3000);
    TEST_ASSERT_TRUE(contains(app.platform.receive_usb(), "Beispielnetz"));
}

static void test_an_older_version_can_be_installed() {
    Browser app;
    for (const char* version : {"2.0.0", "1.0.0"}) {
        app.install(version);
        app.run_for(31 * 1000);
    }
    assert_contains(app.state(), "\"version\":\"1.0.0\",\"trial\":false");
    ASSERT_SHOWS(app, "Mittwoch");
}

static void test_an_update_ends_with_its_login() {
    const std::string image = build_image();
    const auto refused = [&](Browser& app) {
        app.run_for(1000);
        const std::optional<WebResponse> response = app.platform.receive_web();
        TEST_ASSERT_TRUE_MESSAGE(response, "The device does not answer");
        assert_contains(response->body, "Die Anmeldung ist während der Übertragung zu Ende gegangen.");
        assert_contains(response->body, "\"logged_out\":true");
        ASSERT_SHOWS(app, "Mittwoch");
        app.run_for(10 * 1000);
        assert_contains(app.state(), "\"version\":\"unreleased\",\"trial\":false,\"returned\":false");
    };
    {
        Browser app;
        app.log_in();
        app.platform.send_file(app.to_update(), image);
        app.run_for(60);
        ASSERT_SHOWS(app, "Update");
        app.post("/logout", "{}");
        TEST_ASSERT_TRUE(app.platform.file_sent() < image.size());
        refused(app);
    }
    {
        Browser app;
        app.log_in();
        app.platform.advance(59 * 60 * 1000 + 59 * 1000);
        app.platform.send_file(app.to_update(), image);
        app.run_for(60);
        ASSERT_SHOWS(app, "Update");
        app.platform.advance(1000);  // the hour is over
        refused(app);
    }
    {
        Browser app;
        app.log_in();
        const WebRequest request = app.to_update();
        app.log_in();  // another one, which may stay
        const std::string pin = app.new_pin();
        app.platform.send_file(request, image);
        app.run_for(60);
        ASSERT_SHOWS(app, "Update");
        TEST_ASSERT_EQUAL(32, Home::token_in(app.try_pin(pin)).size());  // too many, the first has to go
        refused(app);
    }
}

static void test_only_one_update_at_a_time_and_nothing_else_meanwhile() {
    Browser app;
    app.log_in();
    TEST_ASSERT_FALSE(app.send(build_image(), 50'000));
    for (const char* target : {"/settings", "/address", "/api-key", "/save-anyway"}) {
        assert_contains(app.post(target, "{\"language\":\"en\"}"), "gerade beschäftigt");
    }
    assert_contains(app.get("/settings"), "\"language\":\"de\"");
    WebRequest second = app.to_update();
    second.file_size = 200'000;
    const WebResponse response = app.ask(second);
    TEST_ASSERT_NULL(response.receiver);
    assert_contains(response.body, "gerade beschäftigt");
    // Nor at the display: no way to the settings or to a factory reset.
    app.tap(kFreeSpot);
    app.tap(Point{20, 20});
    ASSERT_SHOWS(app, "Update");
    app.platform.hang_up();
    app.run_for(50);

    // Not while the new one is still on trial, or there would be no way back.
    app.install("1.4.0");
    app.log_in();
    assert_contains(app.upload(build_image()), "gerade beschäftigt");
}

static void test_no_update_while_somebody_is_about_to_erase_everything() {
    Browser app;
    app.log_in();
    app.tap(kFreeSpot);
    app.tap("Auf Werkseinstellungen zurücksetzen");
    const std::vector<std::string> question = app.visible_texts();
    assert_contains(app.upload(build_image()), "gerade beschäftigt");
    app.run_for(50);
    TEST_ASSERT_TRUE(app.visible_texts() == question);
    app.tap("Abbrechen");
    assert_contains(app.upload(build_image()), "1.4.0");  // the list of settings may go
}

static void test_requests_and_updates_keep_out_of_each_others_way() {
    Browser app;
    app.platform.set_answer_time(100'000);
    app.platform.store("fetch", "");
    app.restart();  // begins with a request
    TEST_ASSERT_EQUAL(1, app.requests.size());
    app.platform.set_answer_time(1000);
    app.log_in();
    TEST_ASSERT_FALSE(app.send(build_image(), 10'000));
    TEST_ASSERT_EQUAL(0, app.platform.file_sent());  // waits, and so does the browser
    app.run_for(100 * 1000);
    TEST_ASSERT_EQUAL(10'000, app.platform.file_sent());

    app.platform.hang_up();
    app.run_for(100);  // the dates are accepted

    // A day later the next one would be due, but another file is not there yet.
    TEST_ASSERT_FALSE(app.send(build_image(), 10'000));
    app.requests.clear();
    app.pass_hours(24);
    TEST_ASSERT_EQUAL(0, app.requests.size());
    app.platform.hang_up();
    app.run_for(100);
    TEST_ASSERT_EQUAL(1, app.requests.size());
}

static void test_a_reset_works_after_an_update() {
    Browser app;
    app.install("1.4.0");
    app.run_for(31 * 1000);
    app.tap(kFreeSpot);
    app.tap("Auf Werkseinstellungen zurücksetzen");
    app.hold("Zum Löschen drei Sekunden halten", 3500);
    ASSERT_SHOWS(app, "English");
    TEST_ASSERT_EQUAL_STRING("", app.stored("address").c_str());
}

void run_update_tests() {
    RUN_TEST(test_an_update_is_seen_everywhere_and_keeps_everything);
    RUN_TEST(test_only_with_a_login_from_the_own_page_and_as_a_file);
    RUN_TEST(test_what_does_not_fit_is_refused_before_anything_is_written);
    RUN_TEST(test_a_damaged_file_leaves_everything_as_it_is);
    RUN_TEST(test_an_update_lights_the_display_at_night);
    RUN_TEST(test_only_the_same_upload_gets_the_same_answer_again);
    RUN_TEST(test_an_interrupted_update_leaves_everything_as_it_is);
    RUN_TEST(test_a_firmware_that_does_not_start_properly_gives_way_to_the_one_before);
    RUN_TEST(test_a_firmware_without_a_working_page_does_not_stay);
    RUN_TEST(test_an_older_version_can_be_installed);
    RUN_TEST(test_the_setup_with_a_phone_proves_the_page_only_if_it_works);
    RUN_TEST(test_an_update_ends_with_its_login);
    RUN_TEST(test_only_one_update_at_a_time_and_nothing_else_meanwhile);
    RUN_TEST(test_nobody_touches_the_wifi_over_usb_during_an_update);
    RUN_TEST(test_no_update_while_somebody_is_about_to_erase_everything);
    RUN_TEST(test_requests_and_updates_keep_out_of_each_others_way);
    RUN_TEST(test_a_reset_works_after_an_update);
}
