#include "settings.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <string>
#include <string_view>

namespace tonnenticker {

namespace {

constexpr struct {
    std::string_view name;
    int Settings::*value;
    int most;
    int least = 0;
} kNumbers[] = {
    {"reminder_start", &Settings::reminder_start, 24 * 60},
    {"reminder_end", &Settings::reminder_end, 24 * 60},
    {"led_brightness", &Settings::led_brightness, 100},
    {"auto_brightness", &Settings::auto_brightness, 1},
    {"brightness", &Settings::brightness, 100, kLeastBrightness},
    {"rotated", &Settings::rotated, 1},
    {"night_mode", &Settings::night_mode, 1},
    {"night_start", &Settings::night_start, 24 * 60 - 1},
    {"night_end", &Settings::night_end, 24 * 60 - 1},
};

// Takes a number and the space after it, if any, off the front. -1 if there is none.
int take_number(std::string_view& text, int base = 10) {
    int number = -1;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), number, base);
    if (result.ec != std::errc() || number < 0) return -1;
    text.remove_prefix(result.ptr - text.data());
    if (!text.empty() && text[0] == ' ') text.remove_prefix(1);
    return number;
}

void read_line(Settings& settings, std::string_view line) {
    const size_t space = line.find(' ');
    if (space == std::string_view::npos) return;
    const std::string_view name = line.substr(0, space);
    line.remove_prefix(space + 1);
    for (const auto& number : kNumbers) {
        if (name != number.name) continue;
        const int value = take_number(line);
        if (value >= number.least && value <= number.most) settings.*number.value = value;
    }
    if (name != "color" && name != "hidden") return;
    const int type = take_number(line);
    if (type < 0 || type >= kWasteTypeCount) return;
    if (name == "hidden") {
        settings.hidden_types |= 1u << type;
    } else if (const int color = take_number(line, 16); color >= 0 && color <= 0xFFFFFF) {
        settings.bin_colors[type] = color;
    }
}

}  // namespace

Settings load_settings(Platform& platform) {
    std::string text;
    platform.load("settings", [&](std::string_view piece) { text += piece; });
    Settings settings;
    for (std::string_view rest = text; !rest.empty();) {
        const size_t end = std::min(rest.find('\n'), rest.size());
        read_line(settings, rest.substr(0, end));
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    return settings;
}

bool save_settings(Platform& platform, const Settings& settings) {
    std::string text;
    for (const auto& number : kNumbers) {
        text += std::string(number.name) + " " + std::to_string(settings.*number.value) + "\n";
    }
    for (int type = 0; type < kWasteTypeCount; ++type) {
        if (settings.hidden_types >> type & 1) text += "hidden " + std::to_string(type) + "\n";
        if (settings.bin_colors[type] == kDefaultBinColors[type]) continue;
        char line[24];
        std::snprintf(line, sizeof line, "color %d %06lx\n", type,
                      static_cast<unsigned long>(settings.bin_colors[type]));
        text += line;
    }
    return platform.save("settings", text);
}

}  // namespace tonnenticker
