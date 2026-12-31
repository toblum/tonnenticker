#include <Arduino.h>

#include <memory>

#include "app.h"
#include "dev_console.h"
#include "device_platform.h"
#include "memory_probe.h"
#include "test_fault.h"

namespace {

tonnenticker::DevicePlatform platform;
std::unique_ptr<tonnenticker::App> app;

#ifdef TONNENTICKER_DEV
tonnenticker::DevConsole console(platform);

void report_memory() {
    static uint32_t last_ms = 0;
    if (last_ms != 0 && millis() - last_ms < 10000) return;
    last_ms = millis();
    Serial.printf("Memory: %u free, %u largest block\n", tonnenticker::free_memory(),
                  tonnenticker::largest_free_block());
}
#endif

}  // namespace

void setup() {
    Serial.begin(115200);
#ifdef TONNENTICKER_DEV
    tonnenticker::fail_in_setup();
#endif
    platform.begin();
    app = std::make_unique<tonnenticker::App>(platform);
}

void loop() {
    platform.wifi().update();
    app->update();
#ifdef TONNENTICKER_DEV
    tonnenticker::fail_in_loop();
    console.update();
    report_memory();
#endif
    delay(5);
}
