/** ui_face_radio.c - tema "Retro radio": drvo, mesing i osvetljena skala.
 *  Kazaljka na skali pokazuje JACINU (0-100), ne radio frekvenciju. */
#include "ui_face.h"

#include <math.h>
#include <stdio.h>

#define DX 62       /* staklo skale */
#define DY 118
#define DW 900
#define DH 264
#define SX 122      /* 0 na skali */
#define SW 780      /* duzina skale 0..100 */
#define SY 250      /* osnovna linija skale */

static struct {
    lv_obj_t * needle, * title, * artist, * source, * value, * mute, * lamp;
} r;

static void paint(void)
{
    uint16_t * px = ui_backdrop_px();
    if(!px) return;
    static int16_t warp[UI_W];
    static uint8_t grain[UI_H + 64];
    for(int x = 0; x < UI_W; x++)
        warp[x] = (int16_t)(16 + 9 * sinf(x / 170.0f) + 5 * sinf(x / 61.0f + 1.0f));
    for(int y = 0; y < UI_H + 64; y++)
        grain[y] = (uint8_t)(128 + 46 * sinf(y / 9.0f + 2.5f * sinf(y / 31.0f)) + 30 * sinf(y / 3.1f)
                             + (ui_noise((uint32_t)y, 7) - 128) / 5);
    for(int32_t y = 0; y < UI_H; y++) {
        for(int32_t x = 0; x < UI_W; x++) {
            int32_t c[3];
            int32_t ix = LV_MIN(x - DX, DX + DW - 1 - x);
            int32_t iy = LV_MIN(y - DY, DY + DH - 1 - y);
            int32_t in = LV_MIN(ix, iy);
            if(in >= 0) {                                   /* staklo, svetlo iza skale */
                int32_t dy = LV_ABS(y - SY);
                int32_t lit = 255 - dy * 255 / 190 - LV_ABS(x - UI_W / 2) / 5;
                lit = LV_CLAMP(0, lit, 255);
                lit = lit * LV_MIN(in + 8, 40) / 40;
                c[0] = 26 + 200 * lit / 255;
                c[1] = 14 + 128 * lit / 255;
                c[2] = 8 + 42 * lit / 255;
            }
            else if(in >= -7) {                             /* mesingani ram */
                int32_t s = 60 + 70 * (y < DY || x < DX) + ui_noise((uint32_t)x, (uint32_t)y) / 24;
                c[0] = 100 + s;
                c[1] = 68 + s * 8 / 10;
                c[2] = 24 + s * 4 / 10;
            }
            else {
                int32_t g = grain[y + warp[x]] + (ui_noise((uint32_t)x / 24, (uint32_t)y) - 128) / 9;
                int32_t v = 256 - LV_ABS(x - UI_W / 2) / 6 - LV_ABS(y - UI_H / 2) / 6;
                c[0] = (52 + g * 58 / 255) * v / 256;
                c[1] = (26 + g * 32 / 255) * v / 256;
                c[2] = (13 + g * 16 / 255) * v / 256;
            }
            px[y * UI_W + x] = ui_px(x, y, c[0], c[1], c[2]);
        }
    }
    /* podeoci se upisuju u pozadinu, pa pomeranje kazaljke ne crta skalu iznova */
    for(int i = 0; i <= 50; i++) {
        int32_t x0 = SX + SW * i / 50;
        int32_t h = i % 5 == 0 ? 34 : 18;
        for(int32_t y = SY - h; y < SY; y++)
            for(int32_t x = x0 - 1; x <= x0 + (i % 5 == 0); x++) px[y * UI_W + x] = ui_px(x, y, 42, 18, 8);
    }
    for(int32_t x = SX - 1; x <= SX + SW + 1; x++)
        for(int32_t y = SY; y < SY + 3; y++) px[y * UI_W + x] = ui_px(x, y, 42, 18, 8);
}

static lv_obj_t * create(void)
{
    lv_obj_t * scr = lv_obj_create(NULL);
    ui_style_screen(scr);
    lv_obj_set_style_bg_color(scr, UI_COL(0x3A1E10), 0);
    paint();
    ui_backdrop_commit(ui_backdrop_create(scr));

    /* gornji red: lampica, izvor, broj */
    r.lamp = ui_plain_rect(scr, 66, 50, 16, 16, 0xFFB648);
    lv_obj_set_style_radius(r.lamp, LV_RADIUS_CIRCLE, 0);
    r.source = ui_label(scr, &ui_font_inter_22_med, 0xF0D9AE, "");
    lv_obj_set_style_text_letter_space(r.source, 4, 0);
    lv_obj_set_pos(r.source, 98, 44);
    r.value = ui_label(scr, &ui_font_playfair_32, 0xF0D9AE, "");
    lv_obj_align(r.value, LV_ALIGN_TOP_RIGHT, -66, 36);

    /* brojevi na skali */
    for(int i = 0; i <= 10; i++) {
        char b[8];
        snprintf(b, sizeof b, "%d", i * 10);
        lv_obj_t * l = ui_label(scr, &ui_font_inter_20, 0x2A1208, b);
        lv_obj_set_width(l, 60);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l, SX + SW * i / 10 - 30, SY - 66);
    }
    lv_obj_t * cap = ui_label(scr, &ui_font_inter_16, 0xC98A48, "JAČINA");
    lv_obj_set_style_text_letter_space(cap, 6, 0);
    lv_obj_align(cap, LV_ALIGN_TOP_MID, 0, DY + 18);

    r.title = ui_label(scr, &ui_font_playfair_32, 0xFFE3B0, "");
    lv_obj_align(r.title, LV_ALIGN_TOP_MID, 0, SY + 18);
    r.artist = ui_label(scr, &ui_font_playfair_it_28, 0xE9B878, "");
    lv_obj_align(r.artist, LV_ALIGN_TOP_MID, 0, SY + 66);

    r.needle = ui_plain_rect(scr, SX, DY + 48, 5, SY - DY - 38, 0xC8281C);
    lv_obj_set_style_radius(r.needle, 2, 0);
    ui_drag_area(scr, SX, DY + 5, SW + 1, 150);

    /* tasteri od slonovace */
    static const ui_btn_look_t ivory = { 0xE9DCC0, 0xC8462E, 0x3A2414, 0xFFF3DC, 0x8A6A3C, 12 };
    const int32_t y = 446, h = 92, gap = 14, w = (DW - 5 * 14) / 6;
    const lv_font_t * f = &ui_font_inter_22_med;
    int32_t x = DX;
    ui_act_step(ui_face_button(scr, &ivory, x, y, w, h, "\xE2\x88\x92", &ui_font_inter_40_light), -1);  x += w + gap;
    ui_act_step(ui_face_button(scr, &ivory, x, y, w, h, "+", &ui_font_inter_40_light), 1);              x += w + gap;
    r.mute = ui_face_button(scr, &ivory, x, y, w, h, "Mute", f);
    ui_act_mute(r.mute);                                                                                x += w + gap;
    ui_act_sources(ui_face_button(scr, &ivory, x, y, w, h, "Izvor", f));                                x += w + gap;
    ui_act_records(ui_face_button(scr, &ivory, x, y, w, h, "Ploča", f));                                x += w + gap;
    ui_act_settings(ui_face_button(scr, &ivory, x, y, w, h, LV_SYMBOL_SETTINGS, &lv_font_montserrat_24));
    return scr;
}

static void refresh(uint32_t what, bool animate)
{
    LV_UNUSED(animate);
    const amp_state_t * st = amp_hal_get_state();
    if(what & UI_REFRESH_VOLUME) lv_obj_set_x(r.needle, SX + SW * st->volume / 100 - 2);
    if(what & (UI_REFRESH_VOLUME | UI_REFRESH_MUTE)) {
        if(st->muted) lv_label_set_text(r.value, "utišano");
        else lv_label_set_text_fmt(r.value, "%d", (int)st->volume);
    }
    if(what & UI_REFRESH_MUTE) {
        lv_obj_set_state(r.mute, LV_STATE_CHECKED, st->muted);
        lv_obj_set_style_bg_color(r.lamp, UI_COL(st->muted ? 0x5A2A12 : 0xFFB648), 0);
        lv_obj_set_style_bg_opa(r.needle, st->muted ? LV_OPA_50 : LV_OPA_COVER, 0);
    }
    if(what & (UI_REFRESH_SOURCE | UI_REFRESH_RECORD)) {
        lv_label_set_text(r.source, ui_source_name());
        lv_label_set_text(r.title, ui_now_title());
        lv_label_set_text(r.artist, ui_now_artist());
    }
}

const ui_face_t ui_face_radio = { "Retro radio", 0x5A2E18, 0xF0B860, 0xC8281C, create, refresh };
