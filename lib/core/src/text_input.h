#pragma once

#include <lvgl.h>

#include <functional>
#include <string>
#include <vector>

#include "keyboard.h"
#include "texts.h"

namespace tonnenticker {

// A full screen for entering one line of text: a field at the top, the keyboard below. If wanted,
// there are suggestions in between.
class TextInput {
public:
    struct Options {
        std::string caption;  // what to enter
        std::string text;     // to start with
        const char* confirm;  // on the key that finishes the input
        bool secret = false;  // hidden until the user wants to see it
        Keyboard::Layout layout = Keyboard::Layout::kText;  // kName only counts without a text
        bool suggestions = false;
        uint32_t max_length = 100;
    };
    // None of them may delete the input.
    struct Actions {
        std::function<void()> confirm;
        std::function<void()> back;
        std::function<void()> change = [] {};
        std::function<void(int index)> suggestion = [](int) {};  // kMore for all others
    };
    static constexpr int kMore = -1;

    // `parent` deletes the objects. This must outlive them.
    TextInput(lv_obj_t* parent, const Options& options, Language language,
              const Actions& actions);
    TextInput(const TextInput&) = delete;
    TextInput& operator=(const TextInput&) = delete;

    std::string text() const { return lv_textarea_get_text(field_); }

    // Replaces the caption until the text changes.
    void show_problem(const char* problem);

    // As many as there is room for, and the number of the others.
    void show_suggestions(const std::vector<std::string>& suggestions);
    // Instead of suggestions
    void show_hint(const char* hint);

private:
    void changed();
    void reset_caption();
    void toggle_secret();

    const std::string caption_text_;
    const Actions actions_;
    lv_obj_t* caption_;
    lv_obj_t* field_;
    lv_obj_t* eye_ = nullptr;
    lv_obj_t* suggestions_ = nullptr;
    Keyboard keyboard_;
};

}  // namespace tonnenticker
