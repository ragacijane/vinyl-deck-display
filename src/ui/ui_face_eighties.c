/** ui_face_eighties.c - "80s hi-fi" theme: black panel, glowing digits and bars.
 *  The bars show the SET volume per channel, not the music. */
#include "ui_face.h"

#define WX 52       /* display window */
#define WY 96
#define WW 920
#define WH 330
#define ON     0x3CF5D2
#define OFF    0x0C2A28
#define HOT    0xFF7A2E
#define HOT_OFF 0x2C1710
#define CELLS  40
#define BAR_X  430
#define BAR_W  494
#define BAR_H  46

#define DIGIT_W 88
#define DIGIT_H 180
#define DIGIT_STEP (DIGIT_W + 20)

static struct {
    lv_obj_t * digits, * bar[2], * title, * artist, * mute, * lbl_mute, * lbl_phono, * lbl_bt;
    int32_t level[2];
    int     shown[3];
} g;

static void rect(lv_layer_t * layer, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, int32_t radius)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = UI_COL(color);
    d.radius = radius;
    lv_area_t a = { x, y, x + w - 1, y + h - 1 };
    lv_draw_rect(layer, &d, &a);
}

/* three seven-segment digits; unlit segments stay faintly visible */
static void digits_cb(lv_event_t * e)
{
    static const uint8_t map[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
    lv_layer_t * layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target(e), &a);
    const amp_state_t * st = amp_hal_get_state();
    const int * d = g.shown;
    const uint32_t on = st->muted ? 0x1B6A60 : ON;
    const int32_t W = DIGIT_W, H = DIGIT_H, T = 17;
    for(int i = 0; i < 3; i++) {
        uint8_t m = d[i] < 0 ? 0 : map[d[i]];
        int32_t x = a.x1 + i * DIGIT_STEP, y = a.y1, half = (H - T) / 2;
        const int32_t seg[7][4] = {
            { x + T / 2 + 3, y, W - T - 6, T },                 /* a */
            { x + W - T, y + T / 2 + 3, T, half - 6 },          /* b */
            { x + W - T, y + half + T / 2 + 3, T, half - 6 },   /* c */
            { x + T / 2 + 3, y + H - T, W - T - 6, T },         /* d */
            { x, y + half + T / 2 + 3, T, half - 6 },           /* e */
            { x, y + T / 2 + 3, T, half - 6 },                  /* f */
            { x + T / 2 + 3, y + half, W - T - 6, T },          /* g */
        };
        for(int s = 0; s < 7; s++)
            rect(layer, seg[s][0], seg[s][1], seg[s][2], seg[s][3], (m >> s) & 1 ? on : OFF, 7);
    }
}

static int32_t lit_cells(int32_t level) { return (level * CELLS + 50) / 100; }

static void bar_cb(lv_event_t * e)
{
    lv_layer_t * layer = lv_event_get_layer(e);
    int ch = (int)(intptr_t)lv_event_get_user_data(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target(e), &a);
    int32_t lit = lit_cells(g.level[ch]);
    for(int i = 0; i < CELLS; i++) {
        bool hot = i >= CELLS * 8 / 10;
        uint32_t c = i < lit ? (hot ? HOT : ON) : (hot ? HOT_OFF : OFF);
        int32_t x = a.x1 + BAR_W * i / CELLS;
        rect(layer, x, a.y1, BAR_W / CELLS - 3, BAR_H, c, 0);
    }
}

/* redraw only columns [from, to) of a custom object */
static void invalidate_part(lv_obj_t * o, int32_t from, int32_t to)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    a.x2 = a.x1 + to - 1;
    a.x1 += from;
    lv_obj_invalidate_area(o, &a);
}

static lv_obj_t * custom(lv_obj_t * scr, int32_t x, int32_t y, int32_t w, int32_t h, lv_event_cb_t cb, int ud)
{
    lv_obj_t * o = lv_obj_create(scr);
    ui_obj_reset(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_add_event_cb(o, cb, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)ud);
    return o;
}

static lv_obj_t * tag(lv_obj_t * scr, int32_t x, int32_t y, const char * text)
{
    lv_obj_t * l = ui_label(scr, &ui_font_inter_16, ON, text);
    lv_obj_set_style_text_letter_space(l, 3, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

static void paint(void)
{
    uint16_t * px = ui_backdrop_px();
    if(!px) return;
    for(int32_t y = 0; y < UI_H; y++) {
        int32_t b = ui_noise((uint32_t)y, 11) / 28;
        for(int32_t x = 0; x < UI_W; x++) {
            int32_t in = LV_MIN(LV_MIN(x - WX, WX + WW - 1 - x), LV_MIN(y - WY, WY + WH - 1 - y));
            if(in >= 0) {
                int32_t s = y % 4 == 0 ? 0 : 3;
                px[y * UI_W + x] = ui_px(x, y, 1, 9 + s, 10 + s);
            }
            else if(in >= -6) px[y * UI_W + x] = ui_px(x, y, 58, 60, 64);
            else {
                int32_t v = 25 + b + (y < 3 ? 40 : 0);
                px[y * UI_W + x] = ui_px(x, y, v, v, v + 2);
            }
        }
    }
}

static lv_obj_t * create(void)
{
    lv_obj_t * scr = lv_obj_create(NULL);
    ui_style_screen(scr);
    lv_obj_set_style_bg_color(scr, UI_COL(0x1B1B1D), 0);
    paint();
    ui_backdrop_commit(ui_backdrop_create(scr));

    lv_obj_t * brand = ui_label(scr, &ui_font_inter_22_med, 0xD6D8DC, "STEREO AMPLIFIER");
    lv_obj_set_style_text_letter_space(brand, 8, 0);
    lv_obj_set_pos(brand, 52, 36);

    tag(scr, 84, 116, "JAČINA");
    g.digits = custom(scr, 84, 152, 2 * DIGIT_STEP + DIGIT_W, DIGIT_H, digits_cb, 0);
    g.lbl_mute = tag(scr, 84, 372, "MUTE");
    g.lbl_phono = tag(scr, 190, 372, "PHONO");
    g.lbl_bt = tag(scr, 305, 372, "BT");

    g.title = ui_label(scr, &ui_font_inter_28, ON, "");
    lv_obj_set_width(g.title, BAR_W);
    ui_label_single_line(g.title);
    lv_obj_set_pos(g.title, BAR_X, 112);
    g.artist = ui_label(scr, &ui_font_inter_20, 0x25A893, "");
    lv_obj_set_width(g.artist, BAR_W);
    ui_label_single_line(g.artist);
    lv_obj_set_pos(g.artist, BAR_X, 154);
    for(int i = 0; i < 2; i++) {
        tag(scr, BAR_X - 21, 226 + i * 66, i ? "D" : "L");
        g.bar[i] = custom(scr, BAR_X, 212 + i * 66, BAR_W, BAR_H, bar_cb, i);
        g.level[i] = 0;
    }
    for(int i = 0; i <= 5; i++) {
        lv_obj_t * l = ui_label(scr, &ui_font_inter_16, 0x25A893, "");
        lv_label_set_text_fmt(l, "%d", i * 20);
        lv_obj_set_width(l, 50);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l, BAR_X + BAR_W * i / 5 - 25, 338);
    }
    ui_drag_area(scr, BAR_X, 205, BAR_W, 125);

    static const ui_btn_look_t key = { 0x2B2C30, 0x14403A, 0xD6D8DC, ON, 0x55585E, 4 };
    const lv_font_t * f = &ui_font_inter_20;
    const int32_t y = 466, h = 84, gap = 14, w = (WW - 5 * 14) / 6;
    int32_t x = WX;
    ui_act_step(ui_face_button(scr, &key, x, y, w, h, "\xE2\x88\x92", &ui_font_inter_40_light), -1); x += w + gap;
    ui_act_step(ui_face_button(scr, &key, x, y, w, h, "+", &ui_font_inter_40_light), 1);             x += w + gap;
    g.mute = ui_face_button(scr, &key, x, y, w, h, "MUTE", f);                                       x += w + gap;
    ui_act_mute(g.mute);
    ui_act_sources(ui_face_button(scr, &key, x, y, w, h, "IZVOR", f));                               x += w + gap;
    ui_act_records(ui_face_button(scr, &key, x, y, w, h, "PLOČA", f));                               x += w + gap;
    ui_act_settings(ui_face_button(scr, &key, x, y, w, h, "TON", f));
    return scr;
}

static void refresh(uint32_t what)
{
    const amp_state_t * st = amp_hal_get_state();
    if(what & UI_REFRESH_VOLUME) {
        const int32_t vol = st->volume;
        const int d[3] = { vol >= 100 ? 1 : -1, vol >= 10 ? (int)(vol / 10 % 10) : -1, (int)(vol % 10) };
        for(int i = 0; i < 3; i++) {
            if(d[i] == g.shown[i]) continue;
            g.shown[i] = d[i];
            invalidate_part(g.digits, i * DIGIT_STEP, i * DIGIT_STEP + DIGIT_W);
        }
    }
    if(what & UI_REFRESH_MUTE) lv_obj_invalidate(g.digits);
    if(what & (UI_REFRESH_VOLUME | UI_REFRESH_MUTE | UI_REFRESH_TONE)) {
        int32_t lr[2];
        ui_level_lr(&lr[0], &lr[1]);
        for(int i = 0; i < 2; i++) {
            if(lr[i] == g.level[i]) continue;
            const int32_t was = lit_cells(g.level[i]), now = lit_cells(lr[i]);
            g.level[i] = lr[i];
            if(was != now)
                invalidate_part(g.bar[i], BAR_W * LV_MIN(was, now) / CELLS, BAR_W * LV_MAX(was, now) / CELLS);
        }
    }
    if(what & UI_REFRESH_MUTE) {
        lv_obj_set_state(g.mute, LV_STATE_CHECKED, st->muted);
        lv_obj_set_style_text_color(g.lbl_mute, UI_COL(st->muted ? HOT : 0x12423D), 0);
    }
    if(what & (UI_REFRESH_SOURCE | UI_REFRESH_RECORD)) {
        bool ph = st->source == AMP_SOURCE_PHONO;
        lv_obj_set_style_text_color(g.lbl_phono, UI_COL(ph ? ON : 0x12423D), 0);
        lv_obj_set_style_text_color(g.lbl_bt, UI_COL(ph ? 0x12423D : ON), 0);
        lv_label_set_text(g.title, ui_now_title());
        lv_label_set_text(g.artist, ui_now_artist());
    }
}

const ui_face_t ui_face_eighties = { "Hi-fi 80-ih", 0x101416, ON, HOT, create, refresh };
