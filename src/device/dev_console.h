#pragma once

#ifdef TONNENTICKER_DEV

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "binable.h"
#include "device_platform.h"
#include "main_screen.h"

namespace tonnenticker {

// Screenshots, simulated touches, credentials and measurements over USB, developer version only.
// See docs/adr/0003-testfunktionen-nur-in-entwicklerversion.md; scripts/board.py is the other end.
//
// Request:  @<id> <crc32> <command>\n
// Answer:   @<id> <crc32> ok|error [<data>]\n
// The checksum covers "<id> " and everything after the checksum. A damaged request gets no
// answer and the host repeats it, so repeating any command must be harmless. All other output is
// plain log text or belongs to Improv, see improv.h. Requests are never logged because some carry credentials.
class DevConsole {
public:
    explicit DevConsole(DevicePlatform& platform) : platform_(platform) {}

    // Call continuously. Blocks the app while an answer is being sent.
    void update();

private:
    void handle(const std::string& line);
    std::string execute(const std::string& command);
    std::string info();
    std::string pixels(int first_row, int rows);
    std::string screen_checksum();
    void draw_test_pattern();
    std::string set_wifi(const std::string& arguments);
    std::string trust(const std::string& arguments);
    std::string fetch(const std::string& arguments);
    void continue_fetch();
    std::string show_dates(std::time_t utc_time);

    DevicePlatform& platform_;
    std::string line_;

    // The latest request and what came back
    struct Fetch {
        int id = -1;
        uint32_t started_ms = 0;
        size_t bytes = 0;
        uint32_t crc = 0;
        std::string result = "none";
        std::unique_ptr<Binable> provider;
        std::optional<Schedule> schedule;  // if the response was understood
    };
    Fetch fetch_;
    std::optional<MainScreen> main_screen_;
    uint32_t last_update_ms_ = 0;
    uint32_t longest_pause_ms_ = 0;  // of the app since the latest request or info
    std::vector<uint8_t> test_roots_;  // in use, so they must not move
    std::vector<uint8_t> uploaded_roots_;
};

}  // namespace tonnenticker

#endif
