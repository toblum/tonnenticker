#!/bin/sh
# Regenerates the UI fonts. Needs Node.js.
# Barlow and Font Awesome Free are licensed under the SIL Open Font License, see the OFL files
# in lib/core/src/fonts.
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio

# ASCII, Latin-1, Latin Extended-A, the Romanian letters with a comma below, dashes, quotes, ellipsis, euro
ranges=0x20-0x7E,0xA0-0x17F,0x218-0x21B,0x2013-0x2014,0x2018-0x201E,0x2026,0x20AC

convert() { # name, TTF file, size, characters
    npx --yes lv_font_conv@1.5.3 --font "$2" --range "$4" --size "$3" --bpp 4 \
        --format lvgl --no-compress --lv-include lvgl.h \
        --lv-font-name "$1" --output "lib/core/src/fonts/$1.c"
}

# Barlow Semi Condensed, narrow enough for long bin names
barlow=.pio/BarlowSemiCondensed-SemiBold.ttf
curl -sSfL -o "$barlow" https://raw.githubusercontent.com/google/fonts/a04e6ec99c9aed70c07bcefd8ef4de8b17673cdc/ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf
for size in 12 14 17 22; do
    convert "font_condensed_$size" "$barlow" "$size" "$ranges"
done
# Only for the headline. Without umlauts and brackets it needs no empty space above.
convert font_headline "$barlow" 38 0x20-0x21,0x2D,0x30-0x39,0x41-0x5A,0x61-0x7A

# Icons by code point, see icons.h: magnifying glass, lock, refresh, arrow left, arrow up,
# eye, crossed-out eye, phone, backspace, gear
icons=.pio/fa-solid-900.ttf
curl -sSfL -o "$icons" https://cdn.jsdelivr.net/npm/@fortawesome/fontawesome-free@5.15.4/webfonts/fa-solid-900.ttf
convert font_icons "$icons" 18 0xF002,0xF023,0xF021,0xF060,0xF062,0xF06E,0xF070,0xF3CD,0xF55A,0xF013
