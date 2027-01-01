#include "locate.h"

#include "keyboard.h"
#include "tiles.h"

namespace tonnenticker {

namespace {

std::optional<lv_point_t> locate_in(lv_obj_t* object, const std::string& text) {
    if (lv_obj_is_hidden(object)) return std::nullopt;
    if (lv_obj_check_type(object, &lv_label_class) && text == lv_label_get_text(object)) {
        lv_area_t area;
        lv_obj_get_coords(object, &area);
        return lv_point_t{(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        if (const std::optional<lv_point_t> found = locate_in(lv_obj_get_child(object, i), text)) {
            return found;
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<lv_point_t> locate(const std::string& text) {
    if (const std::optional<lv_point_t> key = Keyboard::find_key(text)) return key;
    if (const std::optional<lv_point_t> tile = find_tile(text)) return tile;
    return locate_in(lv_screen_active(), text);
}

}  // namespace tonnenticker
