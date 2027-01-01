#pragma once

// Drives the whole app like a user: passes time, taps on visible texts, reads the screen.

#include <lvgl.h>
#include <unity.h>

#include <algorithm>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "app.h"
#include "icons.h"
#include "locate.h"
#include "pc_platform.h"
#include "settings.h"
#include "tiles.h"

namespace tonnenticker {

inline std::time_t utc(int year, int month, int day, int hour, int minute, int second = 0) {
    std::tm time{};
    time.tm_year = year - 1900;
    time.tm_mon = month - 1;
    time.tm_mday = day;
    time.tm_hour = hour;
    time.tm_min = minute;
    time.tm_sec = second;
    return timegm(&time);
}

class AppDriver {
public:
    PcPlatform platform;

    // Without a response the device has not been set up yet, without a language it is new.
    explicit AppDriver(std::optional<std::time_t> time, const std::string& response = "",
                       const std::string& language = "de", const Settings& settings = {}) {
        TEST_ASSERT_FALSE_MESSAGE(app_, "LVGL is global, so only one app can exist at a time");
        platform.set_utc_time(time);
        if (!language.empty()) platform.store("language", language);
        if (!response.empty()) platform.store("response", response);
        save_settings(platform, settings);
        restart();
    }

    ~AppDriver() { app_.reset(); }
    AppDriver(const AppDriver&) = delete;
    AppDriver& operator=(const AppDriver&) = delete;

    // Call before each test. A failed test jumps out without any destructor, which must not
    // disturb the next one.
    static void clean_up() { app_.reset(); }

    // Only what the platform has stored survives. The clock keeps running.
    void restart() {
        app_.reset();
        platform.power_cycle();
        app_ = std::make_unique<App>(platform);
        run_for(200);
    }

    // Restarts with other dates, as if the provider had changed them.
    void restart_with(const std::string& response) {
        platform.store("response", response);
        restart();
    }

    void set_time(std::optional<std::time_t> time) {
        platform.set_utc_time(time);
        run_for(100);
    }

    void run_for(uint32_t ms) {
        for (uint32_t passed = 0; passed < ms; passed += 5) {
            platform.advance(5);
            update();
        }
    }

    // The app does not run for so long.
    void stall(uint32_t ms) { platform.advance(ms); }

    // The same in larger steps, for some minutes.
    void pass_seconds(int seconds) {
        for (int i = 0; i < seconds * 4; ++i) {
            platform.advance(250);
            update();
        }
        run_for(200);
    }

    // For long periods: the app only runs every ten seconds.
    void pass_hours(double hours) {
        for (int i = 0; i < hours * 360; ++i) {
            platform.advance(10000);
            update();
        }
        run_for(200);
    }

    // True if exactly this text can be read on the screen.
    bool shows(const std::string& text) const {
        if (const std::optional<lv_point_t> tile = find_tile(text)) {
            constexpr int kListTop = 46;
            return tile->y > kListTop + 10 && tile->y < kScreenHeight - 10;
        }
        lv_obj_t* label = find(lv_screen_active(), text);
        return label && is_drawn(label);
    }

    // All visible texts from top to bottom, those in the same line from left to right.
    std::vector<std::string> visible_texts() const {
        std::vector<lv_obj_t*> labels = visible_labels();
        std::sort(labels.begin(), labels.end(), [](lv_obj_t* a, lv_obj_t* b) {
            const lv_area_t first = coords(a), second = coords(b);
            return std::tie(first.y1, first.x1) < std::tie(second.y1, second.x1);
        });
        std::vector<std::string> texts;
        for (lv_obj_t* label : labels) {
            const std::string text = lv_label_get_text(label);
            if (text != kIconSettings) texts.push_back(text);  // everywhere on the main screen
        }
        return texts;
    }

    // Describes the first text that is cut off, overlaps another one or cannot be seen.
    // Empty if all is well.
    std::string layout_problem() const {
        const std::vector<lv_obj_t*> labels = visible_labels();
        for (lv_obj_t* label : labels) {
            const std::string text = lv_label_get_text(label);
            if (text.empty() || is_scrolled_away(label)) continue;
            if (!is_drawn(label)) return "not on the screen: " + text;
            const lv_area_t area = coords(label);
            const lv_font_t* font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
            if (has_missing_character(text, font)) return "not in the font: " + text;
            lv_point_t needed;
            lv_text_get_size(&needed, text.c_str(), font, 0, 0, lv_area_get_width(&area),
                             LV_TEXT_FLAG_NONE);
            if (needed.y > lv_area_get_height(&area)) return "cut off: " + text;
            for (size_t start = 0; start < text.size();) {
                const size_t end = std::min(text.find_first_of(" -", start), text.size());
                lv_text_get_size(&needed, text.substr(start, end - start).c_str(), font, 0, 0,
                                 LV_COORD_MAX, LV_TEXT_FLAG_NONE);
                if (needed.x > lv_area_get_width(&area)) {
                    return "broken inside a word: " + text;
                }
                start = end + 1;
            }
            for (lv_obj_t* other : labels) {
                const lv_area_t other_area = coords(other);
                if (label != other && !is_scrolled_away(other) && area.x1 <= other_area.x2 && other_area.x1 <= area.x2 &&
                    area.y1 <= other_area.y2 && other_area.y1 <= area.y2) {
                    return "overlap: " + text + " / " + lv_label_get_text(other);
                }
            }
        }
        return "";
    }

    // Also reaches the keys of the keyboard.
    void tap(const std::string& text) {
        const std::optional<lv_point_t> point = locate(text);
        TEST_ASSERT_TRUE_MESSAGE(point, ("Nothing to tap: " + text).c_str());
        tap(Point{point->x, point->y});
    }

    // Scrolls down until the text can be tapped.
    void tap_in_list(const std::string& text) {
        for (int i = 0; i < 20 && locate(text) && locate(text)->y > 225; ++i) {
            drag({160, 200}, {160, 100});
        }
        tap(text);
    }

    // Moves the finger evenly in half a second.
    void drag(Point from, Point to) {
        for (int i = 0; i <= 10; ++i) {
            press(Point{from.x + (to.x - from.x) * i / 10, from.y + (to.y - from.y) * i / 10});
            run_for(50);
        }
        platform.release();
        run_for(1000);
    }

    // Leaves the finger there. Returns where that is.
    Point press(const std::string& text) {
        const std::optional<lv_point_t> found = locate(text);
        TEST_ASSERT_TRUE_MESSAGE(found, ("Nothing to press: " + text).c_str());
        const Point point{found->x, found->y};
        press(point);
        return point;
    }

    // Where in the picture, also if that is upside down on the glass.
    void press(Point point) { platform.press(platform.on_glass(point)); }

    void hold(const std::string& text, uint32_t ms) {
        press(text);
        run_for(ms);
        platform.release();
        run_for(300);
    }

    // Finds each character on the pages of the keyboard.
    void type(const std::string& text) {
        for (size_t i = 0; i < text.size();) {
            size_t end = i + 1;
            while (end < text.size() && (text[end] & 0xC0) == 0x80) ++end;
            type_character(text.substr(i, end - i));
            i = end;
        }
    }

    void tap(Point point) {
        press(point);
        run_for(100);
        platform.release();
        run_for(300);
    }

private:
    static inline std::unique_ptr<App> app_;

    void update() {
        app_->update();
        if (platform.take_reset() || platform.take_restart()) restart();
    }

    void type_character(const std::string& character) {
        if (!locate(character) && locate("abc")) tap("abc");
        for (const char* page : {"", "123", "#=<", "abc", "äöé", "1/3", "2/3", "abc"}) {
            if (*page) tap(page);
            if (locate(character)) return tap(character);
            if (!locate(kIconShift)) continue;
            for (int state = 0; state < 3; ++state) {  // off, once, locked
                tap(kIconShift);
                if (locate(character)) return tap(character);
            }
        }
        TEST_FAIL_MESSAGE(("Not on the keyboard: " + character).c_str());
    }

    static lv_area_t coords(lv_obj_t* object) {
        lv_area_t area;
        lv_obj_get_coords(object, &area);
        return area;
    }

    static std::vector<lv_obj_t*> visible_labels(lv_obj_t* object = lv_screen_active()) {
        std::vector<lv_obj_t*> labels;
        if (lv_obj_is_hidden(object)) return labels;
        if (lv_obj_check_type(object, &lv_label_class)) labels.push_back(object);
        for (uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
            for (lv_obj_t* label : visible_labels(lv_obj_get_child(object, i))) {
                labels.push_back(label);
            }
        }
        return labels;
    }

    static lv_obj_t* find(lv_obj_t* object, const std::string& text) {
        if (lv_obj_is_hidden(object)) return nullptr;
        if (lv_obj_check_type(object, &lv_label_class) && text == lv_label_get_text(object)) {
            return object;
        }
        for (uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
            if (lv_obj_t* found = find(lv_obj_get_child(object, i), text)) return found;
        }
        return nullptr;
    }

    static bool has_missing_character(const std::string& text, const lv_font_t* font) {
        for (size_t i = 0; i < text.size();) {
            const auto lead = static_cast<uint8_t>(text[i++]);
            uint32_t letter = lead < 0x80 ? lead : lead < 0xE0 ? lead & 0x1F : lead & 0x0F;
            while (i < text.size() && (text[i] & 0xC0) == 0x80) letter = letter << 6 | (text[i++] & 0x3F);
            lv_font_glyph_dsc_t glyph;
            if (letter >= ' ' && (!lv_font_get_glyph_dsc(font, &glyph, letter, 0) ||
                                  glyph.is_placeholder)) {
                return true;
            }
        }
        return false;
    }

    // Outside of a list, or cut by its edge
    static bool is_scrolled_away(lv_obj_t* label) {
        for (lv_obj_t* list = lv_obj_get_parent(label); list; list = lv_obj_get_parent(list)) {
            if (!lv_obj_is_scrollable(list)) continue;
            return coords(label).y1 < coords(list).y1 || coords(label).y2 > coords(list).y2;
        }
        return false;
    }

    // Completely on the screen, and the pixels there are not all the same.
    bool is_drawn(lv_obj_t* label) const {
        lv_area_t area;
        lv_obj_get_coords(label, &area);
        if (area.x1 < 0 || area.y1 < 0 || area.x2 >= kScreenWidth || area.y2 >= kScreenHeight) {
            return false;
        }
        const auto pixel = [this](int x, int y) {
            const Point point = platform.on_glass({x, y});
            return platform.pixel(point.x, point.y);
        };
        for (int y = area.y1; y <= area.y2; ++y) {
            for (int x = area.x1; x <= area.x2; ++x) {
                if (pixel(x, y) != pixel(area.x1, area.y1)) return true;
            }
        }
        return false;
    }
};

}  // namespace tonnenticker

#define ASSERT_SHOWS(driver, text) \
    TEST_ASSERT_TRUE_MESSAGE((driver).shows(text), (std::string("Not on the screen: ") + (text)).c_str())
#define ASSERT_SHOWS_NOT(driver, text) \
    TEST_ASSERT_FALSE_MESSAGE((driver).shows(text), (std::string("Unexpectedly on the screen: ") + (text)).c_str())
