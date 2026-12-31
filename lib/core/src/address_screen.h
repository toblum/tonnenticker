#pragma once

#include <lvgl.h>

#include <optional>
#include <string>
#include <vector>

#include "countries.h"
#include "setup.h"
#include "text_input.h"

namespace tonnenticker {

// The pages for the address in the setup, with as few taps as possible: country, postal code,
// place, street, house number. Whatever can be found out is not asked. After a failed check
// everything is on one page to be corrected.
class AddressScreen {
public:
    // Starts with the address of the setup, if there is one.
    AddressScreen(lv_obj_t* parent, Setup& setup);
    ~AddressScreen();
    AddressScreen(const AddressScreen&) = delete;
    AddressScreen& operator=(const AddressScreen&) = delete;

    // Cheap when nothing visible changes, so it can be called continuously.
    void show();

private:
    enum class Page {
        kCountries,
        kCountrySearch,
        kTimeZones,
        kZip,
        kSearchingPlace,
        kPlaces,
        kCity,
        kStreet,
        kStreets,  // all suggestions
        kHouseNumber,
        kOverview,
        kChecking,
        kFailure,
    };

    // What a button does. The numbers from kFirstItem on choose something from a list.
    enum Action : int {
        kBack = 1,
        kEntered,
        kSearchCountry,
        kTypeCity,
        kCheck,
        kRetry,
        kCorrect,
        kSaveAnyway,
        kChangeWifi,
        kMoreSuggestions,
        kEditCountry,
        kEditTimeZone,
        kEditZip,
        kEditCity,
        kEditStreet,
        kEditHouseNumber,
        kFirstItem,
    };

    Page page() const;
    void execute(int action);
    void go_back();
    void entered(const std::string& text);
    void choose(size_t index);
    void show_problem_at_field(InputProblem problem);
    void choose_country(const Country& country);
    void choose_city(const std::string& city);
    void choose_street(const std::string& street);
    void edit(Page page);
    void proceed(Page next);  // or back to the overview
    void after_zip();
    void check();

    void changed();  // the text in the field
    void show_suggestions();
    void follow_lookup();

    void build(Page page);
    void build_countries();
    void build_list(const char* title, const std::vector<std::string>& rows);
    void build_input(TextInput::Options options);
    void build_overview();
    void build_failure();

    const Texts& text() const { return texts(setup_.language()); }

    Setup& setup_;
    lv_obj_t* const root_;
    const std::vector<const Country*> countries_;
    std::optional<TextInput> input_;
    Address address_;  // as entered so far
    std::string time_zone_;
    const Country* country_;
    Page page_;
    bool correcting_ = false;  // came from the overview and returns there
    std::vector<size_t> found_countries_;
    std::vector<std::string> offered_;  // places or streets as shown, the lookup may be further
    InputProblem problem_ = InputProblem::kNone;  // to be shown with the next page
    int tapped_ = 0;  // since the last call of show()
    std::optional<Page> shown_;
    uint32_t shown_lookup_ = 0;
};

}  // namespace tonnenticker
