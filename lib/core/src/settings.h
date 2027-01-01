#pragma once

#include <array>
#include <cstdint>

#include "platform.h"
#include "schedule.h"

namespace tonnenticker {

using BinColors = std::array<uint32_t, kWasteTypeCount>;  // 0xRRGGBB, by WasteType

constexpr int kLeastBrightness = 10;  // percent, so that the way back can be read

constexpr BinColors kDefaultBinColors{
    0x24282E,  // kResidual
    0x47536B,  // kResidualLessFrequent
    0x7C5A43,  // kResidualContainer
    0xB08968,  // kResidualContainerLessFrequent
    0x2E9E4A,  // kBio
    0x1F6FD6,  // kPaper
    0xF7C600,  // kReusable
    0x12A5A0,  // kGlass
    0x4B3FA8,  // kCollectionStation
    0x0F5C3A,  // kChristmasTree
    0xE5532D,  // kToxic
    0xF08FB4,  // kDiaper
    0x8DB02B,  // kHedgeTrimming
    0xA63BB5,  // kFleaMarket
    0x9AA0A6,  // kUnknown
};

struct Settings {
    // The reminder window, in minutes since midnight, local time
    int reminder_start = 15 * 60;  // on the day before the collection
    int reminder_end = 12 * 60;    // on the day of the collection

    int led_brightness = 100;  // percent

    // Of the display. The switches are 0 or 1.
    int auto_brightness = 1;  // follows the light in the room
    int brightness = 80;      // percent, otherwise
    int rotated = 0;          // by 180 degrees

    // Display and LED are dark between these times, in minutes since midnight, local time.
    int night_mode = 0;
    int night_start = 22 * 60;
    int night_end = 6 * 60;

    BinColors bin_colors = kDefaultBinColors;
    uint32_t hidden_types = 0;  // one bit for each WasteType

    bool hides(WasteType type) const { return hidden_types >> static_cast<int>(type) & 1; }
};

// Stored under "settings", one line for each value: its name, for a type also the number of the
// WasteType, and the value. Colours are only there if they differ from the default. What is missing,
// damaged or unknown is left out, so older and newer versions understand each other.
Settings load_settings(Platform& platform);
bool save_settings(Platform& platform, const Settings& settings);

}  // namespace tonnenticker
