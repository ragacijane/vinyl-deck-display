/** ui_face.c - zajednicki delovi tema (vidi ui_face.h) */
#include "ui_face.h"

/* ================================================================ pozadina */

static uint16_t * s_px;
static lv_image_dsc_t s_dsc;

uint16_t * ui_backdrop_px(void)
{
    if(!s_px) {
        s_px = lv_malloc(UI_W * UI_H * 2);
        if(!s_px) LV_LOG_WARN("nema memorije za pozadinu");
    }
    return s_px;
}

lv_obj_t * ui_backdrop_create(lv_obj_t * scr)
{
    lv_obj_t * img = lv_image_create(scr);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    return img;
}

void ui_backdrop_commit(lv_obj_t * img)
{
    if(!s_px) return;
    s_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    s_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    s_dsc.header.w = UI_W;
    s_dsc.header.h = UI_H;
    s_dsc.header.stride = UI_W * 2;
    s_dsc.data_size = UI_W * UI_H * 2;
    s_dsc.data = (const uint8_t *)s_px;
    lv_image_cache_drop(&s_dsc);
    lv_image_set_src(img, &s_dsc);
    lv_obj_invalidate(img);
}

/* ================================================================ radnje */

static void set_volume(int32_t v)
{
    if(v == amp_hal_get_state()->volume) return;
    amp_hal_set_volume(v);
    ui_notify(UI_REFRESH_VOLUME, false);
}

static void step_cb(lv_event_t * e)
{
    set_volume(amp_hal_get_state()->volume + (int32_t)(intptr_t)lv_event_get_user_data(e));
}

static void mute_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    amp_hal_set_mute(!amp_hal_get_state()->muted);
    ui_notify(UI_REFRESH_MUTE, true);
}

static void sources_cb(lv_event_t * e)  { LV_UNUSED(e); ui_source_picker_open(lv_screen_active()); }
static void settings_cb(lv_event_t * e) { LV_UNUSED(e); ui_show_settings(); }

static void records_cb(lv_event_t * e)
{
    LV_UNUSED(e);
    if(amp_hal_get_state()->source == AMP_SOURCE_PHONO) ui_record_picker_open(lv_screen_active());
}

void ui_act_step(lv_obj_t * b, int32_t step)
{
    lv_obj_add_event_cb(b, step_cb, LV_EVENT_CLICKED, (void *)(intptr_t)step);
    lv_obj_add_event_cb(b, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)step);
}
void ui_act_mute(lv_obj_t * b)     { lv_obj_add_event_cb(b, mute_cb, LV_EVENT_CLICKED, NULL); }
void ui_act_sources(lv_obj_t * b)  { lv_obj_add_event_cb(b, sources_cb, LV_EVENT_CLICKED, NULL); }
void ui_act_records(lv_obj_t * b)  { lv_obj_add_event_cb(b, records_cb, LV_EVENT_CLICKED, NULL); }
void ui_act_settings(lv_obj_t * b) { lv_obj_add_event_cb(b, settings_cb, LV_EVENT_CLICKED, NULL); }

/* ================================================================ kontrole */

lv_obj_t * ui_face_button(lv_obj_t * scr, const ui_btn_look_t * k, int32_t x, int32_t y,
                          int32_t w, int32_t h, const char * text, const lv_font_t * font)
{
    lv_obj_t * b = lv_button_create(scr);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_radius(b, k->radius, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, UI_COL(k->bg), 0);
    lv_obj_set_style_bg_color(b, UI_COL(k->bg_on), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(b, lv_color_mix(UI_COL(k->fg), UI_COL(k->bg), 50), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, UI_COL(k->border), 0);
    lv_obj_set_style_text_color(b, UI_COL(k->fg), 0);
    lv_obj_set_style_text_color(b, UI_COL(k->fg_on), LV_STATE_CHECKED);
    lv_obj_t * l = lv_label_create(b);
    lv_obj_set_style_text_font(l, font, 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    return b;
}

static void drag_cb(lv_event_t * e)
{
    lv_obj_t * o = lv_event_get_current_target(e);
    lv_point_t p;
    lv_area_t a;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_obj_get_coords(o, &a);
    int32_t w = lv_area_get_width(&a) - 1;
    set_volume(LV_CLAMP(0, ((p.x - a.x1) * AMP_VOLUME_MAX + w / 2) / w, AMP_VOLUME_MAX));
}

lv_obj_t * ui_drag_area(lv_obj_t * scr, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t * o = lv_obj_create(scr);
    ui_obj_reset(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(o, 15);
    lv_obj_add_event_cb(o, drag_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(o, drag_cb, LV_EVENT_PRESSING, NULL);
    return o;
}

static void slider_cb(lv_event_t * e)
{
    set_volume(lv_slider_get_value(lv_event_get_target(e)));
}

lv_obj_t * ui_face_slider(lv_obj_t * scr, int32_t x, int32_t y, int32_t w,
                          uint32_t track, uint32_t fill, uint32_t knob)
{
    lv_obj_t * s = lv_slider_create(scr);
    lv_obj_remove_style_all(s);
    lv_obj_set_pos(s, x, y);
    lv_obj_set_size(s, w, 6);
    lv_obj_set_ext_click_area(s, 28);
    lv_slider_set_range(s, AMP_VOLUME_MIN, AMP_VOLUME_MAX);
    const lv_part_t parts[] = { LV_PART_MAIN, LV_PART_INDICATOR, LV_PART_KNOB };
    const uint32_t colors[] = { track, fill, knob };
    for(int i = 0; i < 3; i++) {
        lv_obj_set_style_bg_opa(s, LV_OPA_COVER, parts[i]);
        lv_obj_set_style_bg_color(s, UI_COL(colors[i]), parts[i]);
        lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, parts[i]);
    }
    lv_obj_set_style_pad_all(s, 12, LV_PART_KNOB);
    lv_obj_add_event_cb(s, slider_cb, LV_EVENT_VALUE_CHANGED, NULL);
    return s;
}

lv_obj_t * ui_plain_rect(lv_obj_t * parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color)
{
    lv_obj_t * o = lv_obj_create(parent);
    ui_obj_reset(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, UI_COL(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

/* ================================================================ stanje */

void ui_level_lr(int32_t * l, int32_t * r)
{
    const amp_state_t * st = amp_hal_get_state();
    int32_t v = st->muted ? 0 : st->volume;
    *l = st->balance > 0 ? v * (AMP_BALANCE_MAX - st->balance) / AMP_BALANCE_MAX : v;
    *r = st->balance < 0 ? v * (st->balance - AMP_BALANCE_MIN) / -AMP_BALANCE_MIN : v;
}

static bool phono(void)            { return amp_hal_get_state()->source == AMP_SOURCE_PHONO; }
const char * ui_source_name(void)  { return phono() ? "PHONO" : "BLUETOOTH DEMO"; }
const char * ui_now_title(void)    { return phono() ? records_selected()->title : "Bluetooth"; }
const char * ui_now_artist(void)   { return phono() ? records_selected()->artist : "Simulirani izvor"; }
