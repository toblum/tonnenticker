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
    LV_FONT_DECLARE(font_condensed_12) LV_FONT_DECLARE(font_condensed_14) \
    LV_FONT_DECLARE(font_condensed_17) LV_FONT_DECLARE(font_condensed_22) \
    LV_FONT_DECLARE(font_headline) LV_FONT_DECLARE(font_icons)
#define LV_USE_CUSTOM_FONT_DEFAULT 1
#define LV_FONT_DEFAULT &font_condensed_17

// All screens style their objects themselves, see widgets.h. The default theme would also link
// every enabled widget into the firmware, whether used or not.
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0

// Together with the unused pixel formats these cost over 100 KB with a theme. Enable a widget when
// a screen needs it.
#define LV_USE_ANIMIMG 0
#define LV_USE_ARC 0
#define LV_USE_ARCLABEL 0
#define LV_USE_CALENDAR 0
#define LV_USE_CHART 0
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_LED 0
#define LV_USE_LINE 0
#define LV_USE_LIST 0
#define LV_USE_MENU 0
#define LV_USE_MSGBOX 0
#define LV_USE_QRCODE 1
#define LV_USE_SCALE 0
#define LV_USE_SPAN 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_TABLE 0
#define LV_USE_TABVIEW 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0
// The innermost loops of drawing run from RAM that nothing else can use. From the flash their speed
// depends on where the linker happens to put them, which took up to 100 ms more for a full screen.
#ifdef ARDUINO
#include <esp_attr.h>
#define LV_ATTRIBUTE_FAST_MEM IRAM_ATTR
#endif
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED 0
#define LV_DRAW_SW_SUPPORT_RGB565A8 0
#define LV_DRAW_SW_SUPPORT_RGB888 0
#define LV_DRAW_SW_SUPPORT_XRGB8888 0
#define LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED 0
#define LV_DRAW_SW_SUPPORT_L8 0
#define LV_DRAW_SW_SUPPORT_AL88 0
#define LV_DRAW_SW_SUPPORT_I1 0

#endif
