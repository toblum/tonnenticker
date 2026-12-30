// LVGL configuration, shared unchanged by the PC and the ESP32 build.
// Only deviations from the LVGL defaults are listed.
#ifndef LV_CONF_H
#define LV_CONF_H

// The core always renders native-endian RGB565; a platform converts if its panel needs it.
#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565

// Use the system heap: a fixed LVGL pool would be lost to WiFi and TLS.
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

#define LV_USE_OS LV_OS_NONE

// 2.4 inch, 320x240
#define LV_DPI_DEF 167

// Our own fonts contain umlauts and accents, see scripts/generate_fonts.sh.
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_CUSTOM_DECLARE \
    LV_FONT_DECLARE(font_16) LV_FONT_DECLARE(font_28) LV_FONT_DECLARE(font_condensed_12) \
    LV_FONT_DECLARE(font_condensed_14) LV_FONT_DECLARE(font_condensed_17) \
    LV_FONT_DECLARE(font_condensed_22) LV_FONT_DECLARE(font_headline)
#define LV_USE_CUSTOM_FONT_DEFAULT 1
#define LV_FONT_DEFAULT &font_16

#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0

#endif
