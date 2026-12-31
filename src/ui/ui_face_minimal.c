/** ui_face_minimal.c - tema "Minimal": svetla, velika jacina citljiva iz daljine. */
#include "ui_face.h"

LV_FONT_DECLARE(ui_font_inter_300_xlight);      /* samo cifre */

#define BG   0xEFEAE1
#define INK  0x1C1B19
#define GREY 0x6F6A61
#define ORNG 0xE8591C

static struct {
    lv_obj_t * value, * source, * title, * slider, * mute;
} k;

static lv_obj_t * create(void)
{
    lv_obj_t * scr = lv_obj_create(NULL);
    ui_style_screen(scr);
    lv_obj_set_style_bg_color(scr, UI_COL(BG), 0);

    lv_obj_t * dot = ui_plain_rect(scr, 62, 50, 14, 14, ORNG);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    k.source = ui_label(scr, &ui_font_inter_22_med, INK, "");
    lv_obj_set_style_text_letter_space(k.source, 3, 0);
    lv_obj_set_pos(k.source, 92, 43);
    k.title = ui_label(scr, &ui_font_inter_20, GREY, "");
    lv_obj_set_pos(k.title, 92, 76);

    k.value = ui_label(scr, &ui_font_inter_300_xlight, INK, "");
    lv_obj_align(k.value, LV_ALIGN_TOP_MID, 0, 128);

    static const ui_btn_look_t flat = { 0xE2DCD0, ORNG, INK, 0xFFFFFF, 0xE2DCD0, 36 };
    const lv_font_t * f = &ui_font_inter_20;
    k.slider = ui_face_slider(scr, 72, 440, UI_W - 144, 0xD3CCBF, INK, ORNG);
    ui_act_step(ui_face_button(scr, &flat, 62, 494, 150, 72, "\xE2\x88\x92", &ui_font_inter_40_light), -1);
    ui_act_step(ui_face_button(scr, &flat, 226, 494, 150, 72, "+", &ui_font_inter_40_light), 1);
    k.mute = ui_face_button(scr, &flat, 437, 494, 150, 72, "Mute", f);
    ui_act_mute(k.mute);
    ui_act_sources(ui_face_button(scr, &flat, 648, 494, 150, 72, "Izvor", f));
    ui_act_records(ui_face_button(scr, &flat, 812, 494, 150, 72, "Ploča", f));
    lv_obj_t * gear = ui_face_button(scr, &flat, UI_W - 62 - 72, 34, 72, 72, LV_SYMBOL_SETTINGS, &lv_font_montserrat_24);
    ui_act_settings(gear);
    return scr;
}

static void refresh(uint32_t what, bool animate)
{
    LV_UNUSED(animate);
    const amp_state_t * st = amp_hal_get_state();
    if(what & UI_REFRESH_VOLUME) {
        lv_label_set_text_fmt(k.value, "%d", (int)st->volume);
        if(lv_slider_get_value(k.slider) != st->volume) lv_slider_set_value(k.slider, st->volume, LV_ANIM_OFF);
    }
    if(what & UI_REFRESH_MUTE) {
        lv_obj_set_state(k.mute, LV_STATE_CHECKED, st->muted);
        lv_obj_set_style_text_color(k.value, UI_COL(st->muted ? 0xC9C2B5 : INK), 0);
    }
    if(what & (UI_REFRESH_SOURCE | UI_REFRESH_RECORD)) {
        lv_label_set_text(k.source, ui_source_name());
        lv_label_set_text_fmt(k.title, "%s  ·  %s", ui_now_title(), ui_now_artist());
    }
}

const ui_face_t ui_face_minimal = { "Minimal", BG, INK, ORNG, create, refresh };
