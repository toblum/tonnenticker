#pragma once

#include <lvgl.h>

#include <optional>
#include <string>
#include <vector>

namespace tonnenticker {

// Many buttons with texts, drawn by a single object. As objects of their own, 40 buttons would
// need 25 KB, more than there is during a request.
struct Tiles {
    std::vector<std::string> texts;
    int first_action;  // of the first text, the others follow. See create_pages().
    int columns = 1;   // centred if there are several
    size_t before_gap = 0;  // that many stand apart from the rest
};

void add_tiles(lv_obj_t* list, Tiles tiles);

// For tests: what the tiles on the screen say, null if there are none, and where to tap.
const std::vector<std::string>* shown_tiles();
std::optional<lv_point_t> find_tile(const std::string& text);

}  // namespace tonnenticker
