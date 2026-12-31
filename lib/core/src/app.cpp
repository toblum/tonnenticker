#include "app.h"

#include <lvgl.h>

#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "bin_view.h"
#include "binable.h"
#include "dates_updater.h"
#include "led_signal.h"
#include "location.h"
#include "main_screen.h"
#include "packed_image.h"
#include "setup.h"
#include "setup_screen.h"

namespace tonnenticker {

namespace {

constexpr int kDrawBufferLines = 24;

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
    const Settings settings;
    std::optional<DatesUpdater> updater;
    uint32_t last_uptime_ms;
    std::optional<Setup> setup;  // while there are no dates
    std::optional<SetupScreen> setup_screen;
    std::optional<Schedule> checked_dates;  // from the setup, until the time is known
    std::optional<Schedule> fetched_dates;  // stored, but not shown yet
    std::optional<MainScreen> main_screen;
    std::vector<Color> led_colors;  // of the bins to be put out, usually none
    uint32_t led_started_ms = 0;
    std::optional<Color> led;
    alignas(LV_DRAW_BUF_ALIGN) uint16_t draw_buffer[kScreenWidth * kDrawBufferLines];

    explicit State(Platform& platform, const Settings& settings)
        : platform(platform), settings(settings), last_uptime_ms(platform.uptime_ms()) {
        apply_time_zone(platform);
        updater.emplace(platform);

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
            show_dates(std::move(*schedule));
        } else {
            setup.emplace(platform);
            setup_screen.emplace(lv_screen_active(), *setup, platform);
        }
    }

    ~State() {
        setup_screen.reset();
        lv_deinit();
    }

    void show_dates(Schedule schedule) {
        if (main_screen) {
            main_screen->set_schedule(std::move(schedule));
            return;
        }
        setup_screen.reset();
        setup.reset();
        main_screen.emplace(lv_screen_active(), std::move(schedule),
                            load_language(platform).value_or(Language::kGerman), platform,
                            settings);
    }

    void choose_led_colors(const Collection* reminder) {
        if (led_colors.empty()) led_started_ms = last_uptime_ms;
        led_colors.clear();
        if (!reminder) return;
        for (const Bin& bin : reminder->bins) {
            const lv_color_t color = default_color(bin.type);
            led_colors.push_back(led_color({color.red, color.green, color.blue}));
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
        const std::optional<Point> point = state->platform.touch();
        data->state = point ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        if (point) {
            data->point.x = point->x;
            data->point.y = point->y;
        }
    }
};

App::App(Platform& platform, const Settings& settings)
    : state_(std::make_unique<State>(platform, settings)) {}

App::~App() = default;

void App::update() {
    const uint32_t uptime_ms = state_->platform.uptime_ms();
    lv_tick_inc(uptime_ms - state_->last_uptime_ms);
    state_->last_uptime_ms = uptime_ms;

    const std::optional<std::time_t> utc_time = state_->platform.utc_time();
    std::optional<MainScreen>& main_screen = state_->main_screen;
    std::optional<Setup>& setup = state_->setup;
    if (setup) {
        setup->update();
        if (std::optional<Schedule> dates = setup->take_dates()) {
            apply_time_zone(state_->platform);
            state_->updater.emplace(state_->platform);
            state_->checked_dates = std::move(dates);
            state_->fetched_dates.reset();
        }
    }
    // The first dates must not replace the setup while somebody uses it.
    const bool ready = !setup || setup->step() == Setup::Step::kFinished;
    if (ready && state_->checked_dates && utc_time) {
        state_->fetched_dates =
            state_->updater->adopt(std::move(*state_->checked_dates), *utc_time);
        state_->checked_dates.reset();
    }
    if (ready || state_->updater->busy()) {
        if (std::optional<Schedule> schedule = state_->updater->update(
                utc_time, main_screen ? &main_screen->schedule() : nullptr)) {
            state_->fetched_dates = std::move(schedule);
        }
    }
    if (ready && state_->fetched_dates) {
        state_->show_dates(std::move(*state_->fetched_dates));
        state_->fetched_dates.reset();
    }
    if (main_screen) {
        if (main_screen->show(utc_time, state_->updater->outdated_since(utc_time))) {
            state_->choose_led_colors(main_screen->reminder());
        }
    } else {
        state_->setup_screen->show();
    }
    state_->update_led();
    lv_timer_handler();
}

}  // namespace tonnenticker
