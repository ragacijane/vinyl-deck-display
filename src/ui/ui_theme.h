/**
 * ui_theme.h - colors, fonts and shared styles
 * A warm dark palette (walnut, brass, amber) inspired by analog gear.
 */
#ifndef UI_THEME_H
#define UI_THEME_H

#include "lvgl.h"

/* ---------------------------------------------------------------- palette */
#define UI_C_BG_TOP      0x120E0B   /* background (plain: a gradient would band in RGB565) */
#define UI_C_BG_BOTTOM   0x0A0807   /* background, bottom */
#define UI_C_PANEL       0x1C1612   /* cards / panels */
#define UI_C_PANEL_HI    0x261E18
#define UI_C_LINE        0x3A2E25   /* thin borders */
#define UI_C_TEXT        0xF2E8D8   /* cream, primary text */
#define UI_C_TEXT_2      0xC4B39D   /* secondary text */
#define UI_C_TEXT_3      0x8A7B6B   /* discreet text */
#define UI_C_ACCENT      0xE3A857   /* amber / brass */
#define UI_C_ACCENT_DIM  0x7A5A30
#define UI_C_TRACK       0x2B231D   /* slider / arc track */
#define UI_C_MUTE        0xD8604C   /* mute, warm red */
#define UI_C_DEMO        0x6FA3D8   /* demo feature badge */

#define UI_COL(hex)      lv_color_hex(hex)

/* ---------------------------------------------------------------- fonts */
LV_FONT_DECLARE(ui_font_inter_16);        /* overlines, metadata */
LV_FONT_DECLARE(ui_font_inter_20);        /* body text */
LV_FONT_DECLARE(ui_font_inter_22_med);    /* buttons */
LV_FONT_DECLARE(ui_font_inter_28);
LV_FONT_DECLARE(ui_font_inter_40_light);  /* tone values */
LV_FONT_DECLARE(ui_font_inter_80_light);  /* volume (digits only) */
LV_FONT_DECLARE(ui_font_playfair_32);     /* screen titles */
LV_FONT_DECLARE(ui_font_playfair_50);     /* album title */
LV_FONT_DECLARE(ui_font_playfair_it_28);  /* artist */

/* ---------------------------------------------------------------- helpers */
void       ui_theme_init(void);
void       ui_style_screen(lv_obj_t * scr);
lv_obj_t * ui_label(lv_obj_t * parent, const lv_font_t * font, uint32_t color, const char * text);
lv_obj_t * ui_overline(lv_obj_t * parent, uint32_t color, const char * text);   /* CAPS, letter spacing */
lv_obj_t * ui_icon(lv_obj_t * parent, const char * symbol, const lv_font_t * font, uint32_t color);
lv_obj_t * ui_pill_button(lv_obj_t * parent, const char * symbol, const char * text);
lv_obj_t * ui_round_button(lv_obj_t * parent, int32_t size, const char * symbol, const lv_font_t * font);
lv_obj_t * ui_demo_tag(lv_obj_t * parent);
void       ui_obj_reset(lv_obj_t * obj);   /* remove the theme style, transparent */
void       ui_set_hidden(lv_obj_t * obj, bool hidden);
void       ui_label_single_line(lv_obj_t * label);   /* one line, "..." at the end */

#endif
