/** ui_face_vu.c - "VU meters" theme: two analog meters.
 *  They show the SET volume of the left and right channel (with balance), not
 *  the music: a real VU needs the board to measure the audio signal. */
#include "ui_face.h"

#include <math.h>
#include <stdio.h>

#define MY   104
#define MW   440
#define MH   300
#define MX0  52
#define MX1  (UI_W - 52 - MW)
#define PIVOT_Y (MY + MH + 40)
#define R_TICK  245
#define R_NEEDLE 262
#define HALF_DEG 42.0f

static struct {
    lv_obj_t * needle[2], * title, * source, * mute, * value;
    lv_point_precise_t pts[2][2];
    int32_t shown[2];
} v;

static void polar(int m, float val, float rad, float * x, float * y)
{
    float a = (-HALF_DEG + 2 * HALF_DEG * val / 100.0f) * 3.14159265f / 180.0f;
    *x = (m ? MX1 : MX0) + MW / 2 + rad * sinf(a);
    *y = PIVOT_Y - rad * cosf(a);
}

static void paint(void)
{
    uint16_t * px = ui_backdrop_px();
    if(!px) return;
    for(int32_t y = 0; y < UI_H; y++) {
        int32_t brush = ui_noise((uint32_t)y, 3) / 20;       /* brushed aluminum */
        for(int32_t x = 0; x < UI_W; x++) {
            int32_t mx = x < UI_W / 2 ? MX0 : MX1;
            int32_t in = LV_MIN(LV_MIN(x - mx, mx + MW - 1 - x), LV_MIN(y - MY, MY + MH - 1 - y));
            int32_t c[3];
            if(in >= 0) {                                    /* warm lamp from below */
                int32_t dx = x - mx - MW / 2, dy = MY + MH - y;
                int32_t lit = 255 - (dx * dx + dy * dy * 2) / 900;
                lit = LV_CLAMP(0, lit, 255);
                int32_t edge = LV_MIN(in * 6 + 150, 256);
                c[0] = (206 + 48 * lit / 255) * edge / 256;
                c[1] = (176 + 52 * lit / 255) * edge / 256;
                c[2] = (122 + 46 * lit / 255) * edge / 256;
            }
            else if(in >= -10) {
                c[0] = c[1] = c[2] = 12 + (in < -7 ? 34 : 0);
            }
            else {
                int32_t g = 44 + brush + ui_noise((uint32_t)x / 40, (uint32_t)y) / 26 - y / 40;
                c[0] = g + 2;
                c[1] = g;
                c[2] = g - 2;
            }
            px[y * UI_W + x] = ui_px(x, y, c[0], c[1], c[2]);
        }
    }
}

/* The ticks are drawn once into the backdrop, so a moving needle only copies it. */
static void bake_ticks(lv_obj_t * scr)
{
    uint16_t * px = ui_backdrop_px();
    if(!px) return;
    lv_obj_t * canvas = lv_canvas_create(scr);
    lv_canvas_set_buffer(canvas, px, UI_W, UI_H, LV_COLOR_FORMAT_RGB565);
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);
    for(int m = 0; m < 2; m++) {
        for(int i = 0; i <= 20; i++) {
            bool major = i % 4 == 0;
            float x, y;
            lv_draw_line_dsc_t d;
            lv_draw_line_dsc_init(&d);
            d.width = major ? 4 : 2;
            d.color = UI_COL(i >= 16 ? 0xB3261A : 0x231A12);
            polar(m, i * 5.0f, R_TICK - (major ? 24 : 14), &x, &y);
            d.p1.x = (lv_value_precise_t)x;
            d.p1.y = (lv_value_precise_t)y;
            polar(m, i * 5.0f, R_TICK, &x, &y);
            d.p2.x = (lv_value_precise_t)x;
            d.p2.y = (lv_value_precise_t)y;
            lv_draw_line(&layer, &d);
        }
    }
    lv_canvas_finish_layer(canvas, &layer);
    lv_obj_delete(canvas);
}

static void draw_scale(lv_obj_t * scr, int m)
{
    for(int i = 0; i <= 20; i += 4) {
        float x, y;
        char b[8];
        snprintf(b, sizeof b, "%d", i * 5);
        polar(m, i * 5.0f, R_TICK + 22, &x, &y);
        lv_obj_t * n = ui_label(scr, &ui_font_inter_20, i >= 16 ? 0xB3261A : 0x231A12, b);
        lv_obj_set_width(n, 50);
        lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(n, (int32_t)x - 25, (int32_t)y - 12);
    }
    lv_obj_t * c = ui_label(scr, &ui_font_inter_16, 0x4A3826, m ? "DESNO" : "LEVO");
    lv_obj_set_style_text_letter_space(c, 5, 0);
    lv_obj_set_width(c, MW);
    lv_obj_set_style_text_align(c, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(c, m ? MX1 : MX0, MY + MH - 118);
}

static lv_obj_t * create(void)
{
    lv_obj_t * scr = lv_obj_create(NULL);
    ui_style_screen(scr);
    lv_obj_set_style_bg_color(scr, UI_COL(0x2A2826), 0);
    paint();
    bake_ticks(scr);
    ui_backdrop_commit(ui_backdrop_create(scr));

    v.source = ui_label(scr, &ui_font_inter_22_med, 0xE8DCC6, "");
    lv_obj_set_style_text_letter_space(v.source, 4, 0);
    lv_obj_set_pos(v.source, 52, 38);
    v.title = ui_label(scr, &ui_font_playfair_it_28, 0xC9B898, "");
    lv_obj_align(v.title, LV_ALIGN_TOP_RIGHT, -52, 34);

    for(int m = 0; m < 2; m++) {
        /* the needle goes below the meter's edge: clipped by the parent */
        lv_obj_t * box = lv_obj_create(scr);
        ui_obj_reset(box);
        lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
        draw_scale(scr, m);
        lv_obj_set_pos(box, m ? MX1 : MX0, MY);
        lv_obj_set_size(box, MW, MH);
        lv_obj_move_foreground(box);
        v.needle[m] = lv_line_create(box);
        lv_obj_set_style_line_width(v.needle[m], 4, 0);
        lv_obj_set_style_line_color(v.needle[m], UI_COL(0x17100A), 0);
        ui_plain_rect(box, MW / 2 - 60, MH - 30, 120, 30, 0x17120E);
        ui_drag_area(scr, (m ? MX1 : MX0) + 60, MY, MW - 120, MH);
        v.shown[m] = -1;
    }

    static const ui_btn_look_t metal = { 0x3A3835, 0x8E2A1E, 0xEDE3D0, 0xFFF0E0, 0x6A655C, 10 };
    const int32_t y = 460, h = 92;
    ui_act_step(ui_face_button(scr, &metal, 52, y, 130, h, "\xE2\x88\x92", &ui_font_inter_40_light), -1);
    v.value = ui_label(scr, &ui_font_inter_80_light, 0xF3E7D0, "");
    lv_obj_set_width(v.value, 170);
    lv_obj_set_style_text_align(v.value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(v.value, 182, y + (h - lv_font_get_line_height(&ui_font_inter_80_light)) / 2 + 4);
    ui_act_step(ui_face_button(scr, &metal, 352, y, 130, h, "+", &ui_font_inter_40_light), 1);
    const lv_font_t * f = &ui_font_inter_20;
    const int32_t w = 108;
    int32_t x = UI_W - 52 - 4 * w - 3 * 12;
    v.mute = ui_face_button(scr, &metal, x, y, w, h, "Mute", f);            x += w + 12;
    ui_act_mute(v.mute);
    ui_act_sources(ui_face_button(scr, &metal, x, y, w, h, "Izvor", f));    x += w + 12;
    ui_act_records(ui_face_button(scr, &metal, x, y, w, h, "Ploča", f));    x += w + 12;
    lv_obj_t * g = ui_face_button(scr, &metal, x, y, w, h, LV_SYMBOL_SETTINGS, &lv_font_montserrat_24);
    ui_act_settings(g);
    return scr;
}

static void refresh(uint32_t what)
{
    const amp_state_t * st = amp_hal_get_state();
    if(what & (UI_REFRESH_VOLUME | UI_REFRESH_MUTE | UI_REFRESH_TONE)) {
        int32_t lr[2];
        ui_level_lr(&lr[0], &lr[1]);
        for(int m = 0; m < 2; m++) {
            if(lr[m] == v.shown[m]) continue;
            v.shown[m] = lr[m];
            for(int i = 0; i < 2; i++) {
                float x, y;
                polar(m, (float)lr[m], i ? R_NEEDLE : 60, &x, &y);
                v.pts[m][i].x = (lv_value_precise_t)(x - (m ? MX1 : MX0));
                v.pts[m][i].y = (lv_value_precise_t)(y - MY);
            }
            lv_line_set_points(v.needle[m], v.pts[m], 2);
        }
    }
    if(what & UI_REFRESH_VOLUME) lv_label_set_text_fmt(v.value, "%d", (int)st->volume);
    if(what & UI_REFRESH_MUTE) {
        lv_obj_set_state(v.mute, LV_STATE_CHECKED, st->muted);
        lv_obj_set_style_text_opa(v.value, st->muted ? LV_OPA_40 : LV_OPA_COVER, 0);
    }
    if(what & (UI_REFRESH_SOURCE | UI_REFRESH_RECORD)) {
        lv_label_set_text(v.source, ui_source_name());
        lv_label_set_text(v.title, ui_now_title());
    }
}

const ui_face_t ui_face_vu = { "VU metri", 0x35322F, 0xF0D8A4, 0xB3261A, create, refresh };
