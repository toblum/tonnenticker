#!/bin/sh
# Regenerates the UI fonts. Needs Node.js and the PlatformIO libraries (pio pkg install).
# Montserrat and Barlow are licensed under the SIL Open Font License, see the OFL files in
# lib/core/src/fonts.
set -eu
cd "$(dirname "$0")/.."
ttf=.pio/libdeps/simulator/lvgl/examples/xml_project/fonts/Montserrat-Medium.ttf

# ASCII, Latin-1, Latin Extended-A, dashes, quotes, ellipsis, euro
ranges=0x20-0x7E,0xA0-0x17F,0x2013-0x2014,0x2018-0x201E,0x2026,0x20AC
capital_sharp_s=0x1E9E # not in Barlow

convert() { # name, TTF file, size, characters
    npx --yes lv_font_conv@1.5.3 --font "$2" --range "$4" --size "$3" --bpp 4 \
        --format lvgl --no-compress --lv-include lvgl.h \
        --lv-font-name "$1" --output "lib/core/src/fonts/$1.c"
}

for size in 16 28; do
    convert "font_$size" "$ttf" "$size" "$ranges,$capital_sharp_s"
done

# Barlow Semi Condensed, narrow enough for long bin names
barlow=.pio/BarlowSemiCondensed-SemiBold.ttf
curl -sSfL -o "$barlow" https://raw.githubusercontent.com/google/fonts/a04e6ec99c9aed70c07bcefd8ef4de8b17673cdc/ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf
for size in 12 14 17 22; do
    convert "font_condensed_$size" "$barlow" "$size" "$ranges"
done
# Only for the headline. Without umlauts and brackets it needs no empty space above.
convert font_headline "$barlow" 38 0x20-0x21,0x30-0x39,0x41-0x5A,0x61-0x7A
