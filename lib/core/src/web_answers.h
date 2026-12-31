#pragma once

// What both web pages of the device have in common: the one of the setup and the one at home.

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "location.h"
#include "platform.h"
#include "setup.h"
#include "setup_info.h"
#include "texts.h"

namespace tonnenticker {

// {"name":value,...}
class JsonObject {
public:
    JsonObject& add(const char* name, const std::string& json);
    JsonObject& add(const char* name, bool value) {
        return add(name, std::string(value ? "true" : "false"));
    }
    JsonObject& add_text(const char* name, std::string_view text);
    std::string finish() const { return text_ + "}"; }

private:
    std::string text_ = {};
};

// What a page sends: a flat JSON object with strings.
struct WebEntries {
    std::map<std::string, std::string> values = {};

    // Nothing if the text is something else.
    static std::optional<WebEntries> read(const std::string& text);

    // Empty if it is missing.
    std::string operator[](const char* name) const;
};

// `host` is the only name the device answers to. False if a page from elsewhere has caused the
// request, also if its own name suddenly leads here (DNS rebinding).
bool comes_from_own_page(const WebRequest& request, const std::string& host);

WebResponse web_page(std::string_view packed);
WebResponse json(std::string body);

using WebText = std::pair<const char*, const char* Texts::*>;

// All texts of a page by name.
template <size_t kCount>
WebResponse web_texts(const WebText (&names)[kCount], const Texts& text) {
    JsonObject all;
    for (const auto& [name, member] : names) all.add_text(name, text.*member);
    return json(all.finish());
}

// Why something has failed, and whether the page may offer to save it all the same.
std::string web_failure(const Explanation& explanation, bool can_save_anyway = false);
std::string web_failure(const Setup::AddressFailure& failure, const Texts& text);

// The form for the address with its suggestions.
class WebAddress {
public:
    explicit WebAddress(Setup& setup) : setup_(setup) {}

    // GET /countries, /places, /streets
    WebResponse get(const std::string& target) const;
    // POST /places, /streets: starts a search if that is `possible` now. The answers name the "query"
    // they belong to, because somebody else may have asked since.
    WebResponse look_up(const std::string& target, const WebEntries& entries, bool possible);

    // Starts to check the address in the form. Returns the problem if an entry is refused.
    std::string check(const WebEntries& entries);
    // As the form shows it.
    std::string entries(const Location& location) const;

private:
    std::string countries() const;
    std::string places() const;
    std::string streets() const;
    const Texts& text() const { return texts(setup_.language()); }

    Setup& setup_;
};

}  // namespace tonnenticker
