#pragma once

// ESP32-2432S024C (Guition/Sunton): pins, drivers and orientation in one place.
// Values come from the community and are not yet confirmed on the board, see docs/planung.md.

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

namespace tonnenticker {

class Display : public lgfx::LGFX_Device {
public:
    Display() {
        {
            auto config = bus_.config();
            config.spi_host = SPI2_HOST;
            config.freq_write = 40000000;
            config.freq_read = 16000000;
            config.pin_sclk = 14;
            config.pin_mosi = 13;
            config.pin_miso = 12;
            config.pin_dc = 2;
            bus_.config(config);
            panel_.setBus(&bus_);
        }
        {
            auto config = panel_.config();
            config.pin_cs = 15;
            config.pin_rst = -1;
            config.panel_width = 240;
            config.panel_height = 320;
            config.bus_shared = false;
            panel_.config(config);
        }
        {
            auto config = backlight_.config();
            config.pin_bl = 27;
            backlight_.config(config);
            panel_.setLight(&backlight_);
        }
        {
            auto config = touch_.config();
            config.i2c_port = 0;
            config.i2c_addr = 0x15;
            config.pin_sda = 33;
            config.pin_scl = 32;
            config.pin_rst = 25;
            config.pin_int = 21;
            config.freq = 400000;
            config.x_min = 0;
            config.x_max = 239;
            config.y_min = 0;
            config.y_max = 319;
            touch_.config(config);
            panel_.setTouch(&touch_);
        }
        setPanel(&panel_);
    }

    static constexpr int kLandscape = 1;

private:
    lgfx::Bus_SPI bus_;
    lgfx::Panel_ILI9341 panel_;
    lgfx::Light_PWM backlight_;
    lgfx::Touch_CST816S touch_;  // also drives the CST820
};

}  // namespace tonnenticker
