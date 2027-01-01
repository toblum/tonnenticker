#include "settings.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <string>
#include <string_view>

namespace tonnenticker {

namespace {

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
    for (const auto& number : kNumberSettings) {
        if (name != number.name) continue;
        set_number(settings, number, take_number(line));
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

bool set_number(Settings& settings, const NumberSetting& number, int value) {
    if (value < number.least || value > number.most) return false;
    settings.*number.value = value;
    return true;
}

Settings load_settings(Platform& platform) {
    const std::string text = load_text(platform, "settings");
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
    for (const auto& number : kNumberSettings) {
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
