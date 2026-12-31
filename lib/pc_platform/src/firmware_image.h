#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace tonnenticker {

std::array<uint8_t, 32> sha256(std::string_view data);

// The same checks that ESP-IDF runs on an image for the ESP32 in the flash (esp_image_verify): segments,
// checksum and the hash at the end. Also false if anything follows it.
bool is_whole_image(std::string_view image);

// The version in the description of the app
std::string version_of(std::string_view image);

}  // namespace tonnenticker
