#include "web_setup.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "json_reader.h"
#include "search_text.h"
#include "setup_info.h"
#include "web/pages.h"

namespace tonnenticker {

namespace {

// The texts the page asks for by name.
constexpr WebText kPageTexts[] = {
    {"back", &Texts::back},
    {"change_wifi", &Texts::change_wifi},
    {"check", &Texts::check_address},
    {"checking_address", &Texts::checking_address},
    {"choose_country", &Texts::choose_country},
    {"choose_time_zone", &Texts::choose_time_zone},
    {"choose_wifi", &Texts::choose_wifi},
    {"city", &Texts::city},
    {"connect", &Texts::connect},
    {"connecting", &Texts::connecting},
    {"contact_note", &Texts::contact_note},
    {"country", &Texts::search_country},
    {"enter_ssid", &Texts::enter_ssid},
    {"finished", &Texts::finished},
    {"finished_hint", &Texts::finished_hint},
    {"house_number", &Texts::house_number_empty},
    {"invalid_entry", &Texts::invalid_entry},
    {"keep_wifi", &Texts::keep_wifi},
    {"no_contact", &Texts::no_contact},
    {"no_contact_hint", &Texts::no_contact_hint},
    {"no_networks", &Texts::no_networks},
    {"no_streets", &Texts::no_streets},
    {"open_network", &Texts::open_network},
    {"other_network", &Texts::other_network},
    {"password", &Texts::password},
    {"save_anyway", &Texts::save_anyway},
    {"scanning", &Texts::scanning},
    {"search_again", &Texts::search_again},
    {"searching_place", &Texts::searching_place},
    {"searching_streets", &Texts::searching_streets},
    {"show_password", &Texts::show_password},
    {"signal", &Texts::signal},
    {"step_address", &Texts::step_address},
    {"step_wifi", &Texts::step_wifi},
    {"street", &Texts::street},
    {"street_lookup_failed", &Texts::street_lookup_failed},
    {"suggestions", &Texts::suggestions},
    {"zip", &Texts::zip},
};

// Names of networks can hold any bytes, JSON cannot.
std::string readable(const std::string& ssid) {
    std::string name = ssid;
    if (!is_utf8(name)) {
        std::replace_if(name.begin(), name.end(), [](char c) { return (c & 0x80) != 0; }, '?');
    }
    return name;
}

}  // namespace

WebResponse WebSetup::answer(const WebRequest& request, const std::string& host) {
    if (!comes_from_own_page(request, host)) return {403};
    if (request.method == "GET") return get(request.target);
    const std::optional<WebEntries> entries = WebEntries::read(request.body);
    return entries ? post(request.target, *entries) : WebResponse{400};
}

WebResponse WebSetup::get(const std::string& target) {
    if (target == "/") return web_page({setup_page, setup_page_size});
    if (target == "/state") return json(state());
    if (target == "/texts") return web_texts(kPageTexts, text());
    return address_.get(target);
}

WebResponse WebSetup::post(const std::string& target, const WebEntries& entries) {
    // Nothing may interfere with an attempt; the page shows the state from the answer.
    const bool idle = !setup_.connecting() && !setup_.checking();
    const bool wifi = idle && setup_.step() == Setup::Step::kWifi;
    const bool address = idle && setup_.step() == Setup::Step::kAddress;
    if (target == "/language") {
        const std::string language = entries["language"];
        bool stored = true;
        if (language == "de") stored = setup_.choose_language(Language::kGerman);
        if (language == "en") stored = setup_.choose_language(Language::kEnglish);
        if (!stored) return json(state(text().settings_not_stored));
    } else if (target == "/scan") {
        if (wifi) setup_.scan();
    } else if (target == "/connect") {
        if (wifi) return json(state(connect(entries)));
    } else if (target == "/keep-wifi") {
        if (wifi && !platform_.wifi_ssid().empty()) setup_.go_back();
    } else if (target == "/change-wifi") {
        if (address) setup_.change_wifi();
    } else if (target == "/address") {
        if (address) {
            const std::string problem = address_.check(entries);
            return json(state(problem, problem.empty()));
        }
    } else if (target == "/save-anyway") {
        // Meanwhile another phone may have checked another address.
        if (address && entries["attempt"] == std::to_string(setup_.attempt())) {
            setup_.save_address_anyway();
        }
    } else if (target == "/finished") {
        // Only of interest to PhoneSetup
    } else if (target == "/places" || target == "/streets") {
        return address_.look_up(target, entries, address);
    } else {
        return {404};
    }
    return json(state());
}

std::string WebSetup::connect(const WebEntries& entries) {
    std::string ssid = entries["ssid"];
    for (const WifiNetwork& network : setup_.networks()) {
        if (readable(network.ssid) != ssid) continue;
        ssid = network.ssid;
        break;
    }
    return describe(setup_.connect(ssid, entries["password"]), text());
}

// Only what the page needs for the current step.
std::string WebSetup::state(const std::string& problem, bool accepted) const {
    const bool wifi = setup_.step() == Setup::Step::kWifi;
    const bool address = setup_.step() == Setup::Step::kAddress;
    JsonObject json;
    json.add_text("session", session_);
    json.add_text("attempt", std::to_string(setup_.attempt()));
    json.add_text("language", setup_.language() == Language::kEnglish ? "en" : "de");
    json.add_text("step", wifi ? "wifi" : address ? "address" : "finished");
    json.add("connecting", setup_.connecting());
    json.add("checking", setup_.checking());
    if (!problem.empty()) json.add_text("problem", problem);
    if (accepted) json.add("accepted", true);
    if (setup_.failure()) {
        json.add("failure", web_failure(describe(*setup_.failure(), text())));
    } else if (setup_.address_failure()) {
        json.add("failure", web_failure(*setup_.address_failure(), text()));
    }
    if (wifi) {
        json.add_text("ssid", readable(setup_.ssid()));
        json.add_text("stored", readable(platform_.wifi_ssid()));
        json.add("scanning", setup_.scanning());
        json.add("networks", networks());
    }
    if (address) json.add("address", address_.entries(setup_.location()));
    return json.finish();
}

std::string WebSetup::networks() const {
    std::string json = "[";
    for (const WifiNetwork& network : setup_.networks()) {
        json += (json.size() > 1 ? "," : "") +
                JsonObject()
                    .add_text("ssid", readable(network.ssid))
                    .add("signal", std::to_string(signal_bars(network.signal)))
                    .add("secured", network.secured)
                    .finish();
    }
    return json + "]";
}

}  // namespace tonnenticker
