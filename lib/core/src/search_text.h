#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace tonnenticker {

// Simplifies a name so that different spellings become the same: small letters without accents,
// ß as ss, spaces instead of other separators, and any form of "Straße" as "str".
std::string fold(std::string_view text);

// Positions of the names in which a word starts with `beginning`, which must be folded. Those that
// start with it themselves come first.
std::vector<size_t> find_matches(const std::vector<std::string>& names,
                                 const std::string& beginning);

// Whether every character is whole.
bool is_utf8(std::string_view text);

// The number of characters in UTF-8, not of bytes.
size_t count_characters(std::string_view text);

// Without spaces at both ends.
std::string trim(const std::string& text);

}  // namespace tonnenticker
