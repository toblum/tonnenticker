// Runs the app on the PC. A web page shows the screen and passes touches on.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <exception>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

#include "app.h"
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
                 "  --port N                  Port of the web page, default 8080\n"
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
// what happens with an unknown one.
PcPlatform::Answer answer_request(const HttpRequest& request) {
    const auto asks = [&](const char* part) { return request.url.find(part) != std::string::npos; };
    if (request.json.find("Fehler") != std::string::npos) return {{400}};
    const char* file = asks("/Localities?") ? "openplz_de_places_28195.json"
                       : !asks("/Streets?") ? "binable_bremen_town_hall.json"
                       : asks("&name=")     ? "openplz_de_streets_28195_am.json"
                                            : "openplz_de_streets_28195.json";
    return {{200}, read_file(std::string("test/fixtures/") + file)};
}

Response status(int code) { return {code, "text/plain", ""}; }

class Simulator {
public:
    explicit Simulator(const Options& options)
        : platform_(prepare_platform(options)), app_(platform_) {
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
        WebServer server(port, [this](const Request& request) { return answer(request); });
        std::printf("Simulator: http://localhost:%d (Ctrl+C to stop)\n", server.port());
        std::fflush(stdout);

        using Clock = std::chrono::steady_clock;
        auto last = Clock::now();
        while (true) {
            server.poll(5);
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
        platform.set_server(answer_request);
        if (!options.response.empty()) platform.store("response", read_file(options.response));
        return platform;
    }

    void advance(uint32_t ms) {
        platform_.advance(ms);
        apply_touches();
        app_.update();
    }

    void apply_touches() {
        while (!touches_.empty()) {
            const std::optional<Point> next = touches_.front();
            if (next.has_value() != platform_.touch().has_value()) {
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

    Response answer(const Request& request) {
        const std::string route = request.method + " " + request.target;
        if (route == "GET /") return {200, "text/html; charset=utf-8", kPage};
        if (route == "GET /revision") {
            return {200, "text/plain", std::to_string(platform_.revision())};
        }
        if (route == "GET /screen.png") return {200, "image/png", platform_.png()};
        if (route == "POST /release") {
            touches_.push_back(std::nullopt);
            return status(204);
        }
        if (route.rfind("POST /touch?", 0) == 0) {
            Point point{};
            if (std::sscanf(route.c_str(), "POST /touch?x=%d&y=%d", &point.x, &point.y) != 2 ||
                point.x < 0 || point.x >= kScreenWidth || point.y < 0 ||
                point.y >= kScreenHeight) {
                return status(400);
            }
            touches_.push_back(point);
            return status(204);
        }
        return status(404);
    }

    PcPlatform platform_;
    App app_;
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
    try {
        simulator.run(options.port);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
