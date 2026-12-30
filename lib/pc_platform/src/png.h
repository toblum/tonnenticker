#pragma once

#include <cstdint>
#include <string>

namespace tonnenticker {

// Encodes RGB565 pixels as an uncompressed PNG, which needs no library.
std::string encode_png(const uint16_t* pixels, int width, int height);

}  // namespace tonnenticker
