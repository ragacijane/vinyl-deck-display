/**
 * ui_theme.h - boje, fontovi i zajednicki stilovi
 * Topla tamna paleta (orah, mesing, jantar) inspirisana analognom opremom.
 */
#ifndef UI_THEME_H
#define UI_THEME_H

#include "lvgl.h"

/* ---------------------------------------------------------------- paleta */
#define UI_C_BG_TOP      0x120E0B   /* pozadina (jednobojna: gradijent pravi stepenice u RGB565) */
#define UI_C_BG_BOTTOM   0x0A0807   /* pozadina - dno */
#define UI_C_PANEL       0x1C1612   /* kartice / paneli */
#define UI_C_PANEL_HI    0x261E18
#define UI_C_LINE        0x3A2E25   /* tanke ivice */
#define UI_C_TEXT        0xF2E8D8   /* krem - primarni tekst */
#define UI_C_TEXT_2      0xC4B39D   /* sekundarni tekst */
#define UI_C_TEXT_3      0x8A7B6B   /* diskretni tekst */
#define UI_C_ACCENT      0xE3A857   /* jantar / mesing */
#define UI_C_ACCENT_DIM  0x7A5A30
#define UI_C_TRACK       0x2B231D   /* staza klizaca / luka */
#define UI_C_MUTE        0xD8604C   /* mute - toplo crvena */
#define UI_C_DEMO        0x6FA3D8   /* oznaka za demo funkcije */

#define UI_COL(hex)      lv_color_hex(hex)

/* ---------------------------------------------------------------- fontovi */
LV_FONT_DECLARE(ui_font_inter_13);        /* nadnaslovi, meta podaci */
LV_FONT_DECLARE(ui_font_inter_16);        /* osnovni tekst */
LV_FONT_DECLARE(ui_font_inter_18_med);    /* dugmad */
LV_FONT_DECLARE(ui_font_inter_22);
LV_FONT_DECLARE(ui_font_inter_32_light);  /* vrednosti tona */
LV_FONT_DECLARE(ui_font_inter_64_light);  /* jacina (samo cifre) */
LV_FONT_DECLARE(ui_font_playfair_26);     /* naslovi ekrana */
LV_FONT_DECLARE(ui_font_playfair_40);     /* naziv albuma */
LV_FONT_DECLARE(ui_font_playfair_it_22);  /* izvodjac */

/* ---------------------------------------------------------------- pomocne funkcije */
void       ui_theme_init(void);
void       ui_style_screen(lv_obj_t * scr);
lv_obj_t * ui_label(lv_obj_t * parent, const lv_font_t * font, uint32_t color, const char * text);
lv_obj_t * ui_overline(lv_obj_t * parent, uint32_t color, const char * text);   /* VELIKA SLOVA, razmak */
lv_obj_t * ui_icon(lv_obj_t * parent, const char * symbol, const lv_font_t * font, uint32_t color);
lv_obj_t * ui_pill_button(lv_obj_t * parent, const char * symbol, const char * text);
lv_obj_t * ui_round_button(lv_obj_t * parent, int32_t size, const char * symbol, const lv_font_t * font);
lv_obj_t * ui_demo_tag(lv_obj_t * parent);
void       ui_obj_reset(lv_obj_t * obj);   /* ukloni stil teme, providno */
void       ui_set_hidden(lv_obj_t * obj, bool hidden);
void       ui_label_single_line(lv_obj_t * label);   /* jedan red, "..." na kraju */

#endif
