#pragma once

// Building blocks of the pages in the setup. A button carries a number that says what it does.

#include <lvgl.h>

#include <string>

#include "setup.h"
#include "widgets.h"

namespace tonnenticker {

constexpr int kNoAction = 0;

constexpr uint32_t kLightButton = kCard;
constexpr int kStreetTop = 150;
constexpr int kButtonTop = 170;
constexpr int kButtonHeight = 56;
constexpr int kHalfWidth = (kScreenWidth - 3 * kMargin) / 2;
constexpr int kHeaderHeight = kIconButtonSize;
constexpr int kRowHeight = 46;  // in a list, including the gap

// Covers the screen. Taps on the buttons of its pages put their action into `tapped`. The tapped
// button must not vanish during the event, so the action has to be carried out later.
lv_obj_t* create_pages(lv_obj_t* parent, int* tapped);

lv_obj_t* add_action_button(lv_obj_t* parent, const lv_area_t& area, int action, const char* text,
                            uint32_t color = kLightButton);

void add_header(lv_obj_t* root, const char* title);
void add_header_button(lv_obj_t* root, int x, const char* icon, int action);

// Scrolls. Its rows start at kMargin, one every kRowHeight.
lv_obj_t* add_list(lv_obj_t* root);
lv_obj_t* add_list_row(lv_obj_t* list, int top, int action, const char* text, int text_left,
                       int text_right = 272);

// Whether there is a finger on the screen, as far as LVGL knows. It notices later than the platform
// that the finger has left. Redrawing the same page before that would lose the tap.
bool finger_down();

void add_scenery(lv_obj_t* root);
// Headline, subject and explanation in front of the houses.
void add_message(lv_obj_t* root, const char* title, const std::string& subject,
                 const char* details);
// Below them, the right one is what the user probably wants.
void add_choice(lv_obj_t* root, int left_action, const char* left, int right_action,
                const char* right);
// Moves along the street while something takes its time.
void add_rolling_bin(lv_obj_t* root);

// Shows what the font does not know as "?".
std::string printable(const std::string& text);

}  // namespace tonnenticker
