#include "main_screen.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

#include "bin_view.h"
#include "images/bin_images.h"
#include "reminder_view.h"
#include "widgets.h"

namespace tonnenticker {

namespace {

// Whether both lead to the same picture, given the same dates and the same day.
bool looks_the_same(const Agenda& a, const Agenda& b) {
    return a.reminding == b.reminding &&
           std::equal(a.entries.begin(), a.entries.end(), b.entries.begin(), b.entries.end(),
                      [](const Agenda::Entry& x, const Agenda::Entry& y) {
                          return x.collection.day == y.collection.day && x.done == y.done &&
                                 x.can_toggle == y.can_toggle;
                      });
}

std::optional<Day> load_today(Platform& platform) {
    std::string today;
    platform.load("today", [&](std::string_view piece) { today += piece; });
    return parse_day(today);
}

constexpr uint32_t kSky = 0xDCE9F1;
constexpr uint32_t kHouses = 0x9DB7C6;

constexpr uint32_t kDoubleTapMs = 1000;

constexpr int kStreetTop = 115;
constexpr int kCardTop = 150;
constexpr int kCardWidth = (kScreenWidth - 4 * kMargin) / 3;
constexpr int kCardHeight = kScreenHeight - 3 - kCardTop;
constexpr int kCards = 3;
constexpr size_t kMaxCardRows = 4;

constexpr int card_x(int index) { return kMargin + index * (kCardWidth + kMargin); }

}  // namespace

MainScreen::MainScreen(lv_obj_t* parent, Schedule schedule, Language language, Platform& platform,
                       const Settings& settings)
    : parent_(parent),
      schedule_(std::move(schedule)),
      text_(&texts(language)),
      platform_(platform),
      settings_(settings) {
    color_bins();
    std::string done;
    platform_.load("done", [&](std::string_view piece) { done += piece; });
    done_ = DoneCollections(done);
    lv_obj_set_scrollable(parent_, false);
    lv_obj_add_event_cb(
        parent_,
        [](lv_event_t* event) {
            // The tapped object must not vanish during the event, so show() does the rest.
            auto* self = static_cast<MainScreen*>(lv_event_get_user_data(event));
            if (!self->built_) return;  // meant for the screen shown instead
            if (lv_event_get_target_obj(event) == self->wifi_notice_) {
                self->wish_ = Wish::kChangeWifi;
            } else if (const std::optional<Day> day = toggled_day(event)) {
                self->toggled_ = day;
                self->toggled_at_ms_ = lv_tick_get();
            } else if (!self->toggled_at_ms_ ||
                       lv_tick_elaps(*self->toggled_at_ms_) > kDoubleTapMs) {
                self->wish_ = Wish::kSettings;
            }
        },
        LV_EVENT_CLICKED, this);
}

void MainScreen::set_schedule(Schedule schedule) {
    schedule_ = std::move(schedule);
    color_bins();
    built_ = planned_ = false;
}

void MainScreen::start_over() {
    set_schedule({});
    done_ = {};
    toggled_.reset();  // a tap on a collection there
}

void MainScreen::configure(Language language, const Settings& settings) {
    text_ = &texts(language);
    settings_ = settings;
    color_bins();
    built_ = planned_ = false;
}

void MainScreen::color_bins() {
    for (Bin& bin : schedule_.bins) bin.color = settings_.bin_colors[static_cast<int>(bin.type)];
}

void MainScreen::hide() {
    lv_obj_clean(parent_);
    wifi_notice_ = nullptr;
    built_ = false;
}

void MainScreen::set_language(Language language) {
    if (text_ == &texts(language)) return;
    text_ = &texts(language);
    built_ = false;
}

bool MainScreen::is_planned(std::optional<std::time_t> utc_time) const {
    std::optional<std::time_t> minute;
    if (utc_time) minute = *utc_time / 60;
    return planned_ && minute == minute_ && !toggled_;
}

bool MainScreen::follow(std::optional<std::time_t> utc_time) {
    return !is_planned(utc_time) && plan_again(utc_time);
}

bool MainScreen::show(std::optional<std::time_t> utc_time,
                      std::optional<std::time_t> outdated_since, bool offline) {
    std::optional<Day> outdated_day;
    if (outdated_since) outdated_day = local_time(*outdated_since).day;
    const bool changed = !is_planned(utc_time) && plan_again(utc_time);
    if (built_ && !changed && outdated_day == outdated_since_ && offline == offline_) return false;
    outdated_since_ = outdated_day;
    offline_ = offline;
    built_ = true;
    rebuild();
    return true;
}

// Returns whether that leads to another picture or reminder.
bool MainScreen::plan_again(std::optional<std::time_t> utc_time) {
    minute_.reset();
    if (utc_time) minute_ = *utc_time / 60;
    if (toggled_) toggle(*toggled_);
    toggled_.reset();

    std::optional<Day> today;
    Agenda agenda;
    if (utc_time) {
        const LocalTime local = local_time(*utc_time);
        today = local.day;
        agenda = plan(schedule_, done_, settings_, local, 1 + kCards);
        if (today != today_) platform_.save("today", format_iso(*today));
    } else if (const std::optional<Day> last_known = load_today(platform_)) {
        // Better than nothing after a power cut without internet, but no reason to remind.
        for (Collection& collection :
             upcoming(schedule_, *last_known, 1 + kCards, settings_.hidden_types)) {
            agenda.entries.push_back({std::move(collection), false, false});
        }
    }
    const bool changed = !planned_ || today != today_ || !looks_the_same(agenda, agenda_);
    today_ = today;
    agenda_ = std::move(agenda);
    planned_ = true;
    return changed;
}

void MainScreen::toggle(Day day) {
    for (const Agenda::Entry& entry : agenda_.entries) {
        if (entry.collection.day != day) continue;
        if (entry.done) {
            done_.remove(day);
        } else {
            done_.add(entry.collection);
        }
        done_.remove_before(*today_);
        platform_.save("done", done_.text());
    }
}

void MainScreen::rebuild() {
    lv_obj_clean(parent_);
    wifi_notice_ = nullptr;
    const std::vector<Agenda::Entry>& entries = agenda_.entries;
    if (agenda_.reminding) {
        build_reminder(parent_, agenda_, *today_, *text_);
        add_settings_hint(parent_);
        return;
    }
    add_scenery();
    add_settings_hint(parent_);
    const std::string notice = this->notice();
    if (entries.empty()) {
        if (today_) {
            add_message(text_->no_dates, notice.empty() ? text_->no_dates_hint : notice.c_str());
        } else {
            add_message(notice.c_str(), "");
        }
        if (offline_) add_wifi_notice(area(60, 194, kScreenWidth - 120, 42));
        return;
    }
    add_headline(entries[0]);
    add_bins(parent_, entries[0].collection.bins, kStreetTop, kLargeBinSize, 47, *text_);
    // Each notice takes the place of a card, starting with the last one.
    int cards = kCards;
    const auto next_place = [&cards] {
        return area(card_x(--cards), kCardTop, kCardWidth, kCardHeight);
    };
    if (offline_) add_wifi_notice(next_place());
    if (!notice.empty()) {
        add_text(parent_, next_place(), {notice.c_str()}, {&font_condensed_17, &font_condensed_14},
                 kSoftOnStreet, LV_TEXT_ALIGN_CENTER);
    }
    for (int i = 1; i < static_cast<int>(entries.size()) && i <= cards; ++i) {
        add_card(i - 1, entries[i]);
    }
    if (entries.size() == 1) {
        const int right = cards == kCards ? kScreenWidth : card_x(cards);
        const int margin = cards == 1 ? 6 : 20;
        add_text(parent_, area(margin, kCardTop, right - 2 * margin, kCardHeight),
                 {text_->no_further_dates}, {&font_condensed_17, &font_condensed_14}, kSoftOnStreet,
                 LV_TEXT_ALIGN_CENTER);
    }
}

// Leads to the setup, without which only a restart would help after a change of the router.
void MainScreen::add_wifi_notice(const lv_area_t& box) {
    wifi_notice_ = add_button(parent_, box, kCard);
    const int width = lv_area_get_width(&box) - 8;
    const int half = lv_area_get_height(&box) / 2;
    add_text(wifi_notice_, area(4, 0, width, half), {text_->wifi_offline},
             {&font_condensed_17, &font_condensed_14}, kInk, LV_TEXT_ALIGN_CENTER);
    add_text(wifi_notice_, area(4, half, width, half - 2), {text_->tap_to_change},
             {&font_condensed_14}, kSoftInk, LV_TEXT_ALIGN_CENTER);
}

void MainScreen::add_scenery() {
    lv_obj_set_style_bg_color(parent_, lv_color_hex(kSky), 0);
    add_silhouette(parent_, houses_image, houses_image.x, kStreetTop - 5, kHouses);
    add_street(parent_, kStreetTop);
}

void MainScreen::add_message(const char* message, const char* hint) {
    add_silhouette(parent_, cat_image, 224, kStreetTop - 1, kInk);
    const int middle = offline_ ? 168 : 190;  // the notice about the WiFi needs the rest
    add_text(parent_, area(20, kStreetTop, kScreenWidth - 40, middle - kStreetTop), {message},
             {&font_condensed_22, &font_condensed_17}, kOnStreet, LV_TEXT_ALIGN_CENTER);
    if (*hint) {
        add_text(parent_, area(20, middle, kScreenWidth - 40, offline_ ? 25 : 40), {hint},
                 {&font_condensed_17, &font_condensed_14}, kSoftOnStreet, LV_TEXT_ALIGN_CENTER);
    }
}

// What the user has to know about the dates shown, usually nothing.
std::string MainScreen::notice() const {
    if (!today_) return text_->time_unknown;
    if (!outdated_since_) return "";
    const Date date = to_date(*outdated_since_);
    char day[32];
    std::snprintf(day, sizeof day, text_->day_format, date.day, text_->months[date.month - 1]);
    char notice[64];
    std::snprintf(notice, sizeof notice, text_->updated_format, day);
    return notice;
}

void MainScreen::add_headline(const Agenda::Entry& entry) {
    const Day day = entry.collection.day;
    const Date date = to_date(day);
    const char* day_name = text_->weekdays[weekday(day)];
    const int days = today_ ? day - *today_ : -1;  // -1 if unknown

    const char* title = days == 0 ? text_->today : days == 1 ? text_->tomorrow : day_name;
    char in_days[32] = "";
    if (days > 1) std::snprintf(in_days, sizeof in_days, text_->in_days_format, days);
    char day_and_month[32];
    std::snprintf(day_and_month, sizeof day_and_month, text_->day_format, date.day,
                  text_->months[date.month - 1]);

    // "Today" and "tomorrow" leave more room than the longest weekday.
    const int details_width = entry.can_toggle ? 122 : 98;
    const int details_x = kScreenWidth - 30 - details_width;
    add_text(parent_, area(10, 0, details_x - 14, 44), {title}, {&font_headline}, kInk);
    if (entry.can_toggle) {
        add_text(parent_, area(details_x, 0, details_width, 20), {format_day(day, *text_).c_str()},
                 {&font_condensed_17}, kInk, LV_TEXT_ALIGN_RIGHT);
        add_done_button(entry);
        return;
    }
    if (today_) {
        add_text(parent_, area(details_x, 3, details_width, 21), {days < 2 ? day_name : in_days},
                 {&font_condensed_17}, kInk, LV_TEXT_ALIGN_RIGHT);
    }
    add_text(parent_, area(details_x, 24, details_width, 21), {day_and_month},
             {&font_condensed_17}, kSoftInk, LV_TEXT_ALIGN_RIGHT);
}

// A tick box in the shape of a pill: filled when done, otherwise only an outline.
void MainScreen::add_done_button(const Agenda::Entry& entry) {
    constexpr int kWidth = 92;
    constexpr int kHeight = 23;
    lv_obj_t* button =
        add_box(parent_, area(kScreenWidth - 8 - kWidth, 21, kWidth, kHeight),
                entry.done ? kDoneGreen : kSky, kHeight / 2);
    make_toggle(button, entry.collection.day);
    lv_obj_set_ext_click_area(button, 14);
    if (entry.done) {
        add_check(button, small_check_image, 9, 6, kOnStreet);
    } else {
        lv_obj_set_style_border_width(button, 2, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(kSoftInk), 0);
    }
    add_text(button, area(entry.done ? 26 : 0, 0, kWidth - (entry.done ? 32 : 0), kHeight - 1),
             {entry.done ? text_->done : text_->done_question}, {&font_condensed_17},
             entry.done ? kOnStreet : kInk, LV_TEXT_ALIGN_CENTER);
}

void MainScreen::add_card(int index, const Agenda::Entry& entry) {
    const Collection& collection = entry.collection;
    lv_obj_t* card = add_box(
        parent_, area(card_x(index), kCardTop, kCardWidth, kCardHeight),
        kCard, 8);

    std::string title = format_short_day(collection.day, *text_);
    if (today_ && collection.day == *today_) title = text_->today;
    if (today_ && collection.day == *today_ + 1) title = text_->tomorrow;
    if (entry.can_toggle) make_toggle(card, collection.day);
    if (entry.done) add_check(card, small_check_image, kCardWidth - 20, 5, kDoneGreen);
    constexpr int kTitleHeight = 21;
    constexpr int kPadding = 6;
    constexpr int kInnerWidth = kCardWidth - 2 * kPadding;
    add_text(card, area(kPadding, 0, kInnerWidth, kTitleHeight), {title.c_str()},
             {&font_condensed_17}, kInk);

    const size_t count = collection.bins.size();
    const size_t rows = std::min(count, kMaxCardRows);
    const int row_height = (kCardHeight - kTitleHeight) / static_cast<int>(rows);
    const size_t shown = count <= kMaxCardRows ? count : kMaxCardRows - 1;
    for (size_t i = 0; i < shown; ++i) {
        const Bin& bin = collection.bins[i];
        const lv_area_t row =
            area(kPadding, kTitleHeight + static_cast<int>(i) * row_height, kInnerWidth, row_height);
        if (count > 2) {
            add_badge_row(card, row, bin, *text_);
            continue;
        }
        lv_obj_t* view = create_bin(card, bin.type, bin.color, kSmallBinSize);
        const BinName name = name_of(bin, *text_);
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
                     count - shown, *text_);
    }
}

}  // namespace tonnenticker
