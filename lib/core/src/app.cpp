#include "app.h"

#include <lvgl.h>

#include <cstdlib>
#include <optional>
#include <string>
#include <utility>

#include "binable.h"
#include "main_screen.h"
#include "start_screen.h"

namespace tonnenticker {

namespace {

constexpr int kDrawBufferLines = 24;

// Until the address decides, see docs/planung.md.
constexpr char kTimeZone[] = "CET-1CEST,M3.5.0,M10.5.0/3";

Language load_language(Platform& platform) {
    std::string value;
    platform.load("language", [&](std::string_view piece) { value += piece; });
    return value == "en" ? Language::kEnglish : Language::kGerman;
}

std::optional<Schedule> load_schedule(Platform& platform) {
    Binable binable;
    Provider& provider = binable;
    if (!platform.load("response", [&](std::string_view piece) { provider.read(piece); })) {
        return std::nullopt;
    }
    return provider.finish();
}

}  // namespace

struct App::State {
    Platform& platform;
    uint32_t last_uptime_ms;
    std::optional<StartScreen> start_screen;  // while there are no dates
    std::optional<MainScreen> main_screen;
    alignas(LV_DRAW_BUF_ALIGN) uint16_t draw_buffer[kScreenWidth * kDrawBufferLines];

    explicit State(Platform& platform)
        : platform(platform), last_uptime_ms(platform.uptime_ms()) {
        setenv("TZ", kTimeZone, 1);
        tzset();

        lv_init();
        lv_display_t* display = lv_display_create(kScreenWidth, kScreenHeight);
        lv_display_set_user_data(display, this);
        lv_display_set_flush_cb(display, draw);
        lv_display_set_buffers(display, draw_buffer, nullptr, sizeof draw_buffer,
                               LV_DISPLAY_RENDER_MODE_PARTIAL);

        lv_indev_t* touch = lv_indev_create();
        lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
        lv_indev_set_user_data(touch, this);
        lv_indev_set_read_cb(touch, read_touch);

        const Language language = load_language(platform);
        if (std::optional<Schedule> schedule = load_schedule(platform)) {
            main_screen.emplace(lv_screen_active(), std::move(*schedule), language);
        } else {
            start_screen.emplace(lv_screen_active(), language);
        }
    }

    ~State() { lv_deinit(); }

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

App::App(Platform& platform) : state_(std::make_unique<State>(platform)) {}

App::~App() = default;

void App::update() {
    const uint32_t uptime_ms = state_->platform.uptime_ms();
    lv_tick_inc(uptime_ms - state_->last_uptime_ms);
    state_->last_uptime_ms = uptime_ms;

    const std::optional<std::time_t> utc_time = state_->platform.utc_time();
    if (state_->main_screen) {
        state_->main_screen->show(utc_time);
    } else {
        state_->start_screen->show(utc_time);
    }
    lv_timer_handler();
}

}  // namespace tonnenticker
