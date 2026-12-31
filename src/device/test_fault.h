#pragma once

#ifdef TONNENTICKER_DEV

namespace tonnenticker {

// Lets the firmware fail in a certain way, to see how the board gets out of it. Off in every build:
// test/update_test.py changes one byte in a copy of the image, see kFault.
enum class Fault : char {
    kNone = '0',
    kCrashBeforeSetup = '1',
    kCrashInSetup = '2',
    kSleepInSetup = '3',  // for ever
    kBusyInLoop = '4',    // for ever, after 5 seconds
    kCrashInLoop = '5',   // after 10 seconds
    kNoWebServer = '6',
};

bool has_fault(Fault fault);

// Call at these places.
void fail_in_setup();
void fail_in_loop();

}  // namespace tonnenticker

#endif
