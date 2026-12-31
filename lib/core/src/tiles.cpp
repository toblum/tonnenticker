#include "tiles.h"

#include <algorithm>
#include <utility>

#include "setup_pages.h"

namespace tonnenticker {

namespace {

constexpr int kNoTile = -1;
constexpr int kGap = 12;
constexpr int kWidth = kScreenWidth - 3 * kMargin;  // leaves room for the scroll bar
constexpr int kTileHeight = kRowHeight - kMargin;

struct Shown {
    Tiles tiles;
    lv_obj_t* object;
    int pressed = kNoTile;
};
Shown* shown = nullptr;

lv_area_t tile_area(const Shown& self, int index) {
    const int columns = self.tiles.columns;
    const int width = (kWidth - (columns - 1) * kMargin) / columns;
    const bool apart = static_cast<size_t>(index) >= self.tiles.before_gap;
    lv_area_t result =
        area(index % columns * (width + kMargin),
             index / columns * kRowHeight + (self.tiles.before_gap && apart ? kGap : 0), width,
             kTileHeight);
    lv_area_t origin;
    lv_obj_get_coords(self.object, &origin);
    lv_area_move(&result, origin.x1, origin.y1);
    return result;
}

int count(const Shown& self) { return static_cast<int>(self.tiles.texts.size()); }

int tile_at_finger(const Shown& self) {
    lv_point_t point;
    lv_indev_get_point(lv_indev_active(), &point);
    for (int i = 0; i < count(self); ++i) {
        const lv_area_t tile = tile_area(self, i);
        if (point.x >= tile.x1 && point.x <= tile.x2 && point.y >= tile.y1 && point.y <= tile.y2) {
            return i;
        }
    }
    return kNoTile;
}

void press(Shown& self, int index) {
    for (const int changed : {self.pressed, index}) {
        if (changed == kNoTile) continue;
        const lv_area_t tile = tile_area(self, changed);
        lv_obj_invalidate_area(self.object, &tile);
    }
    self.pressed = index;
}

void draw(const Shown& self, lv_layer_t* layer) {
    for (int i = 0; i < count(self); ++i) {
        lv_area_t box = tile_area(self, i);
        if (box.y1 > layer->_clip_area.y2 || box.y2 < layer->_clip_area.y1) continue;
        lv_draw_rect_dsc_t rect;
        lv_draw_rect_dsc_init(&rect);
        rect.bg_color = lv_color_hex(i == self.pressed ? kSoftOnStreet : kLightButton);
        rect.radius = 8;
        lv_draw_rect(layer, &rect, &box);

        const bool centred = self.tiles.columns > 1;
        const std::string& text = self.tiles.texts[i];
        box.x1 += centred ? 4 : 12;
        box.x2 -= 4;
        const int width = lv_area_get_width(&box);
        const lv_font_t* font =
            centred ? best_font(text, {&font_condensed_22, &font_condensed_17}, width, 30)
                    : best_font(text, {&font_condensed_17}, width, kTileHeight);
        if (!font) font = &font_condensed_14;
        lv_draw_label_dsc_t label;
        lv_draw_label_dsc_init(&label);
        label.text = text.c_str();
        label.text_local = true;
        label.font = font;
        label.color = lv_color_hex(kInk);
        label.align = centred ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT;
        lv_point_t size;
        lv_text_get_size(&size, text.c_str(), font, 0, 0, width, LV_TEXT_FLAG_NONE);
        box.y1 += (kTileHeight - size.y) / 2;
        lv_draw_label(layer, &label, &box);
    }
}

void handle(lv_event_t* event) {
    Shown& self = *static_cast<Shown*>(lv_event_get_user_data(event));
    switch (lv_event_get_code(event)) {
        case LV_EVENT_PRESSED: press(self, tile_at_finger(self)); break;
        case LV_EVENT_PRESS_LOST:
        case LV_EVENT_RELEASED: press(self, kNoTile); break;
        case LV_EVENT_CLICKED: {
            // The page reads it when the event arrives there.
            const int index = tile_at_finger(self);
            const intptr_t action = index == kNoTile ? kNoAction : self.tiles.first_action + index;
            lv_obj_set_user_data(self.object, reinterpret_cast<void*>(action));
            break;
        }
        case LV_EVENT_DRAW_MAIN_END: draw(self, lv_event_get_layer(event)); break;
        case LV_EVENT_DELETE:
            if (shown == &self) shown = nullptr;
            delete &self;
            break;
        default: break;
    }
}

}  // namespace

void add_tiles(lv_obj_t* list, Tiles tiles) {
    const int rows = (static_cast<int>(tiles.texts.size()) + tiles.columns - 1) / tiles.columns;
    const int height = rows * kRowHeight - kMargin + (tiles.before_gap ? kGap : 0);
    auto* self = new Shown{std::move(tiles), add_box(list, area(kMargin, kMargin, kWidth, height),
                                                     kStreet)};
    shown = self;
    lv_obj_set_clickable(self->object, true);
    lv_obj_set_event_bubble(self->object, true);
    lv_obj_add_event_cb(self->object, handle, LV_EVENT_ALL, self);
}

const std::vector<std::string>* shown_tiles() { return shown ? &shown->tiles.texts : nullptr; }

std::optional<lv_point_t> find_tile(const std::string& text) {
    if (!shown) return std::nullopt;
    const std::vector<std::string>& texts = shown->tiles.texts;
    const auto found = std::find(texts.begin(), texts.end(), text);
    if (found == texts.end()) return std::nullopt;
    const lv_area_t tile = tile_area(*shown, static_cast<int>(found - texts.begin()));
    return lv_point_t{(tile.x1 + tile.x2) / 2, (tile.y1 + tile.y2) / 2};
}

}  // namespace tonnenticker
