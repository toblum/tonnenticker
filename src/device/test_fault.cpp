#ifdef TONNENTICKER_DEV

#include "test_fault.h"

#include <Arduino.h>

#include <cstdlib>

namespace tonnenticker {

namespace {

// The compiler must not know the value.
const volatile char kFault[] = "tonnenticker-test-fault:0";

struct BeforeSetup {
    BeforeSetup() {
        if (has_fault(Fault::kCrashBeforeSetup)) std::abort();
    }
} before_setup;

}  // namespace

bool has_fault(Fault fault) { return kFault[sizeof kFault - 2] == static_cast<char>(fault); }

void fail_in_setup() {
    if (has_fault(Fault::kCrashInSetup)) std::abort();
    while (has_fault(Fault::kSleepInSetup)) delay(1000);
}

void fail_in_loop() {
    if (has_fault(Fault::kCrashInLoop) && millis() > 10000) std::abort();
    while (has_fault(Fault::kBusyInLoop) && millis() > 5000) {
    }
}

}  // namespace tonnenticker

#endif
