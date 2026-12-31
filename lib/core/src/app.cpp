#include "app.h"

#include <lvgl.h>

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "bin_view.h"
#include "binable.h"
#include "dates_updater.h"
#include "firmware_update.h"
#include "http_client.h"
#include "improv.h"
#include "led_signal.h"
#include "location.h"
#include "main_screen.h"
#include "packed_image.h"
#include "phone_setup.h"
#include "settings_screen.h"
#include "setup.h"
#include "setup_screen.h"
#include "update_screen.h"
#include "web_login.h"
#include "web_settings.h"

namespace tonnenticker {

namespace {

// Drawing takes a little longer with fewer, but the setup needs the memory.
constexpr int kDrawBufferLines = 12;

// A router needs some minutes to start, which is no reason to worry anybody.
constexpr uint32_t kOfflineNoticeMs = 10 * 60 * 1000;
// Without any touch the dates come back by themselves, or a reminder might be missed. Looking for
// the password of the router takes longer.
constexpr uint32_t kSettingsIdleMs = 2 * 60 * 1000;
constexpr uint32_t kSetupIdleMs = 5 * 60 * 1000;

void apply_time_zone(Platform& platform) {
    const std::optional<Location> location = load_location(platform);
    setenv("TZ", location ? location->time_zone.c_str() : kDefaultTimeZone, 1);
    tzset();
}

std::optional<Schedule> load_schedule(Platform& platform) {
    Binable provider;
    if (!platform.load("response", [&](std::string_view piece) { provider.read(piece); })) {
        return std::nullopt;
    }
    return provider.finish();
}

}  // namespace

struct App::State {
    Platform& platform;
    Settings settings;
    HttpClient http;  // outlives everything that makes requests
    std::optional<DatesUpdater> updater;
    uint32_t last_uptime_ms;
    Setup setup;  // also later: the WiFi can be changed over USB at any time
    Improv improv;
    PhoneSetup phone;
    WebLogin login;
    FirmwareUpdate update;
    FirmwareTrial trial;
    WebSettings web;
    // Only one of these four is on the display.
    std::optional<UpdateScreen> update_screen;  // while a new firmware arrives
    std::optional<SetupScreen> setup_screen;  // while there are no dates or the WiFi is changed
    std::optional<SettingsScreen> settings_screen;
    std::optional<MainScreen> main_screen;  // hidden while there is another one
    // A finger that is there at the start has just reset the device and means none of the buttons.
    bool ignore_touch = true;
    std::optional<Point> touched_at;  // what LVGL knows
    uint32_t busy_at_ms = 0;  // something else than a touch kept the setup open, latest
    uint32_t online_at_ms = last_uptime_ms;  // latest
    bool offline = false;  // for so long that the user should know
    std::optional<Schedule> checked_dates;  // from the setup, until the time is known
    std::vector<Color> led_colors;  // of the bins to be put out, usually none
    uint32_t led_started_ms = 0;
    std::optional<Color> led;
    alignas(LV_DRAW_BUF_ALIGN) uint16_t draw_buffer[kScreenWidth * kDrawBufferLines];

    explicit State(Platform& platform)
        : platform(platform), settings(load_settings(platform)), http(platform),
          last_uptime_ms(platform.uptime_ms()), setup(platform, http), improv(platform, setup),
          phone(platform, setup), login(platform), update(platform, http, login), trial(platform),
          web(platform, setup, login, settings, update) {
        apply_time_zone(platform);
        updater.emplace(platform, http);

        lv_init();
        support_packed_images();
        lv_display_t* display = lv_display_create(kScreenWidth, kScreenHeight);
        lv_display_set_user_data(display, this);
        lv_display_set_flush_cb(display, draw);
        lv_display_set_buffers(display, draw_buffer, nullptr, sizeof draw_buffer,
                               LV_DISPLAY_RENDER_MODE_PARTIAL);

        lv_obj_set_style_bg_opa(lv_screen_active(), LV_OPA_COVER, 0);

        lv_indev_t* touch = lv_indev_create();
        lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
        lv_indev_set_user_data(touch, this);
        lv_indev_set_read_cb(touch, read_touch);
        // Quick typing needs more than the default of 30 times a second.
        lv_timer_set_period(lv_indev_get_read_timer(touch), 15);

        if (std::optional<Schedule> schedule = load_schedule(platform)) {
            take_dates(std::move(*schedule));
        } else {
            open_setup();
        }
    }

    ~State() {
        setup_screen.reset();
        settings_screen.reset();
        update_screen.reset();
        lv_deinit();
    }

    // Another screen that is in use stays, see show_screen(). The LED reminds from now on.
    void take_dates(Schedule schedule) {
        if (main_screen) {
            main_screen->set_schedule(std::move(schedule));
            return;
        }
        main_screen.emplace(lv_screen_active(), std::move(schedule), setup.language(), platform,
                            settings);
    }

    // The page for the network at home. The hotspot has its own, see PhoneSetup.
    void serve_home() {
        if (phone.on()) {
            http.hold(false);
            return trial.update(phone.serving());
        }
        const bool served = platform.serve_web([this](const WebRequest& request) {
            return web.answer(request, {main_screen ? &main_screen->schedule() : nullptr,
                                        updater->key_rejected(),
                                        settings_screen && !settings_screen->shows_list(),
                                        http.running() || (http.wanted() && !update.active())});
        });
        update.update();
        // An HTTPS request and long answers to slow browsers do not fit into the memory together.
        http.hold(update.active() || platform.sends_much());
        trial.update(served || !platform.online());
        if (!web.take_change() || !main_screen) return;
        // So that the change can be seen at once, unless somebody is about to erase everything.
        if (settings_screen && settings_screen->shows_list()) settings_screen.reset();
        main_screen->configure(setup.language(), settings);
    }

    // While a new firmware arrives, instead of all other screens. False if there is none.
    bool show_update() {
        if (!update.active()) {
            if (update_screen) {
                update_screen.reset();
                if (!main_screen) open_setup();
            }
            return false;
        }
        if (!update_screen) {
            settings_screen.reset();
            setup_screen.reset();
            if (main_screen) main_screen->hide();
            update_screen.emplace(lv_screen_active(), update, texts(setup.language()));
        }
        update_screen->show();
        return true;
    }

    void open_setup() {
        settings_screen.reset();
        if (main_screen) main_screen->hide();
        setup_screen.emplace(lv_screen_active(), setup, phone, platform);
        busy_at_ms = last_uptime_ms;
    }

    void open_settings() {
        setup_screen.reset();
        if (main_screen) main_screen->hide();
        settings_screen.emplace(lv_screen_active(), setup, login, platform);
        busy_at_ms = last_uptime_ms;
    }

    void show_screen(std::optional<std::time_t> utc_time) {
        watch_wifi();
        close_when_idle();
        const bool updating = show_update();
        if (settings_screen) {
            settings_screen->show();
            if (settings_screen->wifi_wanted()) {
                open_setup();
            } else if (settings_screen->closed()) {
                settings_screen.reset();
                if (!main_screen) open_setup();
            }
        }
        if (setup_screen) {
            // Without a stored network the way back leads to the language.
            const bool left = setup.step() == Setup::Step::kFinished ||
                              setup.step() == Setup::Step::kLanguage;
            if (main_screen && left) {
                setup_screen.reset();
            } else {
                setup_screen->show();
                if (setup_screen->settings_wanted()) open_settings();
            }
        }
        if (setup_screen || settings_screen || updating) {
            // The LED reminds all the same.
            if (main_screen && main_screen->follow(utc_time)) {
                choose_led_colors(main_screen->reminder());
            }
            return;
        }
        main_screen->set_language(setup.language());
        if (main_screen->show(utc_time, updater->outdated_since(utc_time), offline)) {
            choose_led_colors(main_screen->reminder());
        }
        switch (main_screen->take_wish()) {
            case MainScreen::Wish::kNone: break;
            case MainScreen::Wish::kSettings: open_settings(); break;
            case MainScreen::Wish::kChangeWifi:
                setup.change_wifi();
                open_setup();
                break;
        }
    }

    void watch_wifi() {
        if (platform.online() || platform.wifi_ssid().empty()) {
            online_at_ms = last_uptime_ms;
            offline = false;
        } else if (last_uptime_ms - online_at_ms > kOfflineNoticeMs) {
            offline = true;  // remains, although the uptime wraps some day
        }
    }

    void close_when_idle() {
        // During the first setup there is nothing to go back to.
        if (!settings_screen && !(setup_screen && updater->has_location())) return;
        if (setup.connecting() || setup.checking() || phone.being_filled_in()) {
            busy_at_ms = last_uptime_ms;
        }
        const uint32_t idle_ms = std::min(lv_display_get_inactive_time(nullptr),
                                          last_uptime_ms - busy_at_ms);
        if (settings_screen) {
            if (idle_ms > kSettingsIdleMs) {
                settings_screen.reset();
                if (!main_screen) open_setup();
            }
        } else if (idle_ms > kSetupIdleMs && (setup.step() == Setup::Step::kWifi ||
                                              setup.step() == Setup::Step::kAddress)) {
            phone.stop();
            setup.go_back();  // to the stored network or address
        }
    }

    void choose_led_colors(const Collection* reminder) {
        if (led_colors.empty()) led_started_ms = last_uptime_ms;
        led_colors.clear();
        if (!reminder) return;
        for (const Bin& bin : reminder->bins) {
            led_colors.push_back(led_color({static_cast<uint8_t>(bin.color >> 16),
                                            static_cast<uint8_t>(bin.color >> 8),
                                            static_cast<uint8_t>(bin.color)}));
        }
    }

    void update_led() {
        const Color next = led_colors.empty()
                               ? Color{0, 0, 0}
                               : led_pulse(led_colors, last_uptime_ms - led_started_ms,
                                           settings.led_brightness);
        if (led && led->red == next.red && led->green == next.green && led->blue == next.blue) {
            return;
        }
        led = next;
        platform.set_led(next);
    }

    static void draw(lv_display_t* display, const lv_area_t* area, uint8_t* pixels) {
        auto* state = static_cast<State*>(lv_display_get_user_data(display));
        state->platform.draw({static_cast<int>(area->x1), static_cast<int>(area->y1),
                              static_cast<int>(lv_area_get_width(area)),
                              static_cast<int>(lv_area_get_height(area))},
                             reinterpret_cast<const uint16_t*>(pixels));
        lv_display_flush_ready(display);
    }

    static void read_touch(lv_indev_t* indev, lv_indev_data_t* data) {
        auto* state = static_cast<State*>(lv_indev_get_user_data(indev));
        const Touch touch = state->platform.touch();
        const bool known = touch.finger != Touch::Finger::kUnknown;
        if (state->settings_screen) state->settings_screen->look_at_finger(known);
        // For anything but the confirmation of a reset the finger is still where it was: a single
        // failed look must not break a tap.
        if (known) state->touched_at.reset();
        if (touch.finger == Touch::Finger::kNone) state->ignore_touch = false;
        if (touch.finger == Touch::Finger::kThere && !state->ignore_touch) {
            state->touched_at = touch.point;
        }
        const std::optional<Point>& point = state->touched_at;
        data->state = point ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        if (point) {
            data->point.x = point->x;
            data->point.y = point->y;
        }
    }
};

App::App(Platform& platform) : state_(std::make_unique<State>(platform)) {}

App::~App() = default;

void App::update() {
    const uint32_t uptime_ms = state_->platform.uptime_ms();
    lv_tick_inc(uptime_ms - state_->last_uptime_ms);
    state_->last_uptime_ms = uptime_ms;

    state_->http.update();
    state_->setup.update();
    state_->improv.update(state_->update.active());
    state_->phone.update();
    state_->login.update();
    state_->serve_home();
    const std::optional<std::time_t> utc_time = state_->platform.utc_time();
    std::optional<MainScreen>& main_screen = state_->main_screen;
    if (state_->setup.take_new_location()) {
        apply_time_zone(state_->platform);
        state_->updater.emplace(state_->platform, state_->http);
        if (main_screen) main_screen->configure(state_->setup.language(), state_->settings);
    }
    if (state_->setup.take_other_address()) {
        state_->checked_dates.reset();
        if (main_screen) main_screen->start_over();
    }
    if (std::optional<Schedule> dates = state_->setup.take_dates()) {
        state_->checked_dates = std::move(dates);
    }
    if (state_->checked_dates && utc_time) {
        std::optional<Schedule> dates =
            state_->updater->adopt(std::move(*state_->checked_dates), *utc_time,
                                   main_screen ? &main_screen->schedule() : nullptr);
        if (dates) state_->take_dates(std::move(*dates));
        state_->checked_dates.reset();
    }
    // Somebody who changes the WiFi or the address needs the connection for that. What has already been
    // asked for still arrives.
    const bool may_start =
        !state_->setup_screen || state_->setup.step() == Setup::Step::kFinished;
    if (std::optional<Schedule> schedule = state_->updater->update(
            utc_time, main_screen ? &main_screen->schedule() : nullptr, may_start)) {
        state_->take_dates(std::move(*schedule));
    }
    state_->show_screen(utc_time);
    state_->update_led();
    lv_timer_handler();
}

}  // namespace tonnenticker
