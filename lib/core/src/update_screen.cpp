#include "update_screen.h"

#include <string>

#include "setup_pages.h"

namespace tonnenticker {

namespace {

constexpr int kBarWidth = kScreenWidth - 2 * kMargin;

}  // namespace

UpdateScreen::UpdateScreen(lv_obj_t* parent, const FirmwareUpdate& update, const Texts& text)
    : update_(update), text_(text), root_(create_pages(parent, &tapped_)) {
    show();
}

UpdateScreen::~UpdateScreen() { lv_obj_delete(root_); }

void UpdateScreen::show() {
    const Step step = update_.installed()         ? Step::kRestarting
                      : update_.version().empty() ? Step::kReceiving
                                                  : Step::kVersionKnown;
    if (step_ != step) {
        step_ = step;
        build();
    }
    if (percent_ == update_.percent()) return;
    percent_ = update_.percent();
    lv_obj_set_width(bar_, kBarWidth * percent_ / 100);
}

void UpdateScreen::build() {
    lv_obj_clean(root_);
    const std::string& version = update_.version();
    add_message(root_, update_.installed() ? text_.restarting : text_.update_title,
                version.empty() ? "" : text_.version + (" " + version), text_.keep_plugged_in);
    const lv_area_t box = area(kMargin, kButtonTop, kBarWidth, kButtonHeight);
    lv_obj_t* frame = add_box(root_, box, kLightButton, 8);
    bar_ = add_box(frame, area(0, 0, 1, kButtonHeight), kDoneGreen, 8);
    percent_ = -1;
}

}  // namespace tonnenticker
