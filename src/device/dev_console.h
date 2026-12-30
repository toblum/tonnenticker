#pragma once

#ifdef TONNENTICKER_DEV

#include <string>

#include "device_platform.h"

namespace tonnenticker {

// Screenshots, simulated touches and hardware checks over USB, developer version only.
// See docs/adr/0003-testfunktionen-nur-in-entwicklerversion.md; scripts/board.py is the other end.
//
// Request:  @<id> <crc32> <command>\n
// Answer:   @<id> <crc32> ok|error [<data>]\n
// The checksum covers "<id> " and everything after the checksum. A damaged request gets no
// answer and the host repeats it, so repeating any command must be harmless. All other output is
// plain log text. Requests are never logged because later ones may carry credentials.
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

    DevicePlatform& platform_;
    std::string line_;
};

}  // namespace tonnenticker

#endif
