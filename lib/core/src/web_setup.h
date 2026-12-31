#pragma once

#include <string>

#include "platform.h"
#include "setup.h"

namespace tonnenticker {

// The setup as a web page: the page itself and the requests it makes. Shows the same state and uses
// the same checks as the display.
//
//   GET  /           the page, see web/setup.html
//   GET  /state      what the setup is doing, for the page to follow
//   GET  /texts, /countries, /places, /streets
//   POST /language   {"language":"en"}
//   POST /scan, /connect, /keep-wifi, /change-wifi
//   POST /places, /streets, /address
//   POST /save-anyway   {"attempt":"3"}, the one whose address is to be saved
//   POST /finished      the page has shown the end
//
// Every POST takes a flat JSON object with strings. All but the suggestions answer with the state,
// together with a "problem" if an entry was refused, or "accepted" if an address is being checked.
// Suggestions name the "query" they belong to, because another phone may have asked since.
// The state names the "session" the page belongs to and the latest "attempt". What does not fit to the current step, for
// example from an old page, changes nothing.
class WebSetup {
public:
    explicit WebSetup(Setup& setup, Platform& platform) : setup_(setup), platform_(platform) {}

    // Call whenever the hotspot opens. The page sends nothing personal before it has seen the same
    // random session again: another device or server at this address cannot know it.
    void start_session();

    // `host` is the only name this device answers to. Requests that a page from elsewhere has
    // caused are refused, also if its name suddenly leads here (DNS rebinding).
    WebResponse answer(const WebRequest& request, const std::string& host);

private:
    struct Entries;

    WebResponse get(const std::string& target);
    WebResponse post(const std::string& target, const Entries& entries);
    std::string connect(const Entries& entries);
    std::string check_address(const Entries& entries);
    std::string state(const std::string& problem = "", bool accepted = false) const;
    std::string networks() const;
    std::string failure() const;
    std::string countries() const;
    std::string places() const;
    std::string streets() const;
    const Texts& text() const { return texts(setup_.language()); }

    Setup& setup_;
    Platform& platform_;
    std::string session_;
};

}  // namespace tonnenticker
