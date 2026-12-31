// Runs the app on the PC. A web page shows the screen and passes touches on. The web page of the device
// itself is at the next port: the one for phones in its hotspot, otherwise the one for the settings.

#include <lvgl.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <thread>

#include "app.h"
#include "location.h"
#include "page.h"
#include "pc_platform.h"
#include "web_server.h"

using namespace tonnenticker;

namespace {

// The app reads touches every few milliseconds. Even the quickest click must last longer, and so
// must the pause before the next one.
constexpr uint32_t kMinimumTouchMs = 80;

struct Options {
    int port = 8080;
    std::optional<std::tm> local_time;
    bool time_unknown = false;
    std::string language;
    std::string response = "test/fixtures/binable_bremen_town_hall.json";
    std::string screenshot;
};

[[noreturn]] void exit_with_usage() {
    std::fprintf(stderr,
                 "Options:\n"
                 "  --port N                  Port of the web page, default 8080. The page of\n"
                 "                            the device itself gets the next one.\n"
                 "  --time YYYY-MM-DDTHH:MM   Local time to start at, default now\n"
                 "  --time unknown            As if the clock had never been set\n"
                 "  --language de|en          Default not chosen yet, which means de with dates\n"
                 "  --response FILE.json      Response from binable, default the town hall in\n"
                 "                            Bremen, \"\" for a device that is not set up yet\n"
                 "  --screenshot FILE.png     Save the first screen and exit\n");
    std::exit(2);
}

Options parse_options(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; i += 2) {
        const std::string name = argv[i];
        if (i + 1 == argc) exit_with_usage();
        const char* value = argv[i + 1];
        if (name == "--port") {
            options.port = std::atoi(value);
        } else if (name == "--time" && std::strcmp(value, "unknown") == 0) {
            options.time_unknown = true;
        } else if (name == "--time") {
            std::tm time{};
            const char* end = strptime(value, "%Y-%m-%dT%H:%M", &time);
            if (!end || *end) exit_with_usage();
            time.tm_isdst = -1;
            options.local_time = time;
        } else if (name == "--language") {
            options.language = value;
        } else if (name == "--response") {
            options.response = value;
        } else if (name == "--screenshot") {
            options.screenshot = value;
        } else {
            exit_with_usage();
        }
    }
    return options;
}

std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream content;
    content << file.rdbuf();
    if (!file) {
        std::fprintf(stderr, "Cannot read %s\n", path.c_str());
        std::exit(1);
    }
    return content.str();
}

// Recorded answers for the town hall in Bremen, whatever the address. "Fehler" as the street shows
// what happens with an unknown one, "Leer" with one that has no dates. No API key but one is right.
PcPlatform::Answer answer_request(const HttpRequest& request, const std::string& response) {
    const auto asks = [&](const char* part) { return request.url.find(part) != std::string::npos; };
    if (!request.authorization.empty() && request.authorization != "ApiKey example-key") return {{401}};
    if (request.json.find("Fehler") != std::string::npos) return {{400}};
    if (request.json.find("Leer") != std::string::npos) return {{404}};
    if (asks("postalCode=21465") && asks("/Localities?")) return {{200}, R"([{"name":"Reinbek"}])"};
    if (!asks("/Localities?") && !asks("/Streets?")) return {{200}, read_file(response)};
    const char* file = asks("/Localities?") ? "openplz_de_places_28195.json"
                       : asks("&name=")     ? "openplz_de_streets_28195_am.json"
                                            : "openplz_de_streets_28195.json";
    return {{200}, read_file(std::string("test/fixtures/") + file)};
}

std::unique_ptr<WebServer> open_server(int port) {
    std::unique_ptr<WebServer> server = WebServer::open("127.0.0.1", port);
    if (!server) {
        std::fprintf(stderr, "Port %d is not available\n", port);
        std::exit(1);
    }
    return server;
}

class Simulator {
public:
    explicit Simulator(const Options& options)
        : platform_(prepare_platform(options)), app_(std::make_unique<App>(platform_)) {
        if (options.time_unknown) return;
        // The app has set its time zone by now, so this is local time as the app sees it.
        std::tm local_time = options.local_time.value_or(std::tm{});
        platform_.set_utc_time(options.local_time ? std::mktime(&local_time)
                                                  : std::time(nullptr));
    }

    bool save_screenshot(const std::string& path) {
        for (int i = 0; i < 100; ++i) advance(5);
        return platform_.save_png(path);
    }

    [[noreturn]] void run(int port) {
        const std::unique_ptr<WebServer> screen = open_server(port);
        web_ = open_server(port ? port + 1 : 0);
        web_address_ = "localhost:" + std::to_string(web_->port());
        std::printf("Simulator: http://localhost:%d (Ctrl+C to stop)\n", screen->port());
        std::printf("Page of the device: http://%s\n", web_address_.c_str());
        std::fflush(stdout);

        using Clock = std::chrono::steady_clock;
        auto last = Clock::now();
        while (true) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            screen->poll(platform_.uptime_ms(),
                         [this](const WebRequest& request) { return answer(request); });
            web_->poll(platform_.uptime_ms(),
                       [this](const WebRequest& request) { return pass_on(request); });
            const auto passed =
                std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - last);
            last += passed;
            advance(passed.count());
        }
    }

private:
    static PcPlatform prepare_platform(const Options& options) {
        PcPlatform platform;
        if (!options.language.empty()) platform.store("language", options.language);
        // Try them all: one works, one does not let anybody in, one is hidden.
        platform.set_networks({{"Beispielnetz", "test1234", -48},
                               {"Café Offen", "", -63},
                               {"Kaputter Router", "test1234", -72, false, /*broken=*/true},
                               {"Verstecktes Netz", "test1234", -60, /*hidden=*/true}});
        const std::string response =
            options.response.empty() ? "test/fixtures/binable_bremen_town_hall.json" : options.response;
        platform.set_server([response](const HttpRequest& request) {
            return answer_request(request, response);
        });
        platform.set_random(std::random_device{}());
        if (options.response.empty()) return platform;
        // Set up already
        platform.store("response", read_file(response));
        platform.store_wifi("Beispielnetz");
        save_location(platform, {{"Am Markt", "21", "28195", "Bremen", "DE"}, kDefaultTimeZone, ""});
        return platform;
    }

    void advance(uint32_t ms) {
        platform_.advance(ms);
        apply_touches();
        app_->update();
        if (platform_.take_reset() || platform_.take_restart()) power_cycle();
    }

    void power_cycle() {
        const int port = web_ ? web_->port() : 0;
        web_.reset();  // may be receiving a file for the app
        app_.reset();  // only one can exist
        platform_.power_cycle();
        app_ = std::make_unique<App>(platform_);
        if (port) web_ = open_server(port);
    }

    void apply_touches() {
        while (!touches_.empty()) {
            const std::optional<Point> next = touches_.front();
            if (next.has_value() != (platform_.touch().finger == Touch::Finger::kThere)) {
                if (platform_.uptime_ms() - touch_changed_at_ms_ < kMinimumTouchMs) return;
                touch_changed_at_ms_ = platform_.uptime_ms();
            }
            if (next) {
                platform_.press(*next);
            } else {
                platform_.release();
            }
            touches_.pop_front();
        }
    }

    WebResponse answer(const WebRequest& request) {
        const std::string route = request.method + " " + request.target;
        if (route == "GET /") return {200, "Content-Type: text/html; charset=utf-8\r\n", kPage};
        if (route == "GET /revision") {
            return {200, kNoStore, std::to_string(platform_.revision()) + " " +
                                       std::to_string(platform_.backlight())};
        }
        if (route == "GET /screen.png") {
            return {200, "Content-Type: image/png\r\nCache-Control: no-store\r\n", platform_.png()};
        }
        if (route == "GET /texts") {  // for tests, one per line
            std::string texts;
            add_texts(lv_screen_active(), texts);
            return {200, kNoStore, texts};
        }
        if (int light = 0; std::sscanf(route.c_str(), "POST /light?value=%d", &light) == 1) {
            platform_.set_light(light);
            return {204};
        }
        if (route == "POST /power-cycle") {
            power_cycle();
            return {204};
        }
        if (route == "POST /release") {
            touches_.push_back(std::nullopt);
            return {204};
        }
        if (route.rfind("POST /touch?", 0) == 0) {
            Point point{};
            if (std::sscanf(route.c_str(), "POST /touch?x=%d&y=%d", &point.x, &point.y) != 2 ||
                point.x < 0 || point.x >= kScreenWidth || point.y < 0 ||
                point.y >= kScreenHeight) {
                return {400};
            }
            touches_.push_back(point);
            return {204};
        }
        return {404};
    }

    static void add_texts(lv_obj_t* parent, std::string& texts) {
        for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
            lv_obj_t* child = lv_obj_get_child(parent, i);
            if (lv_obj_check_type(child, &lv_label_class)) {
                texts += std::string(lv_label_get_text(child)) + "\n";
            }
            add_texts(child, texts);
        }
    }

    // To the app this computer looks like a phone in the hotspot or a browser at home.
    WebResponse pass_on(WebRequest request) {
        const std::optional<HomeAddress> home = platform_.home_address();
        if (!platform_.hotspot() && !home) return {503, kNoStore, "The device is offline.\n"};
        const std::string host = platform_.hotspot() ? kHotspotAddress : home->name;
        if (request.host == web_address_) request.host = host;
        if (request.origin == "http://" + web_address_) request.origin = "http://" + host;
        platform_.send_web(std::move(request));
        app_->update();
        if (std::optional<WebResponse> response = platform_.receive_web()) return *response;
        WebResponse response;
        response.later = true;
        return response;
    }

    static constexpr std::string_view kNoStore =
        "Content-Type: text/plain\r\nCache-Control: no-store\r\n";

    PcPlatform platform_;
    std::unique_ptr<App> app_;
    std::unique_ptr<WebServer> web_;  // of the device
    std::string web_address_;
    std::deque<std::optional<Point>> touches_;  // still to come, nothing means a release
    uint32_t touch_changed_at_ms_ = 0;          // since then pressed or released
};

}  // namespace

int main(int argc, char** argv) {
    const Options options = parse_options(argc, argv);
    Simulator simulator(options);
    if (!options.screenshot.empty()) {
        if (simulator.save_screenshot(options.screenshot)) return 0;
        std::fprintf(stderr, "Cannot write %s\n", options.screenshot.c_str());
        return 1;
    }
    simulator.run(options.port);
}
