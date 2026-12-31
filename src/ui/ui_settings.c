/**
 * ui_settings.c - podesavanje tona: bas, visoki tonovi, balans
 *
 * Gornja kartica prikazuje priblizni frekvencijski odziv (bas i visoki
 * kao "shelving" filteri) i menja se uzivo dok se pomeraju klizaci.
 * Stvarne prelomne frekvencije zavise od cipa/kola za ton.
 */
#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

#define CARD_X      52
#define CARD_W      920
#define CURVE_Y     105
#define CURVE_H     220
#define PLOT_L      80          /* unutar kartice */
#define PLOT_R      (CARD_W - 35)
#define PLOT_T      42
#define PLOT_B      (CURVE_H - 42)
#define PLOT_DB     12.0f       /* opseg prikaza +-12 dB */
#define N_PTS       72
#define F_MIN       20.0f
#define F_MAX       20000.0f
#define BASS_FC     150.0f      /* pretpostavka za prikaz */
#define TREBLE_FC   4000.0f

typedef enum { CTL_BASS, CTL_TREBLE, CTL_BALANCE, CTL_COUNT } ctl_t;

static struct {
    lv_obj_t * scr;
    lv_obj_t * curve;
    lv_point_precise_t pts[N_PTS];
    lv_obj_t * slider[CTL_COUNT];
    lv_obj_t * value[CTL_COUNT];
    lv_obj_t * bal_l;
    lv_obj_t * bal_r;
} s;

/* ================================================================ racun */

static float freq_to_x(float f)
{
    float t = (log10f(f) - log10f(F_MIN)) / (log10f(F_MAX) - log10f(F_MIN));
    return PLOT_L + t * (PLOT_R - PLOT_L);
}

static float db_to_y(float db)
{
    float mid = (PLOT_T + PLOT_B) / 2.0f;
    return mid - db / PLOT_DB * (PLOT_B - PLOT_T) / 2.0f;
}

static void update_curve(void)
{
    const amp_state_t * st = amp_hal_get_state();
    for(int i = 0; i < N_PTS; i++) {
        float t = (float)i / (N_PTS - 1);
        float f = powf(10.0f, log10f(F_MIN) + t * (log10f(F_MAX) - log10f(F_MIN)));
        float xb = (f / BASS_FC) * (f / BASS_FC);
        float xt = (f / TREBLE_FC) * (f / TREBLE_FC);
        float db = st->bass_db / (1.0f + xb) + st->treble_db * xt / (1.0f + xt);
        s.pts[i].x = (lv_value_precise_t)freq_to_x(f);
        s.pts[i].y = (lv_value_precise_t)db_to_y(db);
    }
    lv_line_set_points(s.curve, s.pts, N_PTS);
}

/* ================================================================ dogadjaji */

static void slider_cb(lv_event_t * e)
{
    ctl_t c = (ctl_t)(intptr_t)lv_event_get_user_data(e);
    int32_t v = lv_slider_get_value(lv_event_get_target(e));
    switch(c) {
        case CTL_BASS:    amp_hal_set_bass(v); break;
        case CTL_TREBLE:  amp_hal_set_treble(v); break;
        case CTL_BALANCE: amp_hal_set_balance(v); break;
        default: break;
    }
    ui_notify(UI_REFRESH_TONE, false);
}

static void back_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    ui_show_main();
}

static void flat_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    amp_hal_set_bass(0);
    amp_hal_set_treble(0);
    amp_hal_set_balance(0);
    ui_notify(UI_REFRESH_TONE, false);
}

static void theme_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    ui_theme_picker_open(s.scr);
}

/* ================================================================ izrada */

static lv_obj_t * card(lv_obj_t * parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t * c = lv_obj_create(parent);
    ui_obj_reset(c);
    lv_obj_set_pos(c, x, y);
    lv_obj_set_size(c, w, h);
    lv_obj_set_style_radius(c, 18, 0);
    lv_obj_set_style_bg_color(c, UI_COL(UI_C_PANEL), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(c, UI_COL(UI_C_LINE), 0);
    lv_obj_set_style_border_width(c, 1, 0);
    return c;
}

static void hline(lv_obj_t * parent, lv_point_precise_t * p, uint32_t color, bool dashed)
{
    lv_obj_t * l = lv_line_create(parent);
    lv_line_set_points(l, p, 2);
    lv_obj_set_style_line_color(l, UI_COL(color), 0);
    lv_obj_set_style_line_width(l, 1, 0);
    if(dashed) {
        lv_obj_set_style_line_dash_width(l, 5, 0);
        lv_obj_set_style_line_dash_gap(l, 5, 0);
    }
}

static void create_curve_card(lv_obj_t * scr)
{
    lv_obj_t * c = card(scr, CARD_X, CURVE_Y, CARD_W, CURVE_H);

    lv_obj_t * t = ui_overline(c, UI_C_TEXT_3, "FREKVENCIJSKI ODZIV");
    lv_obj_set_pos(t, 25, 15);
    lv_obj_t * sim = ui_label(c, &ui_font_inter_16, UI_C_TEXT_3, "približan prikaz · simulirano stanje");
    lv_obj_align(sim, LV_ALIGN_TOP_RIGHT, -25, 15);

    /* mreza: 0 dB, +-10 dB i dekade */
    static lv_point_precise_t grid[5][2];
    const float dbs[] = { 0, 10, -10 };
    for(int i = 0; i < 3; i++) {
        grid[i][0].x = PLOT_L;  grid[i][0].y = db_to_y(dbs[i]);
        grid[i][1].x = PLOT_R;  grid[i][1].y = db_to_y(dbs[i]);
        hline(c, grid[i], i == 0 ? 0x5A4A3C : 0x2E251E, i != 0);
        char buf[12];
        ui_fmt_signed(buf, sizeof buf, (int32_t)dbs[i], NULL);
        lv_obj_t * l = ui_label(c, &ui_font_inter_16, UI_C_TEXT_3, buf);
        lv_obj_set_width(l, 50);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(l, PLOT_L - 63, (int32_t)db_to_y(dbs[i]) - 10);
    }
    static lv_point_precise_t vgrid[3][2];
    const float fs[] = { 100, 1000, 10000 };
    const char * fl[] = { "100 Hz", "1 kHz", "10 kHz" };
    for(int i = 0; i < 3; i++) {
        float x = freq_to_x(fs[i]);
        vgrid[i][0].x = x; vgrid[i][0].y = PLOT_T - 4;
        vgrid[i][1].x = x; vgrid[i][1].y = PLOT_B + 4;
        hline(c, vgrid[i], 0x2E251E, false);
        lv_obj_t * l = ui_label(c, &ui_font_inter_16, UI_C_TEXT_3, fl[i]);
        lv_obj_update_layout(l);
        lv_obj_set_pos(l, (int32_t)x - lv_obj_get_width(l) / 2, PLOT_B + 13);
    }
    (void)grid;

    s.curve = lv_line_create(c);
    lv_obj_set_style_line_width(s.curve, 4, 0);
    lv_obj_set_style_line_rounded(s.curve, true, 0);
    lv_obj_set_style_line_color(s.curve, UI_COL(UI_C_ACCENT), 0);
    update_curve();
}

static void create_control(lv_obj_t * scr, ctl_t ctl, int32_t x, const char * name,
                           const char * hint, const char * lo, const char * hi,
                           int32_t min, int32_t max)
{
    const int32_t w = (CARD_W - 2 * 20) / 3;
    lv_obj_t * c = card(scr, x, CURVE_Y + CURVE_H + 20, w, 600 - (CURVE_Y + CURVE_H + 20) - 30);

    lv_obj_t * t = ui_overline(c, UI_C_TEXT_2, name);
    lv_obj_set_pos(t, 25, 20);

    s.value[ctl] = ui_label(c, &ui_font_inter_40_light, UI_C_TEXT, "0");
    lv_obj_set_pos(s.value[ctl], 23, 48);

    lv_obj_t * h = ui_label(c, &ui_font_inter_16, UI_C_TEXT_3, hint);
    lv_obj_set_pos(h, 25, 100);

    lv_obj_t * sl = lv_slider_create(c);
    s.slider[ctl] = sl;
    lv_slider_set_range(sl, min, max);
    lv_slider_set_mode(sl, LV_SLIDER_MODE_SYMMETRICAL);
    lv_obj_set_size(sl, w - 70, 8);
    lv_obj_align(sl, LV_ALIGN_BOTTOM_MID, 0, -58);
    lv_obj_set_ext_click_area(sl, 25);
    lv_obj_set_style_bg_color(sl, UI_COL(UI_C_TRACK), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, UI_COL(UI_C_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, UI_COL(UI_C_TEXT), LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 11, LV_PART_KNOB);
    lv_obj_set_style_shadow_width(sl, 13, LV_PART_KNOB);
    lv_obj_set_style_shadow_color(sl, lv_color_black(), LV_PART_KNOB);
    lv_obj_set_style_shadow_opa(sl, LV_OPA_60, LV_PART_KNOB);
    lv_obj_add_event_cb(sl, slider_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)ctl);

    /* oznaka sredine (0) */
    lv_obj_t * mid = lv_obj_create(c);
    ui_obj_reset(mid);
    lv_obj_set_size(mid, 2, 15);
    lv_obj_set_style_bg_color(mid, UI_COL(0x6A5646), 0);
    lv_obj_set_style_bg_opa(mid, LV_OPA_COVER, 0);
    lv_obj_align_to(mid, sl, LV_ALIGN_OUT_BOTTOM_MID, 0, 13);

    lv_obj_t * l = ui_label(c, &ui_font_inter_16, UI_C_TEXT_3, lo);
    lv_obj_align_to(l, sl, LV_ALIGN_OUT_BOTTOM_LEFT, -5, 13);
    lv_obj_t * r = ui_label(c, &ui_font_inter_16, UI_C_TEXT_3, hi);
    lv_obj_align_to(r, sl, LV_ALIGN_OUT_BOTTOM_RIGHT, 5, 13);
    if(ctl == CTL_BALANCE) { s.bal_l = l; s.bal_r = r; }
}

lv_obj_t * ui_settings_create(void)
{
    s.scr = lv_obj_create(NULL);
    ui_style_screen(s.scr);

    lv_obj_t * back = ui_pill_button(s.scr, LV_SYMBOL_LEFT, "Nazad");
    lv_obj_set_pos(back, CARD_X, 28);
    lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t * title = ui_label(s.scr, &ui_font_playfair_32, UI_C_TEXT, "Podešavanje tona");
    lv_obj_align(title, LV_ALIGN_TOP_MID, -50, 35);

    lv_obj_t * flat = ui_pill_button(s.scr, LV_SYMBOL_REFRESH, "Ravno");
    lv_obj_align(flat, LV_ALIGN_TOP_RIGHT, -CARD_X, 28);
    lv_obj_add_event_cb(flat, flat_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t * theme = ui_pill_button(s.scr, LV_SYMBOL_IMAGE, "Tema");
    lv_obj_align_to(theme, flat, LV_ALIGN_OUT_LEFT_MID, -16, 0);
    lv_obj_add_event_cb(theme, theme_cb, LV_EVENT_CLICKED, NULL);

    create_curve_card(s.scr);

    const int32_t w = (CARD_W - 2 * 20) / 3;
    create_control(s.scr, CTL_BASS, CARD_X, "BAS", "ispod ~150 Hz",
                   "\xE2\x88\x92" "10", "+10", AMP_TONE_MIN_DB, AMP_TONE_MAX_DB);
    create_control(s.scr, CTL_TREBLE, CARD_X + w + 20, "VISOKI TONOVI", "iznad ~4 kHz",
                   "\xE2\x88\x92" "10", "+10", AMP_TONE_MIN_DB, AMP_TONE_MAX_DB);
    create_control(s.scr, CTL_BALANCE, CARD_X + 2 * (w + 20), "BALANS", "levo · desno",
                   "L", "D", AMP_BALANCE_MIN, AMP_BALANCE_MAX);
    return s.scr;
}

void ui_settings_refresh(void)
{
    const amp_state_t * st = amp_hal_get_state();
    const int32_t vals[CTL_COUNT] = { st->bass_db, st->treble_db, st->balance };
    char buf[24];
    for(int i = 0; i < CTL_COUNT; i++) {
        if(lv_slider_get_value(s.slider[i]) != vals[i])
            lv_slider_set_value(s.slider[i], vals[i], LV_ANIM_OFF);
        if(i == CTL_BALANCE) ui_fmt_balance(buf, sizeof buf, vals[i], false);
        else ui_fmt_signed(buf, sizeof buf, vals[i], "dB");
        lv_label_set_text(s.value[i], buf);
        lv_obj_set_style_text_color(s.value[i], UI_COL(vals[i] ? UI_C_ACCENT : UI_C_TEXT), 0);
    }
    /* strana balansa koja je glasnija je istaknuta */
    lv_obj_set_style_text_color(s.bal_l, UI_COL(st->balance < 0 ? UI_C_ACCENT : UI_C_TEXT_3), 0);
    lv_obj_set_style_text_color(s.bal_r, UI_COL(st->balance > 0 ? UI_C_ACCENT : UI_C_TEXT_3), 0);
    update_curve();
}
