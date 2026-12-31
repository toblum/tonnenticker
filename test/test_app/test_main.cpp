#include "../support/app_driver.h"

void setUp() {}
void tearDown() {}

void run_main_screen_tests();
void run_reminder_tests();
void run_fetch_tests();
void run_setup_tests();
void run_improv_tests();

int main() {
    UNITY_BEGIN();
    run_setup_tests();
    run_improv_tests();
    run_main_screen_tests();
    run_reminder_tests();
    run_fetch_tests();
    return UNITY_END();
}
