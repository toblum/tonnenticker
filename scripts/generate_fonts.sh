#!/bin/sh
# Regenerates the UI fonts. Needs Node.js and the PlatformIO libraries (pio pkg install).
# Montserrat is licensed under the SIL Open Font License, see lib/core/src/fonts/OFL.txt.
set -eu
cd "$(dirname "$0")/.."
ttf=.pio/libdeps/simulator/lvgl/examples/xml_project/fonts/Montserrat-Medium.ttf

# ASCII, Latin-1, Latin Extended-A, capital sharp s, dashes, quotes, ellipsis, euro
ranges=0x20-0x7E,0xA0-0x17F,0x1E9E,0x2013-0x2014,0x2018-0x201E,0x2026,0x20AC

for size in 16 28; do
    npx --yes lv_font_conv@1.5.3 --font "$ttf" --range "$ranges" --size "$size" --bpp 4 \
        --format lvgl --no-compress --lv-include lvgl.h \
        --lv-font-name "font_$size" --output "lib/core/src/fonts/font_$size.c"
done
