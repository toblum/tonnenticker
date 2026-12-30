#include "main_screen.h"

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <utility>

#include "bin_view.h"
#include "images/bin_images.h"
#include "platform.h"

namespace tonnenticker {

namespace {

constexpr uint32_t kSky = 0xDCE9F1;
constexpr uint32_t kHouses = 0x9DB7C6;
constexpr uint32_t kKerb = 0xB9C3CA;
constexpr uint32_t kStreet = 0x2B3743;
constexpr uint32_t kCard = 0xF7F5F0;
constexpr uint32_t kInk = 0x18222C;
constexpr uint32_t kSoftInk = 0x445664;
constexpr uint32_t kOnStreet = 0xFFFFFF;
constexpr uint32_t kSoftOnStreet = 0xB4C2CD;

constexpr int kMargin = 4;
constexpr int kKerbTop = 110;
constexpr int kStreetTop = 115;
constexpr int kNamesHeight = 34;
constexpr int kCardTop = 150;
constexpr int kCardWidth = (kScreenWidth - 4 * kMargin) / 3;
constexpr int kCardHeight = kScreenHeight - 3 - kCardTop;
constexpr size_t kCards = 3;
constexpr size_t kMaxLargeBins = 4;
constexpr size_t kMaxCardRows = 4;

lv_obj_t* add_box(lv_obj_t* parent, const lv_area_t& area, uint32_t color, int radius = 0) {
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_clickable(box, false);
    lv_obj_set_scrollable(box, false);
    lv_obj_set_pos(box, area.x1, area.y1);
    lv_obj_set_size(box, lv_area_get_width(&area), lv_area_get_height(&area));
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(box, lv_color_hex(color), 0);
    lv_obj_set_style_radius(box, radius, 0);
    return box;
}

// Stands on `bottom`.
void add_silhouette(lv_obj_t* parent, const image_layer_t& layer, int x, int bottom,
                    uint32_t color) {
    lv_obj_t* image = lv_image_create(parent);
    lv_image_set_src(image, layer.image);
    lv_obj_set_style_image_recolor(image, lv_color_hex(color), 0);
    lv_obj_set_pos(image, x, bottom - static_cast<int>(layer.image->header.h));
}

// x, y, width, height
lv_area_t area(int x, int y, int width, int height) {
    return {x, y, x + width - 1, y + height - 1};
}

lv_point_t text_size(const std::string& text, const lv_font_t* font, int max_width) {
    lv_point_t size;
    lv_text_get_size(&size, text.c_str(), font, 0, 0, max_width, LV_TEXT_FLAG_NONE);
    return size;
}

// Whether the text fits into the area without breaking a word apart.
bool fits(const std::string& text, const lv_font_t* font, int width, int height) {
    if (text_size(text, font, width).y > height) return false;
    for (size_t start = 0; start < text.size();) {
        const size_t end = std::min(text.find_first_of(" -", start), text.size());
        // The hyphen stays on the line, a space does not.
        const size_t length = end - start + (end < text.size() && text[end] == '-' ? 1 : 0);
        if (text_size(text.substr(start, length), font, LV_COORD_MAX).x > width) return false;
        start = end + 1;
    }
    return true;
}

// Uses the first text that fits in one of the fonts, both best first, vertically centred.
void add_text(lv_obj_t* parent, const lv_area_t& box, std::initializer_list<const char*> texts,
              std::initializer_list<const lv_font_t*> fonts, uint32_t color,
              lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
    const int width = lv_area_get_width(&box);
    const int height = lv_area_get_height(&box);
    const char* text = nullptr;
    const lv_font_t* font = nullptr;
    for (const char* candidate : texts) {
        for (const lv_font_t* candidate_font : fonts) {
            if (!text && fits(candidate, candidate_font, width, height)) {
                text = candidate;
                font = candidate_font;
            }
        }
    }

    lv_obj_t* label = lv_label_create(parent);
    int text_height;
    if (text) {
        text_height = text_size(text, font, width).y;
    } else {  // only possible with unknown names from the provider
        text = *(texts.end() - 1);
        font = *(fonts.end() - 1);
        const int line_height = lv_font_get_line_height(font);
        text_height =
            std::min<int>(text_size(text, font, width).y,
                          std::max(1, height / line_height) * line_height);
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    }
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_obj_set_pos(label, box.x1, box.y1 + (height - text_height) / 2);
    lv_obj_set_size(label, width, text_height);
    lv_label_set_text(label, text);
}

BinName name_of(const Bin& bin, const Texts& text) {
    if (bin.type == WasteType::kUnknown) return {bin.name.c_str(), bin.name.c_str()};
    return text.bins[static_cast<int>(bin.type)];
}

void add_badge_row(lv_obj_t* parent, const lv_area_t& box, const Bin& bin, const Texts& text) {
    lv_obj_t* badge = create_badge(parent, bin.type);
    lv_obj_set_pos(badge, box.x1, box.y1 + (lv_area_get_height(&box) - kBadgeSize) / 2);
    lv_area_t name_box = box;
    name_box.x1 += kBadgeSize + 4;
    const BinName name = name_of(bin, text);
    add_text(parent, name_box, {name.full, name.brief}, {&font_condensed_14, &font_condensed_12},
             kInk);
}

void add_more_row(lv_obj_t* parent, const lv_area_t& box, size_t count, const Texts& text) {
    char more[32];
    std::snprintf(more, sizeof more, text.more_format, static_cast<int>(count));
    lv_area_t text_box = box;
    text_box.x1 += kBadgeSize + 4;
    add_text(parent, text_box, {more}, {&font_condensed_14, &font_condensed_12}, kSoftInk);
}

}  // namespace

MainScreen::MainScreen(lv_obj_t* parent, Schedule schedule, Language language)
    : parent_(parent), schedule_(std::move(schedule)), text_(texts(language)) {
    lv_obj_set_scrollable(parent_, false);
}

void MainScreen::show(std::optional<std::time_t> utc_time) {
    std::optional<std::time_t> minute;
    if (utc_time) minute = *utc_time / 60;
    if (built_ && minute == minute_) return;
    minute_ = minute;

    std::optional<Day> today;
    if (utc_time) {
        std::tm local{};
        localtime_r(&*utc_time, &local);
        today = to_day({local.tm_year + 1900, local.tm_mon + 1, local.tm_mday});
    }
    if (built_ && today == today_) return;
    today_ = today;
    built_ = true;
    rebuild();
}

void MainScreen::rebuild() {
    lv_obj_clean(parent_);
    add_scenery();
    if (!today_) {
        add_message(text_.time_unknown, "");
        return;
    }
    const std::vector<Collection> collections = upcoming(schedule_, *today_, 1 + kCards);
    if (collections.empty()) {
        add_message(text_.no_dates, text_.no_dates_hint);
        return;
    }
    add_headline(collections[0].day);
    add_next(collections[0]);
    for (size_t i = 1; i < collections.size(); ++i) add_card(i - 1, collections[i]);
    if (collections.size() == 1) {
        add_text(parent_, area(20, kCardTop, kScreenWidth - 40, kCardHeight),
                 {text_.no_further_dates}, {&font_condensed_17}, kSoftOnStreet,
                 LV_TEXT_ALIGN_CENTER);
    }
}

void MainScreen::add_scenery() {
    lv_obj_set_style_bg_color(parent_, lv_color_hex(kSky), 0);
    add_silhouette(parent_, houses_image, houses_image.x, kKerbTop, kHouses);
    add_box(parent_, area(0, kKerbTop, kScreenWidth, kStreetTop - kKerbTop), kKerb);
    add_box(parent_, area(0, kStreetTop, kScreenWidth, kScreenHeight - kStreetTop), kStreet);
}

void MainScreen::add_message(const char* message, const char* hint) {
    add_silhouette(parent_, cat_image, 224, kStreetTop - 1, kInk);
    add_text(parent_, area(20, kStreetTop, kScreenWidth - 40, 76), {message},
             {&font_condensed_22, &font_condensed_17}, kOnStreet, LV_TEXT_ALIGN_CENTER);
    if (*hint) {
        add_text(parent_, area(20, 190, kScreenWidth - 40, 40), {hint},
                 {&font_condensed_17, &font_condensed_14}, kSoftOnStreet, LV_TEXT_ALIGN_CENTER);
    }
}

void MainScreen::add_headline(Day day) {
    const Date date = to_date(day);
    const char* day_name = text_.weekdays[weekday(day)];
    const int days = day - *today_;

    const char* title = days == 0 ? text_.today : days == 1 ? text_.tomorrow : day_name;
    char in_days[32];
    std::snprintf(in_days, sizeof in_days, text_.in_days_format, days);
    char day_and_month[32];
    std::snprintf(day_and_month, sizeof day_and_month, text_.day_format, date.day,
                  text_.months[date.month - 1]);

    constexpr int kDetailsWidth = 98;
    constexpr int kDetailsX = kScreenWidth - 10 - kDetailsWidth;
    add_text(parent_, area(10, 0, kDetailsX - 12, 44), {title}, {&font_headline}, kInk);
    add_text(parent_, area(kDetailsX, 3, kDetailsWidth, 21), {days < 2 ? day_name : in_days},
             {&font_condensed_17}, kInk, LV_TEXT_ALIGN_RIGHT);
    add_text(parent_, area(kDetailsX, 24, kDetailsWidth, 21), {day_and_month},
             {&font_condensed_17}, kSoftInk, LV_TEXT_ALIGN_RIGHT);
}

void MainScreen::add_next(const Collection& collection) {
    const size_t count = collection.bins.size();
    if (count <= kMaxLargeBins) {
        const int width = (kScreenWidth - 2 * kMargin) / static_cast<int>(count);
        for (size_t i = 0; i < count; ++i) {
            const Bin& bin = collection.bins[i];
            const int x = kMargin + static_cast<int>(i) * width;
            lv_obj_t* view = create_bin(parent_, bin.type, kLargeBinSize);
            lv_obj_set_pos(view, x + (width - kLargeBinSize) / 2, kStreetTop - 1 - kLargeBinSize);
            const BinName name = name_of(bin, text_);
            add_text(parent_, area(x + 2, kStreetTop, width - 4, kNamesHeight),
                     {name.full, name.brief},
                     {&font_condensed_22, &font_condensed_17, &font_condensed_14}, kOnStreet,
                     LV_TEXT_ALIGN_CENTER);
        }
        return;
    }

    // Too many to line up along the kerb, so list them. There is room for all known types.
    constexpr int kTop = 47;
    constexpr int kColumns = 3;
    constexpr int kRows = 5;
    constexpr int kRowHeight = 19;
    lv_obj_t* panel = add_box(
        parent_, area(kMargin, kTop, kScreenWidth - 2 * kMargin, kCardTop - kMargin - kTop), kCard,
        8);
    const size_t shown = count <= kColumns * kRows ? count : kColumns * kRows - 1;
    const auto cell = [](size_t index) {
        const int column = static_cast<int>(index) % kColumns;
        const int row = static_cast<int>(index) / kColumns;
        return area(6 + column * 101, 3 + row * kRowHeight, 97, kRowHeight);
    };
    for (size_t i = 0; i < shown; ++i) add_badge_row(panel, cell(i), collection.bins[i], text_);
    if (shown < count) add_more_row(panel, cell(shown), count - shown, text_);
}

void MainScreen::add_card(int index, const Collection& collection) {
    lv_obj_t* card = add_box(
        parent_, area(kMargin + index * (kCardWidth + kMargin), kCardTop, kCardWidth, kCardHeight),
        kCard, 8);

    const Date date = to_date(collection.day);
    char title[48];
    std::snprintf(title, sizeof title, text_.short_date_format,
                  text_.short_weekdays[weekday(collection.day)], date.day,
                  text_.short_months[date.month - 1]);
    if (collection.day == *today_ + 1) {
        std::snprintf(title, sizeof title, "%s", text_.tomorrow);
    }
    constexpr int kTitleHeight = 21;
    constexpr int kPadding = 6;
    constexpr int kInnerWidth = kCardWidth - 2 * kPadding;
    add_text(card, area(kPadding, 0, kInnerWidth, kTitleHeight), {title}, {&font_condensed_17},
             kInk);

    const size_t count = collection.bins.size();
    const size_t rows = std::min(count, kMaxCardRows);
    const int row_height = (kCardHeight - kTitleHeight) / static_cast<int>(rows);
    const size_t shown = count <= kMaxCardRows ? count : kMaxCardRows - 1;
    for (size_t i = 0; i < shown; ++i) {
        const Bin& bin = collection.bins[i];
        const lv_area_t row =
            area(kPadding, kTitleHeight + static_cast<int>(i) * row_height, kInnerWidth, row_height);
        if (count > 2) {
            add_badge_row(card, row, bin, text_);
            continue;
        }
        lv_obj_t* view = create_bin(card, bin.type, kSmallBinSize);
        const BinName name = name_of(bin, text_);
        if (count == 1) {
            lv_obj_set_pos(view, (kCardWidth - kSmallBinSize) / 2, kTitleHeight + 2);
            constexpr int kNameTop = kTitleHeight + 2 + kSmallBinSize;
            add_text(card, area(2, kNameTop, kCardWidth - 4, kCardHeight - kNameTop),
                     {name.full, name.brief},
                     {&font_condensed_17, &font_condensed_14, &font_condensed_12}, kInk,
                     LV_TEXT_ALIGN_CENTER);
            continue;
        }
        lv_obj_set_pos(view, 3, row.y1 + (row_height - kSmallBinSize) / 2);
        add_text(card, area(35, row.y1, kCardWidth - 36, row_height), {name.full, name.brief},
                 {&font_condensed_14, &font_condensed_12}, kInk);
    }
    if (shown < count) {
        add_more_row(card,
                     area(kPadding, kTitleHeight + static_cast<int>(shown) * row_height,
                          kInnerWidth, row_height),
                     count - shown, text_);
    }
}

}  // namespace tonnenticker
