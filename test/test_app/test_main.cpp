#include "../support/app_driver.h"

#include <cstring>

void setUp() { tonnenticker::AppDriver::clean_up(); }
void tearDown() {}

void run_main_screen_tests();
void run_reminder_tests();
void run_fetch_tests();
void run_setup_tests();
void run_address_tests();
void run_improv_tests();
void run_phone_tests();
void run_web_server_tests();
void run_settings_tests();
void run_brightness_tests();
void run_update_tests();
void run_wifi_and_reset_tests();
void run_pending_reset_tests();

// Runs all tests, or only the groups named, so that several processes can share the work.
int main(int argc, char** argv) {
    constexpr struct {
        const char* name;
        void (*run)();
    } kGroups[] = {{"setup", run_setup_tests},
                   {"address", run_address_tests},
                   {"improv", run_improv_tests},
                   {"phone", run_phone_tests},
                   {"web_server", run_web_server_tests},
                   {"settings", run_settings_tests},
                   {"update", run_update_tests},
                   {"main_screen", run_main_screen_tests},
                   {"reminder", run_reminder_tests},
                   {"fetch", run_fetch_tests},
                   {"brightness", run_brightness_tests},
                   {"wifi_and_reset", run_wifi_and_reset_tests},
                   {"pending_reset", run_pending_reset_tests}};
    UNITY_BEGIN();
    for (const auto& group : kGroups) {
        bool wanted = argc < 2;
        for (int i = 1; i < argc; ++i) wanted = wanted || std::strcmp(argv[i], group.name) == 0;
        if (wanted) group.run();
    }
    return UNITY_END();
}
