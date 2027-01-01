#pragma once

// ESP32-2432S024C (Guition/Sunton): pins, drivers and orientation in one place.
// Confirmed on the board unless a comment says otherwise. What only a human can judge is on the
// checklist in docs/abnahme.md, which also names the line to change here.

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include <cstdint>
#include <optional>

namespace tonnenticker {

constexpr int kLedRedPin = 4;
constexpr int kLedGreenPin = 16;
constexpr int kLedBluePin = 17;
constexpr bool kLedActiveLow = true;

constexpr int kBacklightPin = 27;
constexpr int kLightSensorPin = 34;

class Display : public lgfx::LGFX_Device {
public:
    Display() {
        {
            auto config = bus_.config();
            config.spi_host = SPI2_HOST;
            config.spi_3wire = false;  // the panel answers on MISO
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
            // Not confirmed: change these if red and blue are swapped or the picture is a negative.
            config.rgb_order = false;
            config.invert = false;
            panel_.config(config);
        }
        {
            auto config = backlight_.config();
            config.pin_bl = kBacklightPin;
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
            // The touch sits upside down relative to the panel. 0 to 7 turn or mirror it.
            config.offset_rotation = 2;
            touch_.config(config);
            panel_.setTouch(&touch_);
        }
        setPanel(&panel_);
    }

    // Not confirmed: 3 is upside down. LovyanGFX turns the touch along with the picture.
    static constexpr int kLandscape = 1;

    // Asks the display controller for its ID, 00 93 41.
    bool is_ili9341() { return id_matches(1, 0x00) && id_matches(2, 0x93) && id_matches(3, 0x41); }

    // 0xB7 for a CST820, nothing if the chip does not answer.
    std::optional<uint8_t> touch_chip_id() {
        const auto config = touch_.config();
        const auto id = lgfx::i2c::readRegister8(config.i2c_port, config.i2c_addr, 0xA7, config.freq);
        if (!id) return std::nullopt;
        return *id;
    }

    // Fingers on the display, nothing if the chip does not answer. getTouch() does not tell the two
    // apart.
    std::optional<int> count_fingers() {
        const auto config = touch_.config();
        const auto count =
            lgfx::i2c::readRegister8(config.i2c_port, config.i2c_addr, 0x02, config.freq);
        if (!count) return std::nullopt;
        return *count & 0x0F;
    }

private:
    // LovyanGFX misses the first bit of a register, so this compares the other seven.
    bool id_matches(uint8_t index, uint8_t expected) {
        constexpr uint8_t kReadSingleByte = 0xD9;
        startWrite();
        writeCommand(kReadSingleByte);
        writeData(0x10 | index);
        endWrite();
        const uint32_t shifted = panel_.readCommand(0xD3, 0, 1);
        startWrite();
        writeCommand(kReadSingleByte);
        writeData(0);
        endWrite();
        return shifted >> 1 == (expected & 0x7F);
    }

    lgfx::Bus_SPI bus_;
    lgfx::Panel_ILI9341 panel_;
    lgfx::Light_PWM backlight_;
    lgfx::Touch_CST816S touch_;  // also drives the CST820
};

}  // namespace tonnenticker
