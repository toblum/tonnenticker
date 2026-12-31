#include "search_text.h"

#include <algorithm>
#include <cstdint>

namespace tonnenticker {

namespace {

constexpr std::string_view kStreetWord = "strasse";
constexpr std::string_view kStreet = "str";

}  // namespace

std::string fold(std::string_view text) {
    // U+00E0 to U+00FE
    constexpr char kWithoutAccent[] = "aaaaaaaceeeeiiiidnooooo ouuuuyt";
    std::string result;
    for (size_t i = 0; i < text.size(); ++i) {
        const auto byte = static_cast<uint8_t>(text[i]);
        const bool followed = i + 1 < text.size() && (text[i + 1] & 0xC0) == 0x80;
        if (byte == 0xC3 && followed) {
            const auto letter = static_cast<uint8_t>(text[++i]) - 0x80 + 0xC0;
            if (letter == 0xDF) {
                result += "ss";
            } else {
                const int small = letter | 0x20;
                result += small == 0xFF ? 'y' : kWithoutAccent[small - 0xE0];
            }
        } else if (byte >= 'A' && byte <= 'Z') {
            result += static_cast<char>(byte + 'a' - 'A');
        } else if (byte == 0xC3) {
            // damaged, half a character is missing
        } else if (byte >= 0x80 || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')) {
            result += text[i];
        } else if (!result.empty() && result.back() != ' ') {
            result += ' ';
        }
    }
    while (!result.empty() && result.back() == ' ') result.pop_back();

    // Also while the word is still being typed
    for (size_t start = result.find(kStreet); start != std::string::npos;
         start = result.find(kStreet, start + 1)) {
        size_t length = kStreet.size();
        while (length < kStreetWord.size() && start + length < result.size() &&
               result[start + length] == kStreetWord[length]) {
            ++length;
        }
        const size_t end = start + length;
        if (end == result.size() || (result[end] == ' ' && length == kStreetWord.size())) {
            result.erase(start + kStreet.size(), length - kStreet.size());
        }
    }
    return result;
}

std::vector<size_t> find_matches(const std::vector<std::string>& names,
                                 const std::string& beginning) {
    std::vector<size_t> first, later;
    for (size_t i = 0; i < names.size(); ++i) {
        const std::string name = fold(names[i]);
        if (name.compare(0, beginning.size(), beginning) == 0) {
            first.push_back(i);
        } else if (name.find(" " + beginning) != std::string::npos) {
            later.push_back(i);
        }
    }
    first.insert(first.end(), later.begin(), later.end());
    return first;
}

bool is_utf8(std::string_view text) {
    for (size_t i = 0; i < text.size();) {
        const auto lead = static_cast<uint8_t>(text[i++]);
        const int more = lead < 0x80                   ? 0
                         : lead >= 0xC2 && lead < 0xE0 ? 1
                         : lead >= 0xE0 && lead < 0xF0 ? 2
                         : lead >= 0xF0 && lead < 0xF5 ? 3
                                                       : -1;
        if (more < 0) return false;
        // The second byte tells overlong forms, surrogates and values beyond U+10FFFF.
        uint8_t low = lead == 0xE0 ? 0xA0 : lead == 0xF0 ? 0x90 : 0x80;
        uint8_t high = lead == 0xED ? 0x9F : lead == 0xF4 ? 0x8F : 0xBF;
        for (int k = 0; k < more; ++k, ++i) {
            if (i == text.size()) return false;
            const auto next = static_cast<uint8_t>(text[i]);
            if (next < low || next > high) return false;
            low = 0x80;
            high = 0xBF;
        }
    }
    return true;
}

size_t count_characters(std::string_view text) {
    return std::count_if(text.begin(), text.end(), [](char c) { return (c & 0xC0) != 0x80; });
}

std::string trim(const std::string& text) {
    const size_t start = text.find_first_not_of(' ');
    if (start == std::string::npos) return "";
    return text.substr(start, text.find_last_not_of(' ') - start + 1);
}

}  // namespace tonnenticker
