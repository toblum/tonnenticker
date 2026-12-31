#pragma once

#include <lvgl.h>

#include <functional>
#include <string>

#include "keyboard.h"
#include "texts.h"

namespace tonnenticker {

// A full screen for entering one line of text: a field at the top, the keyboard below.
class TextInput {
public:
    struct Options {
        std::string caption;  // what to enter
        std::string text;     // to start with
        const char* confirm;  // on the key that finishes the input
        bool secret = false;  // hidden until the user wants to see it
    };
    struct Actions {
        std::function<void()> confirm;
        std::function<void()> back;
    };

    // `parent` deletes the objects. This must outlive them.
    TextInput(lv_obj_t* parent, const Options& options, Language language, Actions actions);
    TextInput(const TextInput&) = delete;
    TextInput& operator=(const TextInput&) = delete;

    std::string text() const { return lv_textarea_get_text(field_); }

    // Replaces the caption until the text changes.
    void show_problem(const char* problem);

private:
    void changed();
    void toggle_secret();

    const std::string caption_text_;
    const Actions actions_;
    lv_obj_t* caption_;
    lv_obj_t* field_;
    lv_obj_t* eye_ = nullptr;
    Keyboard keyboard_;
};

}  // namespace tonnenticker
