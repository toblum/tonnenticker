#include "address_screen.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "icons.h"
#include "search_text.h"
#include "setup_pages.h"
#include "tiles.h"

namespace tonnenticker {

namespace {

using Layout = Keyboard::Layout;

constexpr int kShortestWaitMinutes = 2;

std::string format(const char* pattern, const std::string& value) {
    char text[160];
    std::snprintf(text, sizeof text, pattern, value.c_str());
    return text;
}

// The best ones come first, the text input shows as many as fit.
std::vector<std::string> names(const std::vector<const Country*>& countries, Language language) {
    std::vector<std::string> result;
    for (const Country* country : countries) result.push_back(country->name(language));
    return result;
}

const char* cities(const Country& country, const std::string& rule) {
    for (const TimeZone& zone : country.time_zones) {
        if (rule == zone.rule) return zone.cities;
    }
    return "";
}

}  // namespace

AddressScreen::AddressScreen(lv_obj_t* parent, Setup& setup)
    : setup_(setup),
      root_(create_pages(parent, &tapped_)),
      countries_(list_countries(setup.language())),
      address_(setup.location().address),
      time_zone_(setup.location().time_zone),
      country_(find_country(address_.country)),
      page_(country_ ? Page::kOverview : Page::kCountries) {}

AddressScreen::~AddressScreen() { lv_obj_delete(root_); }

AddressScreen::Page AddressScreen::page() const {
    if (setup_.checking()) return Page::kChecking;
    if (setup_.address_failure()) return Page::kFailure;
    return page_;
}

void AddressScreen::show() {
    if (tapped_ != kNoAction) {
        const int action = std::exchange(tapped_, kNoAction);
        execute(action);
        if (setup_.step() != Setup::Step::kAddress) return;  // this screen is about to go
    }
    follow_lookup();
    if (shown_ != page()) {
        shown_ = page();
        build(*shown_);
    }
}

void AddressScreen::follow_lookup() {
    const StreetLookup& lookup = setup_.street_lookup();
    if (shown_lookup_ == lookup.revision()) return;
    shown_lookup_ = lookup.revision();
    if (page_ == Page::kSearchingPlace && lookup.places_state() != StreetLookup::State::kSearching) {
        const std::vector<std::string>& places = lookup.places();
        if (places.size() == 1) {
            choose_city(places.front());
        } else {
            page_ = places.empty() ? Page::kCity : Page::kPlaces;
        }
    } else if (shown_ == Page::kStreet && page() == Page::kStreet) {
        show_suggestions();
    }
}

void AddressScreen::execute(int action) {
    switch (action) {
        case kBack: go_back(); break;
        case kEntered: entered(input_->text()); break;
        case kSearchCountry: page_ = Page::kCountrySearch; break;
        case kTypeCity: page_ = Page::kCity; break;
        case kCheck: check(); break;
        case kRetry: setup_.retry_address(); break;
        case kCorrect:
            page_ = Page::kOverview;
            setup_.dismiss_address_failure();
            break;
        case kSaveAnyway:
            setup_.save_address_anyway();
            shown_.reset();  // may lead to another failure
            break;
        case kChangeWifi: setup_.change_wifi(); break;
        case kMoreSuggestions:
            if (page_ == Page::kStreet) address_.street = input_->text();
            page_ = page_ == Page::kStreet ? Page::kStreets : Page::kCountries;
            break;
        case kEditCountry: edit(Page::kCountries); break;
        case kEditTimeZone: edit(Page::kTimeZones); break;
        case kEditZip: edit(Page::kZip); break;
        case kEditCity: edit(Page::kCity); break;
        case kEditStreet: edit(Page::kStreet); break;
        case kEditHouseNumber: edit(Page::kHouseNumber); break;
        default: choose(static_cast<size_t>(action - kFirstItem));
    }
}

void AddressScreen::edit(Page page) {
    correcting_ = true;
    page_ = page;
}

void AddressScreen::proceed(Page next) {
    page_ = correcting_ ? Page::kOverview : next;
    correcting_ = false;
}

void AddressScreen::go_back() {
    const bool several_places = setup_.street_lookup().places().size() > 1;
    switch (page_) {
        case Page::kCountrySearch: page_ = Page::kCountries; return;
        case Page::kStreets: page_ = Page::kStreet; return;
        case Page::kSearchingPlace: page_ = Page::kZip; return;
        default: break;
    }
    if (correcting_) {
        proceed(Page::kOverview);
        return;
    }
    switch (page_) {
        case Page::kTimeZones: page_ = Page::kCountries; break;
        case Page::kZip:
            page_ = country_->time_zones.size() > 1 ? Page::kTimeZones : Page::kCountries;
            break;
        case Page::kPlaces: page_ = Page::kZip; break;
        case Page::kCity: page_ = several_places ? Page::kPlaces : Page::kZip; break;
        // The place may have been chosen automatically, so this has to lead there.
        case Page::kStreet:
            address_.street = input_->text();
            page_ = several_places ? Page::kPlaces : Page::kCity;
            break;
        case Page::kHouseNumber:
            address_.house_number = input_->text();
            page_ = Page::kStreet;
            break;
        default: setup_.go_back();
    }
}

void AddressScreen::entered(const std::string& entry) {
    InputProblem problem = InputProblem::kNone;
    switch (page_) {
        case Page::kCountrySearch:
            if (found_countries_.empty()) {
                input_->show_problem(text().no_country);
            } else {
                choose_country(*countries_[found_countries_.front()]);
            }
            return;
        case Page::kZip:
            problem = setup_.check_zip(address_.country, entry);
            if (problem != InputProblem::kNone) break;
            address_.zip = format_zip(*country_, entry);
            after_zip();
            break;
        case Page::kCity:
            problem = setup_.check_city(entry);
            if (problem == InputProblem::kNone) choose_city(trim(entry));
            break;
        case Page::kStreet:
            problem = setup_.check_street(entry);
            if (problem == InputProblem::kNone) choose_street(trim(entry));
            break;
        case Page::kHouseNumber:
            problem = setup_.check_house_number(entry);
            if (problem != InputProblem::kNone) break;
            address_.house_number = trim(entry);
            if (correcting_) {
                proceed(Page::kOverview);
            } else {
                check();
            }
            break;
        default: break;
    }
    if (problem != InputProblem::kNone) input_->show_problem(describe(problem, text()));
}

void AddressScreen::choose(size_t index) {
    switch (page_) {
        case Page::kCountries:
            if (index < countries_.size()) choose_country(*countries_[index]);
            break;
        case Page::kCountrySearch:
            if (index < found_countries_.size()) {
                choose_country(*countries_[found_countries_[index]]);
            }
            break;
        case Page::kTimeZones:
            if (index < country_->time_zones.size()) {
                time_zone_ = country_->time_zones.begin()[index].rule;
                proceed(Page::kZip);
            }
            break;
        case Page::kPlaces:
            if (index + 1 < offered_.size()) {
                choose_city(offered_[index]);
            } else {  // none of these
                address_.city.clear();
                page_ = Page::kCity;
            }
            break;
        case Page::kStreet:
        case Page::kStreets:
            if (index < offered_.size()) choose_street(std::string(offered_[index]));
            break;
        default: break;
    }
}

void AddressScreen::choose_country(const Country& country) {
    if (country_ != &country) {  // nothing of it can be right
        address_ = {};
        setup_.street_lookup().clear();
    }
    country_ = &country;
    address_.country = country.code;
    correcting_ = false;
    if (country.time_zones.size() == 1) time_zone_ = country.time_zones.begin()->rule;
    page_ = country.time_zones.size() == 1 ? Page::kZip : Page::kTimeZones;
}

void AddressScreen::after_zip() {
    if (!StreetLookup::covers(address_.country)) {
        page_ = Page::kCity;
        return;
    }
    page_ = Page::kSearchingPlace;
    StreetLookup& lookup = setup_.street_lookup();
    lookup.find_places(address_.country, address_.zip);
    shown_lookup_ = lookup.revision() - 1;  // it may know them already
}

void AddressScreen::choose_city(const std::string& city) {
    address_.city = city;
    const InputProblem problem = setup_.check_city(city);  // suggestions have no limit
    if (problem == InputProblem::kNone) {
        proceed(Page::kStreet);
    } else {
        show_problem_at_field(problem);
    }
}

void AddressScreen::choose_street(const std::string& street) {
    address_.street = street;
    proceed(Page::kHouseNumber);
}

void AddressScreen::check() {
    page_ = Page::kOverview;
    const InputProblem problem = setup_.check_address(address_, time_zone_);
    if (problem == InputProblem::kNone) return;
    correcting_ = true;
    show_problem_at_field(problem);
}

void AddressScreen::show_problem_at_field(InputProblem problem) {
    problem_ = problem;
    switch (problem) {
        case InputProblem::kCityMissing:
        case InputProblem::kCityTooLong: page_ = Page::kCity; break;
        case InputProblem::kStreetMissing:
        case InputProblem::kStreetTooLong: page_ = Page::kStreet; break;
        case InputProblem::kHouseNumberTooLong: page_ = Page::kHouseNumber; break;
        default: page_ = Page::kZip;
    }
}

void AddressScreen::changed() {
    switch (page_) {
        case Page::kCountrySearch: show_suggestions(); break;
        case Page::kZip:
            // The last digit is enough.
            if (static_cast<int>(input_->text().size()) == zip_digits(*country_)) {
                tapped_ = kEntered;
            }
            break;
        case Page::kStreet:
            if (StreetLookup::covers(address_.country)) {
                setup_.street_lookup().find_streets(address_.country, address_.zip, address_.city,
                                                    input_->text());
            }
            break;
        default: break;
    }
}

void AddressScreen::show_suggestions() {
    if (page_ == Page::kCountrySearch) {
        const std::vector<std::string> all = names(countries_, setup_.language());
        found_countries_ = find_matches(all, fold(input_->text()));
        std::vector<std::string> found;
        for (const size_t index : found_countries_) found.push_back(all[index]);
        input_->show_suggestions(found);
        return;
    }
    if (!StreetLookup::covers(address_.country)) return;
    const StreetLookup& lookup = setup_.street_lookup();
    offered_ = lookup.streets();
    if (!offered_.empty()) {
        input_->show_suggestions(offered_);
        return;
    }
    switch (lookup.streets_state()) {
        case StreetLookup::State::kIdle: input_->show_hint(text().type_for_streets); break;
        case StreetLookup::State::kSearching: input_->show_hint(text().searching_streets); break;
        case StreetLookup::State::kDone: input_->show_hint(text().no_streets); break;
        case StreetLookup::State::kFailed: input_->show_hint(text().street_lookup_failed); break;
    }
}

void AddressScreen::build(Page page) {
    lv_obj_clean(root_);
    input_.reset();
    const std::string zip_and_city = address_.zip + " " + address_.city;
    const StreetLookup& lookup = setup_.street_lookup();
    switch (page) {
        case Page::kCountries: build_countries(); break;
        case Page::kCountrySearch:
            build_input({text().search_country, "", text().next, false, Layout::kName, true});
            changed();
            break;
        case Page::kTimeZones: {
            std::vector<std::string> rows;
            for (const TimeZone& zone : country_->time_zones) rows.push_back(zone.cities);
            build_list(text().choose_time_zone, rows);
            break;
        }
        case Page::kZip: {
            const int digits = zip_digits(*country_);
            std::string zip = address_.zip;
            if (digits) {  // the rest of the format comes by itself
                zip.erase(std::remove_if(zip.begin(), zip.end(),
                                         [](char c) { return c < '0' || c > '9'; }),
                          zip.end());
            }
            build_input({text().zip, zip, text().next, false,
                         digits                    ? Layout::kNumber
                         : address_.country == "NL" ? Layout::kNumberAndLetters
                                                    : Layout::kCapitals,
                         false, digits ? static_cast<uint32_t>(digits) : 10});
            break;
        }
        case Page::kSearchingPlace:
            add_message(root_, text().searching_place, address_.zip, "");
            add_rolling_bin(root_);
            add_action_button(root_, area((kScreenWidth - 200) / 2, kButtonTop, 200, kButtonHeight),
                              kTypeCity, text().type_yourself);
            break;
        case Page::kPlaces: {
            offered_ = lookup.places();
            offered_.push_back(text().other_place);  // see choose()
            build_list(text().choose_place, offered_);
            break;
        }
        case Page::kCity: {
            const bool failed = lookup.places_state() == StreetLookup::State::kFailed;
            const bool unknown =
                lookup.places_state() == StreetLookup::State::kDone && lookup.places().empty();
            const bool covered = StreetLookup::covers(address_.country);
            build_input({covered && failed    ? text().city_lookup_failed
                         : covered && unknown ? text().city_unknown_zip
                                              : text().city,
                         address_.city, text().next, false, Layout::kName, false, 50});
            break;
        }
        case Page::kStreet:
            build_input({format(text().street_format, zip_and_city), address_.street, text().next,
                         false, Layout::kName, StreetLookup::covers(address_.country)});
            changed();
            show_suggestions();
            break;
        case Page::kStreets: build_list(text().choose_street, offered_); break;
        case Page::kHouseNumber:
            build_input({format(text().house_number_format, address_.street), address_.house_number,
                         correcting_ ? text().next : text().check_address, false,
                         Layout::kNumberAndLetters, false, 10});
            break;
        case Page::kOverview: build_overview(); break;
        case Page::kChecking:
            add_message(root_, text().checking_address, one_line(setup_.location().address), "");
            add_rolling_bin(root_);
            break;
        case Page::kFailure: build_failure(); break;
    }
    if (input_ && problem_ != InputProblem::kNone) {
        input_->show_problem(describe(problem_, text()));
        problem_ = InputProblem::kNone;
    }
}

void AddressScreen::build_input(TextInput::Options options) {
    input_.emplace(root_, options, setup_.language(),
                   TextInput::Actions{[this] { tapped_ = kEntered; }, [this] { tapped_ = kBack; },
                                      [this] { changed(); },
                                      [this](int index) {
                                          tapped_ = index == TextInput::kMore ? kMoreSuggestions
                                                                              : kFirstItem + index;
                                      }});
}

void AddressScreen::build_countries() {
    add_header(root_, text().choose_country);
    add_header_button(root_, 0, kIconBack, kBack);
    add_header_button(root_, kScreenWidth - kIconButtonSize, kIconSearch, kSearchCountry);
    add_tiles(add_list(root_),
              {names(countries_, setup_.language()), kFirstItem, 2, kLikelyCountries});
}

void AddressScreen::build_list(const char* title, const std::vector<std::string>& rows) {
    add_header(root_, title);
    add_header_button(root_, 0, kIconBack, kBack);
    add_tiles(add_list(root_), {rows, kFirstItem});
}

void AddressScreen::build_overview() {
    add_header(root_, text().tap_to_change);
    add_header_button(root_, 0, kIconBack, kBack);
    add_box(root_, area(0, kHeaderHeight, kScreenWidth, kScreenHeight - kHeaderHeight), kStreet);
    constexpr int kSmall = 92;
    constexpr int kLarge = kScreenWidth - 3 * kMargin - kSmall;
    int top = kHeaderHeight + kMargin;
    const auto add_cell = [&](int x, int width, Action action, const std::string& value) {
        lv_obj_t* cell = add_action_button(root_, area(x, top, width, kRowHeight - kMargin), action,
                                           nullptr);
        add_text(cell, area(8, 0, width - 12, kRowHeight - kMargin), {value.c_str()},
                 {&font_condensed_22, &font_condensed_17, &font_condensed_14}, kInk);
    };
    add_cell(kMargin, kLarge, kEditStreet, address_.street);
    if (address_.house_number.empty()) {
        add_cell(2 * kMargin + kLarge, kSmall, kEditHouseNumber, text().house_number_empty);
    } else {
        add_cell(2 * kMargin + kLarge, kSmall, kEditHouseNumber, address_.house_number);
    }
    top += kRowHeight;
    add_cell(kMargin, kSmall, kEditZip, address_.zip);
    add_cell(2 * kMargin + kSmall, kLarge, kEditCity, address_.city);
    top += kRowHeight;
    if (country_->time_zones.size() == 1) {
        add_cell(kMargin, kScreenWidth - 2 * kMargin, kEditCountry,
                 country_->name(setup_.language()));
    } else {
        add_cell(kMargin, kHalfWidth, kEditCountry, country_->name(setup_.language()));
        add_cell(2 * kMargin + kHalfWidth, kHalfWidth, kEditTimeZone,
                 cities(*country_, time_zone_));
    }
    top += kRowHeight;
    add_action_button(root_, area(kMargin, top, kScreenWidth - 2 * kMargin, 48), kCheck,
                      text().check_address, kDoneGreen);
}

void AddressScreen::build_failure() {
    const Setup::AddressFailure failure = *setup_.address_failure();
    const char* title = text().provider_failed;
    std::string hint = text().provider_failed_hint;
    bool address_wrong = false;
    if (!failure.error) {
        title = text().not_stored;
        hint = text().address_not_stored_hint;
    }
    switch (failure.error.value_or(FetchError::kProviderFailed)) {
        case FetchError::kUnknownAddress:
            title = text().unknown_address;
            hint = text().unknown_address_hint;
            address_wrong = true;
            break;
        case FetchError::kNoResult:
            title = text().no_result;
            hint = text().no_result_hint;
            address_wrong = true;
            break;
        case FetchError::kRateLimited:
            title = text().rate_limited;
            hint = text().rate_limited_hint;
            if (failure.wait_s) {
                char wait[100];
                std::snprintf(wait, sizeof wait, text().rate_limited_format,
                              std::max(kShortestWaitMinutes,
                                       static_cast<int>((*failure.wait_s + 59) / 60)));
                hint = wait;
            }
            break;
        case FetchError::kOffline:
            title = text().no_internet;
            hint = text().no_internet_hint;
            break;
        case FetchError::kInvalidApiKey:
            title = text().invalid_api_key;
            hint = text().invalid_api_key_hint;
            break;
        case FetchError::kProviderFailed: break;
    }
    add_message(root_, title, one_line(setup_.location().address), hint.c_str());
    if (failure.error == FetchError::kNoResult) {
        add_choice(root_, kSaveAnyway, text().save_anyway, kCorrect, text().change_address);
    } else if (address_wrong) {
        add_choice(root_, kRetry, text().try_again, kCorrect, text().change_address);
    } else if (failure.error == FetchError::kOffline) {
        add_choice(root_, kChangeWifi, text().change_wifi, kRetry, text().try_again);
    } else {
        add_choice(root_, kCorrect, text().change_address, kRetry, text().try_again);
    }
}

}  // namespace tonnenticker
