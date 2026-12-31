#!/usr/bin/env bash
# Generates the LVGL C fonts from the TTF files in tools/fonts_src.
# Only needed if you change the fonts: npm i -g lv_font_conv
# Fonts: Inter and Playfair Display (SIL Open Font License 1.1).
set -euo pipefail
cd "$(dirname "$0")"
OUT=../assets/fonts
SRC=fonts_src
# ASCII + Latin-1 + Latin Extended-A (č ć š ž đ) + typographic characters
TXT="0x20-0x7E,0xA0-0xFF,0x100-0x17F,0x2013-0x2014,0x2018-0x201E,0x2022,0x2026,0x2153,0x2212"
gen() { # name font size range
  lv_font_conv --no-compress --no-prefilter --bpp 4 --format lvgl --lv-include lvgl.h \
    --font "$SRC/$2" -r "$4" --size "$3" -o "$OUT/$1.c" --lv-font-name "$1"
  echo "  $1"
}
gen ui_font_inter_16       Inter-Medium.ttf     16 "$TXT"
gen ui_font_inter_20       Inter-Regular.ttf    20 "$TXT"
gen ui_font_inter_22_med   Inter-Medium.ttf     22 "$TXT"
gen ui_font_inter_28       Inter-Regular.ttf    28 "$TXT"
gen ui_font_inter_40_light Inter-Light.ttf      40 "$TXT"
gen ui_font_inter_80_light Inter-Light.ttf      80 "0x20,0x30-0x39,0x2D,0x2B,0x2212"
gen ui_font_playfair_32    Playfair-Regular.ttf 32 "$TXT"
gen ui_font_playfair_50    Playfair-Medium.ttf  50 "$TXT"
gen ui_font_playfair_it_28 Playfair-Italic.ttf  28 "$TXT"
gen ui_font_inter_300_xlight Inter-ExtraLight.ttf 300 "0x30-0x39"
