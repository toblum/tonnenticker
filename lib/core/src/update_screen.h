#pragma once

#include <lvgl.h>

#include <optional>

#include "firmware_update.h"
#include "texts.h"

namespace tonnenticker {

// Covers everything while a new firmware arrives, so that nobody starts anything else.
class UpdateScreen {
public:
    UpdateScreen(lv_obj_t* parent, const FirmwareUpdate& update, const Texts& text);
    ~UpdateScreen();
    UpdateScreen(const UpdateScreen&) = delete;
    UpdateScreen& operator=(const UpdateScreen&) = delete;

    // Call continuously.
    void show();

private:
    enum class Step { kReceiving, kVersionKnown, kRestarting };

    void build();

    const FirmwareUpdate& update_;
    const Texts& text_;
    int tapped_ = 0;  // there is nothing to tap
    lv_obj_t* const root_;
    lv_obj_t* bar_ = nullptr;
    std::optional<Step> step_;  // what the page says
    int percent_ = -1;          // shown
};

}  // namespace tonnenticker
