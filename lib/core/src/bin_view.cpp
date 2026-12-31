#include "bin_view.h"

#include "images/bin_images.h"

namespace tonnenticker {

static_assert(kHugeBinSize == HUGE_BIN_SIZE && kLargeBinSize == LARGE_BIN_SIZE &&
              kSmallBinSize == SMALL_BIN_SIZE);

namespace {

struct Style {
    uint32_t color;
    bin_shape_t shape;
    bin_emblem_t emblem;
};

constexpr Style kStyles[] = {
    /*kResidual=*/{0x24282E, SHAPE_WHEELIE, EMBLEM_BAG},
    /*kResidualLessFrequent=*/{0x47536B, SHAPE_WHEELIE, EMBLEM_BAG_CLOCK},
    /*kResidualContainer=*/{0x7C5A43, SHAPE_CONTAINER, EMBLEM_BAG},
    /*kResidualContainerLessFrequent=*/{0xB08968, SHAPE_CONTAINER, EMBLEM_BAG_CLOCK},
    /*kBio=*/{0x2E9E4A, SHAPE_WHEELIE, EMBLEM_LEAF},
    /*kPaper=*/{0x1F6FD6, SHAPE_WHEELIE, EMBLEM_PAPER},
    /*kReusable=*/{0xF7C600, SHAPE_WHEELIE, EMBLEM_RECYCLE},
    /*kGlass=*/{0x12A5A0, SHAPE_IGLOO, EMBLEM_BOTTLE},
    /*kCollectionStation=*/{0x4B3FA8, SHAPE_PIN, EMBLEM_BIN},
    /*kChristmasTree=*/{0x0F5C3A, SHAPE_TREE, EMBLEM_TREE},
    /*kToxic=*/{0xE5532D, SHAPE_DRUM, EMBLEM_WARNING},
    /*kDiaper=*/{0xF08FB4, SHAPE_SACK, EMBLEM_DIAPER},
    /*kHedgeTrimming=*/{0x8DB02B, SHAPE_BRANCHES, EMBLEM_SHEARS},
    /*kFleaMarket=*/{0xA63BB5, SHAPE_STALL, EMBLEM_STALL},
    /*kUnknown=*/{0x9AA0A6, SHAPE_WHEELIE, EMBLEM_QUESTION},
};
static_assert(sizeof kStyles / sizeof kStyles[0] == kWasteTypeCount);

const Style& style_of(lv_obj_t* object) {
    return kStyles[reinterpret_cast<uintptr_t>(lv_obj_get_user_data(object))];
}

// Dark on light colours like yellow, otherwise white
lv_color_t emblem_color(lv_color_t background) {
    const int brightness = (2 * background.red + 5 * background.green + background.blue) / 8;
    return brightness > 175 ? lv_color_hex(0x24282E) : lv_color_white();
}

void draw_layer(lv_layer_t* target, const image_layer_t& layer, int x, int y, lv_color_t color) {
    lv_draw_image_dsc_t dsc;
    lv_draw_image_dsc_init(&dsc);
    dsc.src = layer.image;
    dsc.recolor = color;
    lv_area_t area;
    area.x1 = x + layer.x;
    area.y1 = y + layer.y;
    area.x2 = area.x1 + static_cast<int>(layer.image->header.w) - 1;
    area.y2 = area.y1 + static_cast<int>(layer.image->header.h) - 1;
    lv_draw_image(target, &dsc, &area);
}

void draw_bin(lv_event_t* event) {
    lv_obj_t* object = lv_event_get_target_obj(event);
    lv_layer_t* target = lv_event_get_layer(event);
    const Style& style = style_of(object);
    const int size = lv_obj_get_width(object);
    const bin_shape_images_t* shapes = size == kHugeBinSize    ? huge_bin_shapes
                                       : size == kLargeBinSize ? large_bin_shapes
                                                               : small_bin_shapes;
    const image_layer_t* emblems = size == kHugeBinSize    ? huge_bin_emblems
                                   : size == kLargeBinSize ? large_bin_emblems
                                                           : small_bin_emblems;
    const bin_shape_images_t& shape = shapes[style.shape];
    const lv_color_t color = lv_obj_get_style_bg_color(object, LV_PART_MAIN);
    lv_area_t area;
    lv_obj_get_coords(object, &area);

    const lv_color_t colors[] = {color, lv_color_black(), lv_color_white()};
    for (int i = 0; i < 3; ++i) draw_layer(target, shape.layers[i], area.x1, area.y1, colors[i]);
    if (shape.emblem_x >= 0) {
        // The pin has a white disc, so its symbol takes the colour instead.
        draw_layer(target, emblems[style.emblem], area.x1 + shape.emblem_x, area.y1 + shape.emblem_y,
                   style.shape == SHAPE_PIN ? color : emblem_color(color));
    }
}

void draw_badge_emblem(lv_event_t* event) {
    lv_obj_t* object = lv_event_get_target_obj(event);
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    constexpr int kMargin = (kBadgeSize - SMALL_EMBLEM_SIZE) / 2;
    draw_layer(lv_event_get_layer(event), small_bin_emblems[style_of(object).emblem],
               area.x1 + kMargin, area.y1 + kMargin,
               emblem_color(lv_obj_get_style_bg_color(object, LV_PART_MAIN)));
}

lv_obj_t* create(lv_obj_t* parent, WasteType type, int size, lv_event_cb_t draw) {
    lv_obj_t* object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_set_clickable(object, false);
    lv_obj_set_size(object, size, size);
    lv_obj_set_style_bg_color(object, default_color(type), 0);
    lv_obj_set_user_data(object, reinterpret_cast<void*>(static_cast<uintptr_t>(type)));
    lv_obj_add_event_cb(object, draw, LV_EVENT_DRAW_MAIN, nullptr);
    return object;
}

}  // namespace

lv_color_t default_color(WasteType type) {
    return lv_color_hex(kStyles[static_cast<int>(type)].color);
}

lv_obj_t* create_bin(lv_obj_t* parent, WasteType type, int size) {
    return create(parent, type, size, draw_bin);
}

lv_obj_t* create_badge(lv_obj_t* parent, WasteType type) {
    lv_obj_t* badge = create(parent, type, kBadgeSize, draw_badge_emblem);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(badge, 4, 0);
    return badge;
}

}  // namespace tonnenticker
