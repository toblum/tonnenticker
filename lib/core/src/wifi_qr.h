#pragma once

#include <lvgl.h>

#include <string>

namespace tonnenticker {

// What a phone has to read to join a WPA network.
std::string wifi_qr_text(const std::string& ssid, const std::string& password);

// Shows up to about 60 bytes as a QR code with the light border it needs. `size` is the largest
// width and height in pixels.
void add_qr_code(lv_obj_t* parent, int x, int y, int size, const std::string& text);

}  // namespace tonnenticker
