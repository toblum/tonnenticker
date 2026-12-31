// The browser's side of https://www.improv-wifi.com/serial/, as ESP Web Tools uses it after
// flashing.

#include "../support/app_driver.h"
#include "../support/responses.h"
#include "location.h"

using namespace tonnenticker;

namespace {

using Strings = std::vector<std::string>;

const Location kTownHall{{"Am Markt", "21", "28195", "Bremen", "DE"}, kDefaultTimeZone, ""};

struct Packet {
    int type;
    std::string data;
    bool operator==(const Packet& other) const { return type == other.type && data == other.data; }
};

const Packet kReady{1, "\x02"};
const Packet kProvisioning{1, "\x03"};
const Packet kProvisioned{1, "\x04"};
const Packet kNoError{2, std::string(1, '\0')};
const Packet kInvalidRequest{2, "\x01"};
const Packet kUnknownCommand{2, "\x02"};
const Packet kUnableToConnect{2, "\x03"};

std::string with_length(const std::string& text) {
    return static_cast<char>(text.size()) + text;
}

std::string encode(const Packet& packet) {
    std::string bytes = "IMPROV\x01";
    bytes += static_cast<char>(packet.type);
    bytes += with_length(packet.data);
    uint8_t sum = 0;
    for (const char byte : bytes) sum += static_cast<uint8_t>(byte);
    return bytes + static_cast<char>(sum) + "\n";
}

Packet command(int number, const std::string& data = "") {
    return {3, static_cast<char>(number) + with_length(data)};
}

const Packet kAskState = command(2);
const Packet kAskInfo = command(3);
const Packet kAskNetworks = command(4);

Packet credentials(const std::string& ssid, const std::string& password) {
    return command(1, with_length(ssid) + with_length(password));
}

Packet result(int number, const Strings& strings) {
    std::string data;
    for (const std::string& text : strings) data += with_length(text);
    return {4, static_cast<char>(number) + with_length(data)};
}

struct Browser : AppDriver {
    explicit Browser(const std::string& response = "", const std::string& language = "de")
        : AppDriver(std::nullopt, response, language) {
        platform.set_networks({{"Müllers Funknetz", "example-pass", -48},
                               {"Nachbar 7", "example-neighbour", -82},
                               {"Café Offen", "", -63},
                               {"Keller", "example-cellar", -60, /*hidden=*/true}});
        run_for(2000);
    }

    void send(const Packet& packet) { platform.send_usb(encode(packet)); }

    // Everything the device sends in the given time. Packets start in a new line, everything else
    // must be missing.
    std::vector<Packet> answers(uint32_t ms = 50) {
        run_for(ms);
        const std::string received = platform.receive_usb();
        std::vector<Packet> packets;
        for (size_t start = 0; start < received.size();) {
            if (received[start] == '\n') {
                ++start;
                continue;
            }
            TEST_ASSERT_TRUE(start == 0 || received[start - 1] == '\n');
            TEST_ASSERT_TRUE(received.size() > start + 9);
            const size_t length = static_cast<uint8_t>(received[start + 8]);
            const Packet packet{received[start + 7], received.substr(start + 9, length)};
            const std::string bytes = encode(packet);
            TEST_ASSERT_TRUE_MESSAGE(received.compare(start, bytes.size(), bytes) == 0, "damaged");
            packets.push_back(packet);
            start += bytes.size();
        }
        return packets;
    }

    void assert_answers(const std::vector<Packet>& expected, uint32_t ms = 50) {
        const std::vector<Packet> actual = answers(ms);
        TEST_ASSERT_EQUAL(expected.size(), actual.size());
        for (size_t i = 0; i < expected.size(); ++i) {
            TEST_ASSERT_TRUE_MESSAGE(expected[i] == actual[i], std::to_string(i).c_str());
        }
    }
};

}  // namespace

static void test_improv_tells_who_it_is() {
    Browser app;
    // Taken from the protocol: request the state, then the device information
    app.platform.send_usb(std::string("IMPROV\x01\x03\x02\x02\x00\xE5\n", 13));
    app.assert_answers({kReady});
    app.platform.send_usb(std::string("IMPROV\x01\x03\x02\x03\x00\xE6\n", 13));
    app.assert_answers({result(3, {"Tonnenticker", "unreleased", "ESP32",
                                             "Tonnenticker"})});
}

static void test_improv_lists_the_networks_in_reach() {
    Browser app;
    app.send(kAskNetworks);
    app.assert_answers({result(4, {"Müllers Funknetz", "-48", "YES"}),
                        result(4, {"Café Offen", "-63", "NO"}),
                        result(4, {"Nachbar 7", "-82", "YES"}), result(4, {})}, 2000);
}

static void test_improv_looks_for_networks_anew_only_now_and_then() {
    Browser app;
    app.send(kAskNetworks);
    app.answers(2000);

    // The browser repeats this every three seconds. The display must not jump each time.
    app.platform.set_networks({{"Neuer Router", "example-pass", -50}});
    app.send(kAskNetworks);
    TEST_ASSERT_EQUAL(4, app.answers().size());
    ASSERT_SHOWS(app, "Müllers Funknetz");

    app.run_for(15000);
    app.send(kAskNetworks);
    app.assert_answers({result(4, {"Neuer Router", "-50", "YES"}), result(4, {})}, 2000);
}

static void test_improv_keeps_looking_while_there_is_no_network() {
    Browser app;
    app.platform.set_networks({});
    app.send(kAskNetworks);
    app.assert_answers({result(4, {})}, 2000);
    app.platform.set_networks({{"Neuer Router", "example-pass", -50}});
    app.send(kAskNetworks);
    app.assert_answers({result(4, {"Neuer Router", "-50", "YES"}), result(4, {})}, 2000);
}

static void test_improv_connects_and_the_display_follows() {
    Browser app;
    app.send(credentials("Müllers Funknetz", "example-pass"));
    app.assert_answers({kNoError, kProvisioning});
    ASSERT_SHOWS(app, "Verbinde");
    app.assert_answers({kProvisioned, result(1, {})}, 3000);
    ASSERT_SHOWS(app, "Land wählen");
    TEST_ASSERT_EQUAL_STRING("Müllers Funknetz", app.platform.wifi_ssid().c_str());

    app.restart();
    app.send(kAskState);
    app.assert_answers({kProvisioned, result(2, {})});
}

static void test_improv_connects_to_an_open_network() {
    Browser open;
    open.send(credentials("Café Offen", ""));
    open.run_for(3000);
    ASSERT_SHOWS(open, "Land wählen");
    TEST_ASSERT_EQUAL_STRING("Café Offen", open.platform.wifi_ssid().c_str());
}

static void test_improv_reports_a_failure_and_can_try_again() {
    Browser app;
    app.send(credentials("Keller", "example-wrong"));
    app.assert_answers({kNoError, kProvisioning, kReady, kUnableToConnect}, 3000);
    ASSERT_SHOWS(app, "Falsches Passwort");

    // The browser asks for the networks again at once. Withdrawing the error now would hide its
    // message before anybody can read it.
    app.send(kAskNetworks);
    for (const Packet& packet : app.answers(2000)) TEST_ASSERT_EQUAL(4, packet.type);

    app.send(credentials("Keller", "example-cellar"));
    app.assert_answers({kNoError, kProvisioning, kProvisioned, result(1, {})}, 3000);
    ASSERT_SHOWS(app, "Land wählen");
}

static void test_a_failure_over_improv_can_be_corrected_at_the_display() {
    Browser app;
    app.send(credentials("Keller", "example-cella"));
    app.run_for(3000);
    app.tap("Passwort ändern");
    ASSERT_SHOWS(app, "Passwort für Keller");
    app.type("example-cellar");
    app.tap("Verbinden");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Land wählen");
}

static void test_improv_reports_a_network_that_could_not_be_stored() {
    Browser app;
    app.platform.set_storage_broken(true);
    app.send(credentials("Müllers Funknetz", "example-pass"));
    app.assert_answers({kNoError, kProvisioning, kReady, kUnableToConnect}, 3000);
    ASSERT_SHOWS_NOT(app, "Land wählen");
}

static void test_improv_rejects_impossible_credentials_at_once() {
    Browser app;
    for (const Packet& packet : {credentials("", "example-pass"),
                                 credentials("Müllers Funknetz", "test"),
                                 credentials(std::string(33, 'x'), "example-pass")}) {
        app.send(packet);
        app.assert_answers({kNoError, kUnableToConnect}, 3000);
    }
    ASSERT_SHOWS(app, "WLAN wählen");
}

static void test_improv_waits_while_somebody_connects_at_the_display() {
    Browser app;
    app.tap("Café Offen");
    app.send(credentials("Müllers Funknetz", "example-pass"));
    app.assert_answers({kNoError, kUnableToConnect}, 3000);
    ASSERT_SHOWS(app, "Land wählen");
    TEST_ASSERT_EQUAL_STRING("Café Offen", app.platform.wifi_ssid().c_str());
}

static void test_the_language_is_still_asked_after_improv() {
    Browser app("", "");
    app.send(credentials("Müllers Funknetz", "example-pass"));
    app.run_for(500);
    ASSERT_SHOWS(app, "Deutsch");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Deutsch");
    app.tap("English");
    ASSERT_SHOWS(app, "Choose country");
}

static void test_the_language_can_be_chosen_while_improv_connects() {
    Browser app("", "");
    app.send(credentials("Müllers Funknetz", "example-pass"));
    app.run_for(500);
    app.tap("English");
    ASSERT_SHOWS(app, "Connecting");
    ASSERT_SHOWS(app, "Müllers Funknetz");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Choose country");
}

static void test_an_earlier_failure_does_not_greet_after_the_language() {
    Browser app("", "");
    app.send(credentials("Müllers Funknetz", "example-wrong"));
    app.run_for(3000);
    app.tap("Deutsch");
    ASSERT_SHOWS(app, "WLAN wählen");
}

static void test_improv_changes_the_wifi_behind_the_dates() {
    Browser app(bremen());
    app.platform.store_wifi("Café Offen");
    app.restart();
    const std::vector<std::string> before = app.visible_texts();
    app.send(kAskState);
    app.assert_answers({kProvisioned, result(2, {})});
    app.send(credentials("Müllers Funknetz", "example-wrong"));
    app.assert_answers({kNoError, kProvisioning, kProvisioned, kUnableToConnect}, 3000);
    TEST_ASSERT_EQUAL_STRING("Café Offen", app.platform.wifi_ssid().c_str());

    app.send(credentials("Müllers Funknetz", "example-pass"));
    app.assert_answers({kNoError, kProvisioning, kProvisioned, result(1, {})}, 3000);
    TEST_ASSERT_EQUAL_STRING("Müllers Funknetz", app.platform.wifi_ssid().c_str());
    TEST_ASSERT_TRUE(before == app.visible_texts());
}

static void test_a_failure_over_improv_leaves_a_finished_setup_alone() {
    Browser app;
    app.platform.store_wifi("Café Offen");
    save_location(app.platform, kTownHall);
    app.restart();
    ASSERT_SHOWS(app, "Adresse ändern");
    app.send(credentials("Müllers Funknetz", "example-wrong"));
    app.run_for(500);
    ASSERT_SHOWS(app, "Verbinde");
    app.run_for(3000);
    ASSERT_SHOWS(app, "Adresse ändern");
    TEST_ASSERT_EQUAL_STRING("Café Offen", app.platform.wifi_ssid().c_str());
}

static void test_improv_does_not_interrupt_the_address() {
    Browser app;
    app.platform.store_wifi("Café Offen");
    for (const bool stored : {false, true}) {
        if (stored) save_location(app.platform, kTownHall);
        app.restart();
        if (stored) app.tap("Adresse ändern");
        app.tap(stored ? "Am Markt" : "Deutschland");
        app.type(stored ? "q" : "281");
        const char* typed = stored ? "Am Marktq" : "281";
        for (const char* password : {"example-wrong", "example-pass"}) {
            app.send(credentials("Müllers Funknetz", password));
            app.run_for(3000);
            TEST_ASSERT_TRUE_MESSAGE(app.shows(typed), typed);
        }
    }
}

static void test_improv_never_sends_the_stored_network_or_password() {
    Browser app;
    app.send(credentials("Keller", "example-cellar"));
    std::string sent;
    const auto run = [&](uint32_t ms) {
        app.run_for(ms);
        sent += app.platform.receive_usb();
    };
    run(3000);
    for (int number = 0; number < 256; ++number) {
        app.send(command(number));
        run(number == 4 ? 2000 : 20);
    }
    TEST_ASSERT_TRUE(sent.find("Müllers Funknetz") != std::string::npos);  // in the list
    TEST_ASSERT_TRUE(sent.find("Keller") == std::string::npos);  // hidden, so not in the list
    TEST_ASSERT_TRUE(sent.find("example") == std::string::npos);
}

static void test_improv_survives_noise() {
    Browser app;
    // Nothing that is not a request gets an answer.
    app.platform.send_usb("IMPROV\nIMIMPROV\x02 Memory: 100 free\n");
    app.assert_answers({});
    std::string damaged = encode(kAskState);
    ++damaged[11];
    app.platform.send_usb(damaged);
    app.assert_answers({kInvalidRequest});
    app.send(command(9));
    app.assert_answers({kUnknownCommand});
    app.send(command(1, "\x20" "example"));  // shorter than it claims
    app.assert_answers({kNoError, kInvalidRequest});

    // Several at once, in the middle of a line, or in pieces
    app.platform.send_usb("noise" + encode(kAskState) + encode(kAskState));
    app.assert_answers({kReady, kReady});
    for (const char byte : encode(kAskState)) {
        app.platform.send_usb(std::string(1, byte));
        app.run_for(5);
    }
    app.assert_answers({kReady});

    // The rest never comes.
    app.platform.send_usb(encode(kAskState).substr(0, 10));
    app.run_for(1000);
    app.send(kAskState);
    app.assert_answers({kReady});
}

void run_improv_tests() {
    RUN_TEST(test_improv_tells_who_it_is);
    RUN_TEST(test_improv_lists_the_networks_in_reach);
    RUN_TEST(test_improv_looks_for_networks_anew_only_now_and_then);
    RUN_TEST(test_improv_keeps_looking_while_there_is_no_network);
    RUN_TEST(test_improv_connects_and_the_display_follows);
    RUN_TEST(test_improv_connects_to_an_open_network);
    RUN_TEST(test_improv_reports_a_failure_and_can_try_again);
    RUN_TEST(test_a_failure_over_improv_can_be_corrected_at_the_display);
    RUN_TEST(test_improv_reports_a_network_that_could_not_be_stored);
    RUN_TEST(test_improv_rejects_impossible_credentials_at_once);
    RUN_TEST(test_improv_waits_while_somebody_connects_at_the_display);
    RUN_TEST(test_the_language_is_still_asked_after_improv);
    RUN_TEST(test_the_language_can_be_chosen_while_improv_connects);
    RUN_TEST(test_an_earlier_failure_does_not_greet_after_the_language);
    RUN_TEST(test_improv_changes_the_wifi_behind_the_dates);
    RUN_TEST(test_a_failure_over_improv_leaves_a_finished_setup_alone);
    RUN_TEST(test_improv_does_not_interrupt_the_address);
    RUN_TEST(test_improv_never_sends_the_stored_network_or_password);
    RUN_TEST(test_improv_survives_noise);
}
