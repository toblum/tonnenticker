#include <Arduino.h>

#include <memory>

#include "app.h"
#include "dev_console.h"
#include "device_platform.h"

namespace {

tonnenticker::DevicePlatform platform;
std::unique_ptr<tonnenticker::App> app;

#ifdef TONNENTICKER_DEV
tonnenticker::DevConsole console(platform);

void report_memory() {
    static uint32_t last_ms = 0;
    if (last_ms != 0 && millis() - last_ms < 10000) return;
    last_ms = millis();
    Serial.printf("Heap: %lu free, %lu largest block, %lu lowest so far\n", ESP.getFreeHeap(),
                  ESP.getMaxAllocHeap(), ESP.getMinFreeHeap());
}
#endif

}  // namespace

void setup() {
    Serial.begin(115200);
    platform.begin();
    app = std::make_unique<tonnenticker::App>(platform);
}

void loop() {
    app->update();
#ifdef TONNENTICKER_DEV
    console.update();
    report_memory();
#endif
    delay(5);
}
