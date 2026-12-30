#pragma once

namespace tonnenticker {

struct Settings {
    // The reminder window, in minutes since midnight, local time
    int reminder_start = 15 * 60;  // on the day before the collection
    int reminder_end = 12 * 60;    // on the day of the collection

    int led_brightness = 100;  // percent
};

}  // namespace tonnenticker
