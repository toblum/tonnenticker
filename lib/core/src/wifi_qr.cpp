#include "wifi_qr.h"

#include <src/libs/qrcode/qrcodegen.h>

#include <algorithm>
#include <array>
#include <string_view>

#include "widgets.h"

namespace tonnenticker {

namespace {

constexpr int kLargestVersion = 4;  // 33 modules wide
constexpr int kBorder = 4;          // modules
constexpr uint32_t kLight = 0xFFFFFF;

using Code = std::array<uint8_t, qrcodegen_BUFFER_LEN_FOR_VERSION(kLargestVersion)>;

// Drawn directly from the code. The widget of LVGL would keep a picture of it in memory.
void draw(lv_event_t* event) {
    lv_obj_t* object = lv_event_get_target_obj(event);
    const uint8_t* code = static_cast<Code*>(lv_event_get_user_data(event))->data();
    const int modules = qrcodegen_getSize(code);
    const int scale = lv_obj_get_width(object) / (modules + 2 * kBorder);
    lv_area_t box;
    lv_obj_get_coords(object, &box);
    lv_draw_rect_dsc_t dark;
    lv_draw_rect_dsc_init(&dark);
    dark.bg_color = lv_color_black();
    for (int y = 0; y < modules; ++y) {
        for (int x = 0; x < modules; ++x) {
            const int start = x;
            while (x < modules && qrcodegen_getModule(code, x, y)) ++x;
            if (x == start) continue;
            const lv_area_t run =
                area(box.x1 + (kBorder + start) * scale, box.y1 + (kBorder + y) * scale,
                     (x - start) * scale, scale);
            lv_draw_rect(lv_event_get_layer(event), &dark, &run);
        }
    }
}

}  // namespace

std::string wifi_qr_text(const std::string& ssid, const std::string& password) {
    const auto escape = [](const std::string& text) {
        std::string escaped;
        for (const char c : text) {
            if (std::string_view("\\;,:\"").find(c) != std::string_view::npos) escaped += '\\';
            escaped += c;
        }
        return escaped;
    };
    return "WIFI:T:WPA;S:" + escape(ssid) + ";P:" + escape(password) + ";;";
}

void add_qr_code(lv_obj_t* parent, int x, int y, int size, const std::string& text) {
    Code work{};
    if (text.size() > work.size()) return;
    std::copy(text.begin(), text.end(), work.begin());
    auto* const code = new Code;
    if (!qrcodegen_encodeBinary(work.data(), text.size(), code->data(), qrcodegen_Ecc_LOW, 1,
                                kLargestVersion, qrcodegen_Mask_AUTO, true)) {
        delete code;  // too long
        return;
    }
    const int modules = qrcodegen_getSize(code->data()) + 2 * kBorder;
    const int width = size / modules * modules;
    lv_obj_t* object = add_box(parent, area(x, y, width, width), kLight);
    lv_obj_add_event_cb(object, draw, LV_EVENT_DRAW_MAIN_END, code);
    lv_obj_add_event_cb(
        object, [](lv_event_t* event) { delete static_cast<Code*>(lv_event_get_user_data(event)); },
        LV_EVENT_DELETE, code);
}

}  // namespace tonnenticker
