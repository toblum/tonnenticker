#include "reminder_view.h"

#include <cstdio>
#include <string>
#include <vector>

#include "bin_view.h"
#include "platform.h"
#include "widgets.h"

namespace tonnenticker {

namespace {

constexpr uint32_t kEveningSky = 0xFF9130;
constexpr uint32_t kEveningHouses = 0xB8480F;
constexpr uint32_t kSun = 0xFFE3A6;

constexpr int kStreetTop = 150;
constexpr int kButtonTop = 185;
constexpr int kButtonHeight = 31;
constexpr int kLineTop = 219;
constexpr int kLineHeight = kScreenHeight - kLineTop;

void add_button(lv_obj_t* parent, Day day, const Texts& text) {
    constexpr int kWidth = 236;
    lv_obj_t* button =
        add_box(parent, area((kScreenWidth - kWidth) / 2, kButtonTop, kWidth, kButtonHeight),
                kCard, kButtonHeight / 2);
    lv_obj_set_style_bg_color(button, lv_color_hex(kSoftOnStreet), LV_STATE_PRESSED);
    lv_obj_set_ext_click_area(button, 6);
    make_toggle(button, day);
    add_check(button, large_check_image, 20, 8, kDoneGreen);
    add_text(button, area(44, 0, kWidth - 58, kButtonHeight), {text.mark_as_done},
             {&font_condensed_22}, kInk, LV_TEXT_ALIGN_CENTER);
}

// One of the following collections: its day and the symbols of its bins.
struct Item {
    const Agenda::Entry& entry;
    std::string title;
    const lv_font_t* font = &font_condensed_14;
    size_t shown;  // bins, the others are only counted

    static constexpr int kGap = 5;
    static constexpr int kCheckWidth = 16;
    static constexpr int kBadgeWidth = kBadgeSize + 2;
    static constexpr int kMoreWidth = 20;

    Item(const Agenda::Entry& entry, Day today, const Texts& text)
        : entry(entry),
          title(entry.collection.day == today ? text.today
                                              : format_short_day(entry.collection.day, text)),
          shown(entry.collection.bins.size()) {}

    int title_width() const {
        lv_point_t size;
        lv_text_get_size(&size, title.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        return size.x;
    }
    size_t hidden() const { return entry.collection.bins.size() - shown; }
    int width() const {
        return title_width() + kGap + (entry.done ? kCheckWidth : 0) +
               static_cast<int>(shown) * kBadgeWidth + (hidden() ? kMoreWidth : 0);
    }

    void add(lv_obj_t* line, int x) const {
        if (entry.can_toggle) {
            make_toggle(add_box(line, area(x - kGap, 0, width() + 2 * kGap, kLineHeight), kCard),
                        entry.collection.day);
        }
        add_text(line, area(x, 0, title_width(), kLineHeight), {title.c_str()}, {font}, kInk);
        x += title_width() + kGap;
        if (entry.done) {
            add_check(line, small_check_image, x, 6, kDoneGreen);
            x += kCheckWidth;
        }
        for (size_t i = 0; i < shown; ++i) {
            const Bin& bin = entry.collection.bins[i];
            lv_obj_set_pos(create_badge(line, bin.type, bin.color), x,
                           (kLineHeight - kBadgeSize) / 2);
            x += kBadgeWidth;
        }
        if (hidden()) {
            const std::string more = "+" + std::to_string(hidden());
            add_text(line, area(x, 0, kMoreWidth, kLineHeight), {more.c_str()},
                     {&font_condensed_14}, kSoftInk);
        }
    }
};

void add_following(lv_obj_t* parent, const Agenda& agenda, Day today, const Texts& text) {
    lv_obj_t* line = add_box(parent, area(0, kLineTop, kScreenWidth, kLineHeight), kCard);
    lv_obj_set_event_bubble(line, true);  // for the toggles on it
    std::vector<Item> items;
    for (size_t i = 1; i < agenda.entries.size(); ++i) {
        items.emplace_back(agenda.entries[i], today, text);
    }
    if (items.empty()) {
        add_text(line, area(4, 0, kScreenWidth - 8, kLineHeight), {text.no_further_dates},
                 {&font_condensed_14}, kSoftInk, LV_TEXT_ALIGN_CENTER);
        return;
    }

    // If it gets tight, all symbols of the first collections matter more than the last date.
    constexpr int kSmallestGap = 8;
    const auto free_width = [&items] {
        int width = kScreenWidth;
        for (const Item& item : items) width -= item.width();
        return width;
    };
    const auto fits = [&] {
        return free_width() >= kSmallestGap * static_cast<int>(items.size());
    };
    const auto use_font = [&](const lv_font_t* font) {
        for (Item& item : items) item.font = font;
        return fits();
    };
    while (!use_font(&font_condensed_14) && !use_font(&font_condensed_12)) {
        if (items.size() > 1) {
            items.pop_back();
        } else {
            --items[0].shown;
        }
    }
    const int gap = free_width() / static_cast<int>(items.size());
    int x = gap / 2;
    for (const Item& item : items) {
        item.add(line, x);
        x += item.width() + gap;
    }
}

}  // namespace

void build_reminder(lv_obj_t* parent, const Agenda& agenda, Day today, const Texts& text) {
    const Collection& collection = agenda.entries[0].collection;
    lv_obj_set_style_bg_color(parent, lv_color_hex(kEveningSky), 0);
    constexpr int kSunSize = 230;
    add_box(parent, area((kScreenWidth - kSunSize) / 2, 64, kSunSize, kSunSize), kSun,
            LV_RADIUS_CIRCLE);
    add_silhouette(parent, houses_image, houses_image.x, kStreetTop - 5, kEveningHouses);
    add_street(parent, kStreetTop);

    // Leaves room for the hint at the settings on the right.
    constexpr int kTitleX = 26;
    add_text(parent, area(kTitleX, 0, kScreenWidth - 2 * kTitleX, 40), {text.put_out_today},
             {&font_headline}, kInk, LV_TEXT_ALIGN_CENTER);
    char when[64];
    std::snprintf(when, sizeof when,
                  collection.day == today ? text.collection_today_format
                                          : text.collection_tomorrow_format,
                  format_day(collection.day, text).c_str());
    add_text(parent, area(4, 38, kScreenWidth - 8, 24), {when},
             {&font_condensed_22, &font_condensed_17}, kInk, LV_TEXT_ALIGN_CENTER);

    const size_t count = collection.bins.size();
    add_bins(parent, collection.bins, kStreetTop, count < kMaxLargeBins ? kHugeBinSize : kLargeBinSize,
             70, text);
    add_button(parent, collection.day, text);

    add_following(parent, agenda, today, text);
}

}  // namespace tonnenticker
