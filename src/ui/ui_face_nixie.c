/** ui_face_nixie.c - tema "Lampas": jacina na tri Nixie cevi. */
#include "ui_face.h"

#define DIGITS(X) X(0) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9)
#define DECL(n) LV_IMAGE_DECLARE(img_nixie_core_##n); LV_IMAGE_DECLARE(img_nixie_glow_##n);
DIGITS(DECL)
#define CORE(n) &img_nixie_core_##n,
#define GLOW(n) &img_nixie_glow_##n,
static const lv_image_dsc_t * const s_core[] = { DIGITS(CORE) };
static const lv_image_dsc_t * const s_glow[] = { DIGITS(GLOW) };

#define IMG_W   140
#define IMG_H   230
#define TUBE_W  180
#define TUBE_H  310
#define TUBE_Y  86
#define TUBE_X(i) (UI_W / 2 - TUBE_W / 2 + ((i) - 1) * 216)

static struct {
    lv_obj_t * core[3], * glow[3], * slider, * title, * artist, * source, * mute;
    int shown[3];
} n;

static void paint(void)
{
    uint16_t * px = ui_backdrop_px();
    if(!px) return;
    for(int32_t y = 0; y < UI_H; y++) {
        for(int32_t x = 0; x < UI_W; x++) {
            /* odsjaj cevi na tamnom kucistu */
            int32_t dx = LV_MAX(LV_ABS(x - UI_W / 2) - 216, 0), dy = y - (TUBE_Y + TUBE_H / 2);
            int32_t amb = LV_MAX(0, 30 - (dx * dx + dy * dy * 2) / 1600);
            int32_t c[3] = { 13 + amb, 11 + amb * 36 / 100, 12 + amb * 10 / 100 };
            for(int i = 0; i < 3; i++) {
                int32_t tx = x - TUBE_X(i), ty = y - TUBE_Y;
                if(tx < 0 || tx >= TUBE_W || ty < 0 || ty >= TUBE_H) continue;
                /* zaobljen vrh cevi */
                const int32_t R = TUBE_W / 2;
                int32_t cx = tx - R, cy = ty - R;
                int32_t in = LV_MIN(tx, TUBE_W - 1 - tx);
                if(ty < R) {
                    int32_t d2 = cx * cx + cy * cy;
                    if(d2 > R * R) continue;
                    in = LV_MIN(in, (R * R - d2) / (2 * R));
                }
                int32_t gx = tx - TUBE_W / 2, gy = ty - TUBE_H / 2 - 8;
                int32_t g = LV_MAX(0, 120 - (gx * gx * 2 + gy * gy) / 130);
                c[0] = 27 + g;
                c[1] = 19 + g * 34 / 100;
                c[2] = 17 + g * 8 / 100;
                if(in < 3) { c[0] += 58; c[1] += 46; c[2] += 42; }              /* ivica stakla */
                else if(tx > 16 && tx < 24 && ty > 70 && ty < TUBE_H - 50) {    /* odsjaj */
                    c[0] += 30; c[1] += 27; c[2] += 26;
                }
                else if(ty > 40 && (tx % 9 == 0 || ty % 9 == 0) && in > 24) {   /* mrezica */
                    c[0] -= c[0] / 5; c[1] -= c[1] / 5; c[2] -= c[2] / 5;
                }
                if(ty > TUBE_H - 26) { c[0] = 46 - (ty % 7) * 3; c[1] = 36 - (ty % 7) * 3; c[2] = 28 - (ty % 7) * 3; }
            }
            px[y * UI_W + x] = ui_px(x, y, c[0], c[1], c[2]);
        }
    }
}

static lv_obj_t * digit(lv_obj_t * scr, int i, uint32_t color)
{
    lv_obj_t * o = lv_image_create(scr);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, TUBE_X(i) + (TUBE_W - IMG_W) / 2, TUBE_Y + 45);
    lv_obj_set_style_image_recolor(o, UI_COL(color), 0);
    lv_obj_set_style_image_recolor_opa(o, LV_OPA_COVER, 0);
    return o;
}

static lv_obj_t * create(void)
{
    lv_obj_t * scr = lv_obj_create(NULL);
    ui_style_screen(scr);
    lv_obj_set_style_bg_color(scr, UI_COL(0x0D0B0C), 0);
    paint();
    ui_backdrop_commit(ui_backdrop_create(scr));

    for(int i = 0; i < 3; i++) {
        n.glow[i] = digit(scr, i, 0xFF5A14);
        n.core[i] = digit(scr, i, 0xFFC27A);
        n.shown[i] = -2;
    }

    n.source = ui_label(scr, &ui_font_inter_20, 0xC98B5C, "");
    lv_obj_set_style_text_letter_space(n.source, 4, 0);
    lv_obj_set_pos(n.source, 52, 34);
    n.title = ui_label(scr, &ui_font_playfair_32, 0xE8C6A2, "");
    lv_obj_align(n.title, LV_ALIGN_TOP_MID, 0, 408);

    static const ui_btn_look_t dark = { 0x1D1614, 0x5A1F10, 0xE0A878, 0xFFD0A8, 0x54382A, 32 };
    const lv_font_t * f = &ui_font_inter_20;
    lv_obj_t * g = ui_face_button(scr, &dark, UI_W - 52 - 64, 22, 64, 64, LV_SYMBOL_SETTINGS, &lv_font_montserrat_24);
    ui_act_settings(g);

    n.slider = ui_face_slider(scr, 72, 478, UI_W - 144, 0x33231C, 0xE8701E, 0xFFC27A);
    ui_act_step(ui_face_button(scr, &dark, 52, 514, 150, 64, "\xE2\x88\x92", &ui_font_inter_40_light), -1);
    ui_act_step(ui_face_button(scr, &dark, 214, 514, 150, 64, "+", &ui_font_inter_40_light), 1);
    n.mute = ui_face_button(scr, &dark, 437, 514, 150, 64, "Mute", f);
    ui_act_mute(n.mute);
    ui_act_sources(ui_face_button(scr, &dark, 660, 514, 150, 64, "Izvor", f));
    ui_act_records(ui_face_button(scr, &dark, 822, 514, 150, 64, "Ploča", f));
    return scr;
}

static void refresh(uint32_t what, bool animate)
{
    LV_UNUSED(animate);
    const amp_state_t * st = amp_hal_get_state();
    if(what & UI_REFRESH_VOLUME) {
        int32_t vol = st->volume;
        const int d[3] = { vol >= 100 ? 1 : -1, vol >= 10 ? (int)(vol / 10 % 10) : -1, (int)(vol % 10) };
        for(int i = 0; i < 3; i++) {
            if(d[i] == n.shown[i]) continue;
            n.shown[i] = d[i];
            ui_set_hidden(n.core[i], d[i] < 0);
            ui_set_hidden(n.glow[i], d[i] < 0);
            if(d[i] < 0) continue;
            lv_image_set_src(n.core[i], s_core[d[i]]);
            lv_image_set_src(n.glow[i], s_glow[d[i]]);
        }
        if(lv_slider_get_value(n.slider) != vol) lv_slider_set_value(n.slider, vol, LV_ANIM_OFF);
    }
    if(what & UI_REFRESH_MUTE) {
        lv_obj_set_state(n.mute, LV_STATE_CHECKED, st->muted);
        for(int i = 0; i < 3; i++) {
            lv_obj_set_style_image_opa(n.core[i], st->muted ? LV_OPA_30 : LV_OPA_COVER, 0);
            lv_obj_set_style_image_opa(n.glow[i], st->muted ? LV_OPA_20 : LV_OPA_COVER, 0);
        }
    }
    if(what & (UI_REFRESH_SOURCE | UI_REFRESH_RECORD)) {
        lv_label_set_text(n.source, ui_source_name());
        lv_label_set_text_fmt(n.title, "%s  ·  %s", ui_now_title(), ui_now_artist());
    }
}

const ui_face_t ui_face_nixie = { "Lampaš", 0x140F0D, 0xFF8A3C, 0xE8701E, create, refresh };
