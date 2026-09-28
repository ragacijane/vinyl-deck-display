/**
 * ui_main.c - glavni ekran: omot + vinil, podaci o ploci, izvor, jacina, mute
 *
 * Raspored (800 x 480):
 *   gore levo   izvor (Phono)              gore desno  sazetak tona + podesavanja
 *   levo        omot 300x300, vinil izviruje iz omota, dugme za izbor ploce
 *   desno gore  nadnaslov, naziv albuma, izvodjac, meta podaci
 *   desno dole  analogna skala + luk jacine, -, +, mute
 */
#include "ui_internal.h"

#include <stdio.h>

LV_IMAGE_DECLARE(img_vinyl);
LV_IMAGE_DECLARE(img_glow);

#define COVER_X        36
#define COVER_Y        92
#define COVER_SIZE     300
#define VINYL_OUT      86      /* koliko vinil izviruje iz omota */
#define COL_X          452
#define COL_W          316
#define VOL_BOX        196
#define VOL_X          COL_X
#define VOL_Y          252
#define ARC_SIZE       164

static struct {
    lv_obj_t * scr;
    lv_obj_t * glow;
    lv_obj_t * vinyl;
    lv_obj_t * vinyl_label;
    lv_obj_t * cover;
    lv_obj_t * bt_panel;
    lv_obj_t * btn_record;
    lv_obj_t * record_hint;

    lv_obj_t * src_chip;
    lv_obj_t * src_dot;
    lv_obj_t * src_name;
    lv_obj_t * src_sub;
    lv_obj_t * src_tag;
    lv_obj_t * tone_summary;

    lv_obj_t * info;
    lv_obj_t * overline;
    lv_obj_t * title;
    lv_obj_t * artist;
    lv_obj_t * meta;

    lv_obj_t * arc;
    lv_obj_t * vol_value;
    lv_obj_t * vol_caption;
    lv_obj_t * btn_mute;
    lv_obj_t * mute_icon;
    lv_obj_t * mute_text;
} m;

/* ================================================================ dogadjaji */

static void set_volume(int32_t v)
{
    amp_hal_set_volume(v);
    /* Pomeranje jacine NE ukida mute automatski - to je odluka za hardver
     * (vidi README: "Otvorena pitanja"). */
    ui_notify(UI_REFRESH_VOLUME, false);
}

static void arc_cb(lv_event_t * e)
{
    set_volume(lv_arc_get_value(lv_event_get_target(e)));
}

static void step_cb(lv_event_t * e)
{
    int32_t step = (int32_t)(intptr_t)lv_event_get_user_data(e);
    set_volume(amp_hal_get_state()->volume + step);
}

static void mute_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    amp_hal_set_mute(!amp_hal_get_state()->muted);
    ui_notify(UI_REFRESH_MUTE, true);
}

static void open_settings_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    ui_show_settings(true);
}

static void open_records_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    if(amp_hal_get_state()->source == AMP_SOURCE_PHONO) ui_record_picker_open(m.scr);
}

static void open_sources_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    ui_source_picker_open(m.scr);
}

/* ================================================================ animacije */

static void anim_x_cb(void * obj, int32_t v)   { lv_obj_set_x(obj, v); }
static void anim_opa_cb(void * obj, int32_t v) { lv_obj_set_style_opa(obj, (lv_opa_t)v, 0); }

static void animate_record_in(void)
{
    lv_anim_t a;
    /* vinil "izlazi" iz omota */
    lv_anim_init(&a);
    lv_anim_set_var(&a, m.vinyl);
    lv_anim_set_exec_cb(&a, anim_x_cb);
    lv_anim_set_values(&a, COVER_X + 8, COVER_X + VINYL_OUT);
    lv_anim_set_duration(&a, 700);
    lv_anim_set_delay(&a, 120);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);

    /* omot i tekst se pojavljuju */
    lv_obj_t * fade[] = { m.cover, m.info };
    for(size_t i = 0; i < sizeof(fade) / sizeof(fade[0]); i++) {
        lv_anim_init(&a);
        lv_anim_set_var(&a, fade[i]);
        lv_anim_set_exec_cb(&a, anim_opa_cb);
        lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
        lv_anim_set_duration(&a, 350);
        lv_anim_set_delay(&a, i * 80);
        lv_anim_start(&a);
    }
}

/* ================================================================ izrada */

static void create_hero(lv_obj_t * scr)
{
    /* ambijentalni sjaj u boji ploce iza omota (A8 slika, boja kroz recolor) */
    m.glow = lv_image_create(scr);
    lv_image_set_src(m.glow, &img_glow);
    /* slika je 320x320, prikazuje se 2x uvecana (sjaj je mutan, pa uvecanje ne smeta) */
    lv_image_set_scale(m.glow, 512);
    lv_obj_set_pos(m.glow, COVER_X + COVER_SIZE / 2 + 40 - 160, COVER_Y + COVER_SIZE / 2 - 160);
    lv_obj_remove_flag(m.glow, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_recolor_opa(m.glow, LV_OPA_COVER, 0);
    lv_obj_set_style_image_opa(m.glow, 190, 0);

    /* vinil */
    m.vinyl = lv_image_create(scr);
    lv_image_set_src(m.vinyl, &img_vinyl);
    lv_obj_set_pos(m.vinyl, COVER_X + VINYL_OUT, COVER_Y);

    m.vinyl_label = lv_obj_create(m.vinyl);
    ui_obj_reset(m.vinyl_label);
    lv_obj_set_size(m.vinyl_label, 104, 104);
    lv_obj_center(m.vinyl_label);
    lv_obj_set_style_radius(m.vinyl_label, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(m.vinyl_label, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m.vinyl_label, 2, 0);
    lv_obj_set_style_border_color(m.vinyl_label, lv_color_black(), 0);
    lv_obj_set_style_border_opa(m.vinyl_label, LV_OPA_30, 0);

    lv_obj_t * ring = lv_obj_create(m.vinyl_label);
    ui_obj_reset(ring);
    lv_obj_set_size(ring, 70, 70);
    lv_obj_center(ring);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ring, 1, 0);
    lv_obj_set_style_border_color(ring, lv_color_black(), 0);
    lv_obj_set_style_border_opa(ring, LV_OPA_20, 0);

    lv_obj_t * hole = lv_obj_create(m.vinyl_label);
    ui_obj_reset(hole);
    lv_obj_set_size(hole, 10, 10);
    lv_obj_center(hole);
    lv_obj_set_style_radius(hole, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(hole, UI_COL(0x0A0807), 0);
    lv_obj_set_style_bg_opa(hole, LV_OPA_COVER, 0);

    /* omot */
    m.cover = lv_image_create(scr);
    lv_obj_set_pos(m.cover, COVER_X, COVER_Y);
    lv_obj_set_size(m.cover, COVER_SIZE, COVER_SIZE);
    lv_obj_set_style_radius(m.cover, 3, 0);
    lv_obj_set_style_clip_corner(m.cover, true, 0);
    lv_obj_set_style_shadow_width(m.cover, 40, 0);
    lv_obj_set_style_shadow_offset_y(m.cover, 14, 0);
    lv_obj_set_style_shadow_opa(m.cover, LV_OPA_50, 0);
    lv_obj_set_style_shadow_color(m.cover, lv_color_black(), 0);
    lv_obj_add_flag(m.cover, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(m.cover, open_records_cb, LV_EVENT_CLICKED, NULL);

    /* panel koji zamenjuje omot kad je izabran Bluetooth (demo) */
    m.bt_panel = lv_obj_create(scr);
    ui_obj_reset(m.bt_panel);
    lv_obj_set_pos(m.bt_panel, COVER_X, COVER_Y);
    lv_obj_set_size(m.bt_panel, COVER_SIZE, COVER_SIZE);
    lv_obj_set_style_radius(m.bt_panel, 6, 0);
    lv_obj_set_style_bg_color(m.bt_panel, UI_COL(0x18202E), 0);
    lv_obj_set_style_bg_grad_color(m.bt_panel, UI_COL(0x0C0F16), 0);
    lv_obj_set_style_bg_grad_dir(m.bt_panel, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(m.bt_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(m.bt_panel, UI_COL(0x2C3B55), 0);
    lv_obj_set_style_border_width(m.bt_panel, 1, 0);

    /* Bluetooth runa nacrtana linijama */
    static const lv_point_precise_t rune[] = {
        {0, 30}, {60, 90}, {30, 120}, {30, 0}, {60, 30}, {0, 90}
    };
    lv_obj_t * bt = lv_line_create(m.bt_panel);
    lv_line_set_points(bt, rune, 6);
    lv_obj_set_style_line_width(bt, 7, 0);
    lv_obj_set_style_line_rounded(bt, true, 0);
    lv_obj_set_style_line_color(bt, UI_COL(UI_C_DEMO), 0);
    lv_obj_align(bt, LV_ALIGN_CENTER, 0, -24);

    lv_obj_t * btl = ui_label(m.bt_panel, &ui_font_inter_13, UI_C_TEXT_3, "Nema omota za ovaj izvor");
    lv_obj_align(btl, LV_ALIGN_BOTTOM_MID, 0, -28);

    /* izbor ploce ispod omota */
    m.btn_record = ui_pill_button(scr, LV_SYMBOL_LIST, "Promeni ploču");
    lv_obj_set_pos(m.btn_record, COVER_X, COVER_Y + COVER_SIZE + 22);
    lv_obj_add_event_cb(m.btn_record, open_records_cb, LV_EVENT_CLICKED, NULL);

    m.record_hint = ui_label(scr, &ui_font_inter_13, UI_C_TEXT_3, "Ručni izbor ploče\n(simulacija)");
    lv_obj_set_style_text_line_space(m.record_hint, 2, 0);
    lv_obj_align_to(m.record_hint, m.btn_record, LV_ALIGN_OUT_RIGHT_MID, 16, 0);
}

static void create_top_bar(lv_obj_t * scr)
{
    /* izvor */
    m.src_chip = lv_button_create(scr);
    lv_obj_remove_style_all(m.src_chip);
    lv_obj_set_pos(m.src_chip, COVER_X - 4, 22);
    lv_obj_set_size(m.src_chip, LV_SIZE_CONTENT, 44);
    lv_obj_set_style_pad_hor(m.src_chip, 14, 0);
    lv_obj_set_style_radius(m.src_chip, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(m.src_chip, UI_COL(UI_C_PANEL_HI), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(m.src_chip, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_flex_flow(m.src_chip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m.src_chip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(m.src_chip, 10, 0);
    lv_obj_add_event_cb(m.src_chip, open_sources_cb, LV_EVENT_CLICKED, NULL);

    m.src_dot = lv_obj_create(m.src_chip);
    ui_obj_reset(m.src_dot);
    lv_obj_set_size(m.src_dot, 8, 8);
    lv_obj_set_style_radius(m.src_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(m.src_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_shadow_width(m.src_dot, 10, 0);
    lv_obj_set_style_shadow_opa(m.src_dot, LV_OPA_60, 0);

    m.src_name = ui_label(m.src_chip, &ui_font_inter_18_med, UI_C_TEXT, "PHONO");
    lv_obj_set_style_text_letter_space(m.src_name, 3, 0);
    m.src_sub = ui_label(m.src_chip, &ui_font_inter_16, UI_C_TEXT_2, "Gramofon");
    m.src_tag = ui_demo_tag(m.src_chip);
    ui_icon(m.src_chip, LV_SYMBOL_DOWN, &lv_font_montserrat_14, UI_C_TEXT_3);

    /* podesavanja - diskretno */
    lv_obj_t * gear = lv_button_create(scr);
    lv_obj_remove_style_all(gear);
    lv_obj_set_size(gear, 48, 48);
    lv_obj_align(gear, LV_ALIGN_TOP_RIGHT, -20, 20);
    lv_obj_set_style_radius(gear, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(gear, UI_COL(UI_C_PANEL_HI), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(gear, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_t * gi = ui_icon(gear, LV_SYMBOL_SETTINGS, &lv_font_montserrat_20, UI_C_TEXT_3);
    lv_obj_center(gi);
    lv_obj_add_event_cb(gear, open_settings_cb, LV_EVENT_CLICKED, NULL);

    /* sazetak tona - klik vodi u podesavanja */
    m.tone_summary = ui_label(scr, &ui_font_inter_13, UI_C_TEXT_3, "");
    lv_obj_set_style_text_letter_space(m.tone_summary, 1, 0);
    lv_obj_align(m.tone_summary, LV_ALIGN_TOP_RIGHT, -76, 37);
    lv_obj_add_flag(m.tone_summary, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(m.tone_summary, 14);
    lv_obj_add_event_cb(m.tone_summary, open_settings_cb, LV_EVENT_CLICKED, NULL);
}

static void create_info(lv_obj_t * scr)
{
    m.info = lv_obj_create(scr);
    ui_obj_reset(m.info);
    lv_obj_set_pos(m.info, COL_X, COVER_Y - 2);
    lv_obj_set_size(m.info, COL_W, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(m.info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m.info, 4, 0);

    m.overline = ui_overline(m.info, UI_C_ACCENT, "NA GRAMOFONU");
    lv_obj_set_style_pad_bottom(m.overline, 6, 0);

    m.title = ui_label(m.info, &ui_font_playfair_40, UI_C_TEXT, "");
    lv_obj_set_width(m.title, COL_W);
    ui_label_single_line(m.title);

    m.artist = ui_label(m.info, &ui_font_playfair_it_22, UI_C_TEXT_2, "");
    lv_obj_set_width(m.artist, COL_W);
    ui_label_single_line(m.artist);

    m.meta = ui_label(m.info, &ui_font_inter_13, UI_C_TEXT_3, "");
    lv_obj_set_style_text_letter_space(m.meta, 1, 0);
    lv_obj_set_style_pad_top(m.meta, 8, 0);
}

static void create_volume(lv_obj_t * scr)
{
    lv_obj_t * box = lv_obj_create(scr);
    ui_obj_reset(box);
    lv_obj_set_pos(box, VOL_X, VOL_Y);
    lv_obj_set_size(box, VOL_BOX, VOL_BOX);

    /* analogna skala (podeoci) oko luka */
    lv_obj_t * scale = lv_scale_create(box);
    lv_obj_set_size(scale, VOL_BOX, VOL_BOX);
    lv_obj_center(scale);
    lv_scale_set_mode(scale, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_range(scale, 0, 100);
    lv_scale_set_total_tick_count(scale, 41);
    lv_scale_set_major_tick_every(scale, 10);
    lv_scale_set_label_show(scale, false);
    lv_scale_set_angle_range(scale, 270);
    lv_scale_set_rotation(scale, 135);
    lv_obj_set_style_bg_opa(scale, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(scale, 0, 0);
    lv_obj_set_style_arc_width(scale, 0, 0);
    lv_obj_set_style_length(scale, 5, LV_PART_ITEMS);
    lv_obj_set_style_line_width(scale, 1, LV_PART_ITEMS);
    lv_obj_set_style_line_color(scale, UI_COL(0x4A3C31), LV_PART_ITEMS);
    lv_obj_set_style_length(scale, 10, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(scale, 2, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(scale, UI_COL(0x7A6553), LV_PART_INDICATOR);
    lv_obj_remove_flag(scale, LV_OBJ_FLAG_CLICKABLE);

    /* luk jacine */
    m.arc = lv_arc_create(box);
    lv_obj_set_size(m.arc, ARC_SIZE, ARC_SIZE);
    lv_obj_center(m.arc);
    lv_arc_set_bg_angles(m.arc, 135, 45);
    lv_arc_set_range(m.arc, AMP_VOLUME_MIN, AMP_VOLUME_MAX);
    lv_obj_set_style_pad_all(m.arc, 0, 0);
    lv_obj_set_style_arc_width(m.arc, 8, LV_PART_MAIN);
    lv_obj_set_style_arc_color(m.arc, UI_COL(UI_C_TRACK), LV_PART_MAIN);
    lv_obj_set_style_arc_width(m.arc, 8, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(m.arc, UI_COL(UI_C_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(m.arc, UI_COL(UI_C_TEXT), LV_PART_KNOB);
    lv_obj_set_style_pad_all(m.arc, 6, LV_PART_KNOB);
    lv_obj_set_style_shadow_width(m.arc, 12, LV_PART_KNOB);
    lv_obj_set_style_shadow_color(m.arc, lv_color_black(), LV_PART_KNOB);
    lv_obj_set_style_shadow_opa(m.arc, LV_OPA_60, LV_PART_KNOB);
    lv_obj_set_ext_click_area(m.arc, 16);
    lv_obj_add_event_cb(m.arc, arc_cb, LV_EVENT_VALUE_CHANGED, NULL);

    m.vol_value = ui_label(box, &ui_font_inter_64_light, UI_C_TEXT, "0");
    lv_obj_align(m.vol_value, LV_ALIGN_CENTER, 0, -8);
    m.vol_caption = ui_overline(box, UI_C_TEXT_3, "JAČINA");
    lv_obj_align(m.vol_caption, LV_ALIGN_CENTER, 0, 36);

    /* -, +, mute */
    const int32_t bx = VOL_X + VOL_BOX + 18;
    const int32_t cy = VOL_Y + VOL_BOX / 2;
    const int32_t bw = 768 - bx;           /* do desne margine */
    const int32_t sb = (bw - 10) / 2;

    lv_obj_t * minus = ui_round_button(scr, sb, "\xE2\x88\x92", &ui_font_inter_32_light);
    lv_obj_set_height(minus, 52);
    lv_obj_set_pos(minus, bx, cy - 62);
    lv_obj_add_event_cb(minus, step_cb, LV_EVENT_CLICKED, (void *)(intptr_t) - 1);
    lv_obj_add_event_cb(minus, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t) - 1);

    lv_obj_t * plus = ui_round_button(scr, sb, "+", &ui_font_inter_32_light);
    lv_obj_set_height(plus, 52);
    lv_obj_set_pos(plus, bx + sb + 10, cy - 62);
    lv_obj_add_event_cb(plus, step_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    lv_obj_add_event_cb(plus, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)1);

    m.btn_mute = ui_pill_button(scr, NULL, NULL);
    lv_obj_set_size(m.btn_mute, bw, 52);
    lv_obj_set_pos(m.btn_mute, bx, cy + 10);
    lv_obj_set_flex_align(m.btn_mute, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    m.mute_icon = ui_icon(m.btn_mute, LV_SYMBOL_MUTE, &lv_font_montserrat_16, UI_C_TEXT_2);
    m.mute_text = ui_label(m.btn_mute, &ui_font_inter_18_med, UI_C_TEXT, "Mute");
    lv_obj_add_event_cb(m.btn_mute, mute_cb, LV_EVENT_CLICKED, NULL);
}

lv_obj_t * ui_main_create(void)
{
    m.scr = lv_obj_create(NULL);
    ui_style_screen(m.scr);
    create_hero(m.scr);
    create_top_bar(m.scr);
    create_info(m.scr);
    create_volume(m.scr);
    return m.scr;
}

/* ================================================================ osvezavanje */

static void refresh_source_and_record(bool animate)
{
    const amp_state_t * st = amp_hal_get_state();
    bool phono = st->source == AMP_SOURCE_PHONO;

    lv_obj_set_style_bg_color(m.src_dot, UI_COL(phono ? UI_C_ACCENT : UI_C_DEMO), 0);
    lv_obj_set_style_shadow_color(m.src_dot, UI_COL(phono ? UI_C_ACCENT : UI_C_DEMO), 0);
    lv_label_set_text(m.src_name, phono ? "PHONO" : "BLUETOOTH");
    ui_set_hidden(m.src_sub, !phono);
    ui_set_hidden(m.src_tag, phono);

    ui_set_hidden(m.cover, !phono);
    ui_set_hidden(m.vinyl, !phono);
    ui_set_hidden(m.btn_record, !phono);
    ui_set_hidden(m.record_hint, !phono);
    ui_set_hidden(m.bt_panel, phono);

    if(phono) {
        const record_t * r = records_selected();
        lv_image_set_src(m.cover, r->cover);
        lv_obj_set_style_bg_color(m.vinyl_label, UI_COL(r->label), 0);
        lv_obj_set_style_image_recolor(m.glow, UI_COL(r->accent), 0);
        lv_obj_set_style_text_color(m.overline, UI_COL(UI_C_ACCENT), 0);
        lv_label_set_text(m.overline, "NA GRAMOFONU");
        lv_label_set_text(m.title, r->title);
        lv_label_set_text(m.artist, r->artist);
        lv_label_set_text(m.meta, r->meta);
        if(animate) animate_record_in();
    }
    else {
        lv_obj_set_style_image_recolor(m.glow, UI_COL(0x2F5A9A), 0);
        lv_obj_set_style_text_color(m.overline, UI_COL(UI_C_DEMO), 0);
        lv_label_set_text(m.overline, "DEMO IZVOR");
        lv_label_set_text(m.title, "Bluetooth");
        lv_label_set_text(m.artist, "Simulirani izvor");
        lv_label_set_text(m.meta, "Nije deo planiranog hardvera");
    }
}

static void refresh_volume(void)
{
    const amp_state_t * st = amp_hal_get_state();
    if(lv_arc_get_value(m.arc) != st->volume) lv_arc_set_value(m.arc, st->volume);
    lv_label_set_text_fmt(m.vol_value, "%d", (int)st->volume);
}

static void refresh_mute(void)
{
    bool muted = amp_hal_get_state()->muted;
    lv_obj_set_state(m.btn_mute, LV_STATE_CHECKED, muted);
    lv_obj_set_style_text_color(m.mute_icon, UI_COL(muted ? UI_C_MUTE : UI_C_TEXT_2), 0);
    lv_obj_set_style_text_color(m.mute_text, UI_COL(muted ? UI_C_MUTE : UI_C_TEXT), 0);
    lv_label_set_text(m.mute_icon, muted ? LV_SYMBOL_MUTE : LV_SYMBOL_VOLUME_MAX);
    lv_label_set_text(m.mute_text, muted ? "Utišano" : "Mute");

    lv_obj_set_style_arc_color(m.arc, UI_COL(muted ? 0x5A4C40 : UI_C_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_text_opa(m.vol_value, muted ? LV_OPA_40 : LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(m.vol_caption, UI_COL(muted ? UI_C_MUTE : UI_C_TEXT_3), 0);
    lv_label_set_text(m.vol_caption, muted ? "MUTE" : "JAČINA");
    lv_obj_align(m.vol_caption, LV_ALIGN_CENTER, 0, 36);
}

static void refresh_tone(void)
{
    const amp_state_t * st = amp_hal_get_state();
    char b[16], t[16], bal[16];
    ui_fmt_signed(b, sizeof b, st->bass_db, NULL);
    ui_fmt_signed(t, sizeof t, st->treble_db, NULL);
    ui_fmt_balance(bal, sizeof bal, st->balance, true);
    lv_label_set_text_fmt(m.tone_summary, "BAS %s   ·   VISOKI %s   ·   BALANS %s", b, t, bal);
    bool flat = st->bass_db == 0 && st->treble_db == 0 && st->balance == 0;
    lv_obj_set_style_text_color(m.tone_summary, UI_COL(flat ? UI_C_TEXT_3 : UI_C_TEXT_2), 0);
}

void ui_main_refresh(uint32_t what, bool animate)
{
    if(what & (UI_REFRESH_SOURCE | UI_REFRESH_RECORD)) refresh_source_and_record(animate);
    if(what & UI_REFRESH_VOLUME) refresh_volume();
    if(what & UI_REFRESH_MUTE) refresh_mute();
    if(what & UI_REFRESH_TONE) refresh_tone();
}
