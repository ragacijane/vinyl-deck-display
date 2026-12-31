/**
 * ui_main.c - main screen: cover + vinyl, record info, source, volume, mute
 *
 * Layout (1024 x 600):
 *   top left     source (Phono)            top right     tone summary + settings
 *   left         375x375 cover, vinyl sticking out, record picker button
 *   upper right  overline, album title, artist, metadata
 *   lower right  analog scale + volume arc, -, +, mute
 */
#include "ui_internal.h"

#include <math.h>
#include <stdio.h>

LV_IMAGE_DECLARE(img_vinyl);

#define COVER_X        57
#define COVER_Y        115
#define COVER_SIZE     375
#define VINYL_OUT      108      /* how far the vinyl sticks out of the cover */
#define COL_X          577
#define COL_W          395
#define VOL_BOX        245
#define VOL_X          COL_X
#define VOL_Y          315
#define ARC_SIZE       205

static struct {
    lv_obj_t * scr;
    lv_obj_t * backdrop;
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

/* ================================================================ events */

static void set_volume(int32_t v)
{
    amp_hal_set_volume(v);
    /* Changing the volume does NOT unmute automatically. That is a hardware
     * decision (see README, "To decide with the hardware"). */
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

/* ================================================================ animations */

static void anim_x_cb(void * obj, int32_t v)   { lv_obj_set_x(obj, v); }
static void anim_opa_cb(void * obj, int32_t v) { lv_obj_set_style_opa(obj, (lv_opa_t)v, 0); }

static void animate_record_in(void)
{
    lv_anim_t a;
    /* the vinyl slides out of the cover */
    lv_anim_init(&a);
    lv_anim_set_var(&a, m.vinyl);
    lv_anim_set_exec_cb(&a, anim_x_cb);
    lv_anim_set_values(&a, COVER_X + 10, COVER_X + VINYL_OUT);
    lv_anim_set_duration(&a, 700);
    lv_anim_set_delay(&a, 120);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);

    /* the cover and text fade in */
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

/* ================================================================ backdrop */

#define BD_W        1024
#define BD_H        600
#define GLOW_X      (COVER_X + COVER_SIZE / 2 + 50)
#define GLOW_Y      (COVER_Y + COVER_SIZE / 2)
#define GLOW_R      400
#define GLOW_OPA    190
#define SHADOW_W    50
#define SHADOW_Y    18

/* Shadow share (0..256) along one axis, for the rectangle [from, from + COVER_SIZE). */
static int32_t shadow_1d(int32_t p, int32_t from)
{
    int32_t in = LV_MIN(p - from, from + COVER_SIZE - 1 - p) + SHADOW_W / 2;
    in = LV_CLAMP(0, in, SHADOW_W);
    return in * in * (3 * SHADOW_W - 2 * in) * 256 / (SHADOW_W * SHADOW_W * SHADOW_W);
}

/* On the ESP32 the scaled transparent glow and the shadow would be recomputed on
 * every volume change, so they are painted once into an RGB565 image (about 1.2 MB
 * of PSRAM) and then only copied. Dithering softens the banding in dark tones. */
static void backdrop_render(uint32_t accent, bool with_shadow)
{
    static uint16_t * px;
    static uint8_t * glow;      /* the glow does not depend on color, computed once */
    static lv_image_dsc_t dsc;
    static uint32_t last_accent;
    static bool last_shadow;

    if(px && last_accent == accent && last_shadow == with_shadow) return;
    if(!px) {
        px = lv_malloc(BD_W * BD_H * 2);
        glow = lv_malloc(BD_W * BD_H);
        if(!px || !glow) {      /* out of memory: keep the plain background */
            lv_free(px);
            lv_free(glow);
            px = NULL;
            glow = NULL;
            LV_LOG_WARN("no memory for the backdrop");
            return;
        }
        for(int32_t y = 0; y < BD_H; y++) {
            for(int32_t x = 0; x < BD_W; x++) {
                float dx = x - GLOW_X, dy = y - GLOW_Y;
                float t = 1.0f - sqrtf(dx * dx + dy * dy) / GLOW_R;
                glow[y * BD_W + x] = t > 0 ? (uint8_t)(t * t * GLOW_OPA + 0.5f) : 0;
            }
        }
        dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
        dsc.header.cf = LV_COLOR_FORMAT_RGB565;
        dsc.header.w = BD_W;
        dsc.header.h = BD_H;
        dsc.header.stride = BD_W * 2;
        dsc.data_size = BD_W * BD_H * 2;
        dsc.data = (const uint8_t *)px;
    }

    static const uint8_t bayer[4][4] = {
        {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}
    };
    const int32_t bg[3] = { (UI_C_BG_TOP >> 16) & 0xFF, (UI_C_BG_TOP >> 8) & 0xFF, UI_C_BG_TOP & 0xFF };
    const int32_t ac[3] = { (accent >> 16) & 0xFF, (accent >> 8) & 0xFF, accent & 0xFF };
    for(int32_t y = 0; y < BD_H; y++) {
        int32_t sy = with_shadow ? shadow_1d(y, COVER_Y + SHADOW_Y) : 0;
        for(int32_t x = 0; x < BD_W; x++) {
            int32_t g = glow[y * BD_W + x];
            int32_t keep = 512 - (sy ? sy * shadow_1d(x, COVER_X) / 256 : 0);   /* shadow up to 50% */
            int32_t d = bayer[y & 3][x & 3];
            int32_t c[3];
            for(int i = 0; i < 3; i++) c[i] = (bg[i] * 255 + (ac[i] - bg[i]) * g) / 255 * keep / 512;
            int32_t r5 = LV_MIN(c[0] + d / 2, 255) >> 3;
            int32_t g6 = LV_MIN(c[1] + d / 4, 255) >> 2;
            int32_t b5 = LV_MIN(c[2] + d / 2, 255) >> 3;
            px[y * BD_W + x] = (uint16_t)((r5 << 11) | (g6 << 5) | b5);
        }
    }
    last_accent = accent;
    last_shadow = with_shadow;
    lv_image_cache_drop(&dsc);
    lv_image_set_src(m.backdrop, &dsc);
    lv_obj_invalidate(m.backdrop);
}

/* ================================================================ construction */

static void create_hero(lv_obj_t * scr)
{
    /* precomputed backdrop with the glow in the record's color and the cover shadow */
    m.backdrop = lv_image_create(scr);
    lv_obj_remove_flag(m.backdrop, LV_OBJ_FLAG_CLICKABLE);

    /* vinyl */
    m.vinyl = lv_image_create(scr);
    lv_image_set_src(m.vinyl, &img_vinyl);
    lv_obj_set_pos(m.vinyl, COVER_X + VINYL_OUT, COVER_Y);

    m.vinyl_label = lv_obj_create(m.vinyl);
    ui_obj_reset(m.vinyl_label);
    lv_obj_set_size(m.vinyl_label, 130, 130);
    lv_obj_center(m.vinyl_label);
    lv_obj_set_style_radius(m.vinyl_label, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(m.vinyl_label, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m.vinyl_label, 2, 0);
    lv_obj_set_style_border_color(m.vinyl_label, lv_color_black(), 0);
    lv_obj_set_style_border_opa(m.vinyl_label, LV_OPA_30, 0);

    lv_obj_t * ring = lv_obj_create(m.vinyl_label);
    ui_obj_reset(ring);
    lv_obj_set_size(ring, 88, 88);
    lv_obj_center(ring);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ring, 1, 0);
    lv_obj_set_style_border_color(ring, lv_color_black(), 0);
    lv_obj_set_style_border_opa(ring, LV_OPA_20, 0);

    lv_obj_t * hole = lv_obj_create(m.vinyl_label);
    ui_obj_reset(hole);
    lv_obj_set_size(hole, 13, 13);
    lv_obj_center(hole);
    lv_obj_set_style_radius(hole, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(hole, UI_COL(0x0A0807), 0);
    lv_obj_set_style_bg_opa(hole, LV_OPA_COVER, 0);

    /* cover */
    m.cover = lv_image_create(scr);
    lv_obj_set_pos(m.cover, COVER_X, COVER_Y);
    lv_obj_set_size(m.cover, COVER_SIZE, COVER_SIZE);
    lv_obj_add_flag(m.cover, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(m.cover, open_records_cb, LV_EVENT_CLICKED, NULL);

    /* panel shown instead of the cover when Bluetooth (demo) is selected */
    m.bt_panel = lv_obj_create(scr);
    ui_obj_reset(m.bt_panel);
    lv_obj_set_pos(m.bt_panel, COVER_X, COVER_Y);
    lv_obj_set_size(m.bt_panel, COVER_SIZE, COVER_SIZE);
    lv_obj_set_style_radius(m.bt_panel, 8, 0);
    lv_obj_set_style_bg_color(m.bt_panel, UI_COL(0x18202E), 0);
    lv_obj_set_style_bg_grad_color(m.bt_panel, UI_COL(0x0C0F16), 0);
    lv_obj_set_style_bg_grad_dir(m.bt_panel, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(m.bt_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(m.bt_panel, UI_COL(0x2C3B55), 0);
    lv_obj_set_style_border_width(m.bt_panel, 1, 0);

    /* Bluetooth rune drawn with lines */
    static const lv_point_precise_t rune[] = {
        {0, 38}, {76, 114}, {38, 152}, {38, 0}, {76, 38}, {0, 114}
    };
    lv_obj_t * bt = lv_line_create(m.bt_panel);
    lv_line_set_points(bt, rune, 6);
    lv_obj_set_style_line_width(bt, 9, 0);
    lv_obj_set_style_line_rounded(bt, true, 0);
    lv_obj_set_style_line_color(bt, UI_COL(UI_C_DEMO), 0);
    lv_obj_align(bt, LV_ALIGN_CENTER, 0, -30);

    lv_obj_t * btl = ui_label(m.bt_panel, &ui_font_inter_16, UI_C_TEXT_3, "Nema omota za ovaj izvor");
    lv_obj_align(btl, LV_ALIGN_BOTTOM_MID, 0, -35);

    /* record picker button under the cover */
    m.btn_record = ui_pill_button(scr, LV_SYMBOL_LIST, "Promeni ploču");
    lv_obj_set_pos(m.btn_record, COVER_X, COVER_Y + COVER_SIZE + 28);
    lv_obj_add_event_cb(m.btn_record, open_records_cb, LV_EVENT_CLICKED, NULL);

    m.record_hint = ui_label(scr, &ui_font_inter_16, UI_C_TEXT_3, "Ručni izbor ploče\n(simulacija)");
    lv_obj_set_style_text_line_space(m.record_hint, 2, 0);
    lv_obj_align_to(m.record_hint, m.btn_record, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
}

static void create_top_bar(lv_obj_t * scr)
{
    /* source */
    m.src_chip = lv_button_create(scr);
    lv_obj_remove_style_all(m.src_chip);
    lv_obj_set_pos(m.src_chip, COVER_X - 5, 28);
    lv_obj_set_size(m.src_chip, LV_SIZE_CONTENT, 55);
    lv_obj_set_style_pad_hor(m.src_chip, 18, 0);
    lv_obj_set_style_radius(m.src_chip, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(m.src_chip, UI_COL(UI_C_PANEL_HI), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(m.src_chip, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_flex_flow(m.src_chip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m.src_chip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(m.src_chip, 13, 0);
    lv_obj_add_event_cb(m.src_chip, open_sources_cb, LV_EVENT_CLICKED, NULL);

    m.src_dot = lv_obj_create(m.src_chip);
    ui_obj_reset(m.src_dot);
    lv_obj_set_size(m.src_dot, 10, 10);
    lv_obj_set_style_radius(m.src_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(m.src_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_shadow_width(m.src_dot, 13, 0);
    lv_obj_set_style_shadow_opa(m.src_dot, LV_OPA_60, 0);

    m.src_name = ui_label(m.src_chip, &ui_font_inter_22_med, UI_C_TEXT, "PHONO");
    lv_obj_set_style_text_letter_space(m.src_name, 4, 0);
    m.src_sub = ui_label(m.src_chip, &ui_font_inter_20, UI_C_TEXT_2, "Gramofon");
    m.src_tag = ui_demo_tag(m.src_chip);
    ui_icon(m.src_chip, LV_SYMBOL_DOWN, &lv_font_montserrat_18, UI_C_TEXT_3);

    /* settings, discreet */
    lv_obj_t * gear = lv_button_create(scr);
    lv_obj_remove_style_all(gear);
    lv_obj_set_size(gear, 60, 60);
    lv_obj_align(gear, LV_ALIGN_TOP_RIGHT, -37, 25);
    lv_obj_set_style_radius(gear, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(gear, UI_COL(UI_C_PANEL_HI), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(gear, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_t * gi = ui_icon(gear, LV_SYMBOL_SETTINGS, &lv_font_montserrat_24, UI_C_TEXT_3);
    lv_obj_center(gi);
    lv_obj_add_event_cb(gear, open_settings_cb, LV_EVENT_CLICKED, NULL);

    /* tone summary, a tap opens the settings */
    m.tone_summary = ui_label(scr, &ui_font_inter_16, UI_C_TEXT_3, "");
    lv_obj_set_style_text_letter_space(m.tone_summary, 1, 0);
    lv_obj_align(m.tone_summary, LV_ALIGN_TOP_RIGHT, -107, 46);
    lv_obj_add_flag(m.tone_summary, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(m.tone_summary, 18);
    lv_obj_add_event_cb(m.tone_summary, open_settings_cb, LV_EVENT_CLICKED, NULL);
}

static void create_info(lv_obj_t * scr)
{
    m.info = lv_obj_create(scr);
    ui_obj_reset(m.info);
    lv_obj_set_pos(m.info, COL_X, COVER_Y - 2);
    lv_obj_set_size(m.info, COL_W, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(m.info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m.info, 5, 0);

    m.overline = ui_overline(m.info, UI_C_ACCENT, "NA GRAMOFONU");
    lv_obj_set_style_pad_bottom(m.overline, 8, 0);

    m.title = ui_label(m.info, &ui_font_playfair_50, UI_C_TEXT, "");
    lv_obj_set_width(m.title, COL_W);
    ui_label_single_line(m.title);

    m.artist = ui_label(m.info, &ui_font_playfair_it_28, UI_C_TEXT_2, "");
    lv_obj_set_width(m.artist, COL_W);
    ui_label_single_line(m.artist);

    m.meta = ui_label(m.info, &ui_font_inter_16, UI_C_TEXT_3, "");
    lv_obj_set_style_text_letter_space(m.meta, 1, 0);
    lv_obj_set_style_pad_top(m.meta, 10, 0);
}

static void create_volume(lv_obj_t * scr)
{
    lv_obj_t * box = lv_obj_create(scr);
    ui_obj_reset(box);
    lv_obj_set_pos(box, VOL_X, VOL_Y);
    lv_obj_set_size(box, VOL_BOX, VOL_BOX);

    /* analog scale (ticks) around the arc */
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
    lv_obj_set_style_length(scale, 6, LV_PART_ITEMS);
    lv_obj_set_style_line_width(scale, 1, LV_PART_ITEMS);
    lv_obj_set_style_line_color(scale, UI_COL(0x4A3C31), LV_PART_ITEMS);
    lv_obj_set_style_length(scale, 13, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(scale, 2, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(scale, UI_COL(0x7A6553), LV_PART_INDICATOR);
    lv_obj_remove_flag(scale, LV_OBJ_FLAG_CLICKABLE);

    /* volume arc */
    m.arc = lv_arc_create(box);
    lv_obj_set_size(m.arc, ARC_SIZE, ARC_SIZE);
    lv_obj_center(m.arc);
    lv_arc_set_bg_angles(m.arc, 135, 45);
    lv_arc_set_range(m.arc, AMP_VOLUME_MIN, AMP_VOLUME_MAX);
    lv_obj_set_style_pad_all(m.arc, 0, 0);
    lv_obj_set_style_arc_width(m.arc, 10, LV_PART_MAIN);
    lv_obj_set_style_arc_color(m.arc, UI_COL(UI_C_TRACK), LV_PART_MAIN);
    lv_obj_set_style_arc_width(m.arc, 10, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(m.arc, UI_COL(UI_C_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(m.arc, UI_COL(UI_C_TEXT), LV_PART_KNOB);
    lv_obj_set_style_pad_all(m.arc, 8, LV_PART_KNOB);
    lv_obj_set_style_shadow_width(m.arc, 15, LV_PART_KNOB);
    lv_obj_set_style_shadow_color(m.arc, lv_color_black(), LV_PART_KNOB);
    lv_obj_set_style_shadow_opa(m.arc, LV_OPA_60, LV_PART_KNOB);
    lv_obj_set_ext_click_area(m.arc, 20);
    lv_obj_add_event_cb(m.arc, arc_cb, LV_EVENT_VALUE_CHANGED, NULL);

    m.vol_value = ui_label(box, &ui_font_inter_80_light, UI_C_TEXT, "0");
    lv_obj_align(m.vol_value, LV_ALIGN_CENTER, 0, -10);
    m.vol_caption = ui_overline(box, UI_C_TEXT_3, "JAČINA");
    lv_obj_align(m.vol_caption, LV_ALIGN_CENTER, 0, 45);

    /* -, +, mute */
    const int32_t bx = VOL_X + VOL_BOX + 22;
    const int32_t cy = VOL_Y + VOL_BOX / 2;
    const int32_t bw = 1024 - 52 - bx;           /* up to the right margin */
    const int32_t sb = (bw - 12) / 2;

    lv_obj_t * minus = ui_round_button(scr, sb, "\xE2\x88\x92", &ui_font_inter_40_light);
    lv_obj_set_height(minus, 65);
    lv_obj_set_pos(minus, bx, cy - 78);
    lv_obj_add_event_cb(minus, step_cb, LV_EVENT_CLICKED, (void *)(intptr_t) - 1);
    lv_obj_add_event_cb(minus, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t) - 1);

    lv_obj_t * plus = ui_round_button(scr, sb, "+", &ui_font_inter_40_light);
    lv_obj_set_height(plus, 65);
    lv_obj_set_pos(plus, bx + sb + 12, cy - 78);
    lv_obj_add_event_cb(plus, step_cb, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    lv_obj_add_event_cb(plus, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)1);

    m.btn_mute = ui_pill_button(scr, NULL, NULL);
    lv_obj_set_size(m.btn_mute, bw, 65);
    lv_obj_set_pos(m.btn_mute, bx, cy + 13);
    lv_obj_set_flex_align(m.btn_mute, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    m.mute_icon = ui_icon(m.btn_mute, LV_SYMBOL_MUTE, &lv_font_montserrat_20, UI_C_TEXT_2);
    m.mute_text = ui_label(m.btn_mute, &ui_font_inter_22_med, UI_C_TEXT, "Mute");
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

/* ================================================================ refresh */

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
        backdrop_render(r->accent, true);
        lv_obj_set_style_text_color(m.overline, UI_COL(UI_C_ACCENT), 0);
        lv_label_set_text(m.overline, "NA GRAMOFONU");
        lv_label_set_text(m.title, r->title);
        lv_label_set_text(m.artist, r->artist);
        lv_label_set_text(m.meta, r->meta);
        if(animate) animate_record_in();
    }
    else {
        backdrop_render(0x2F5A9A, false);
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
    lv_obj_align(m.vol_caption, LV_ALIGN_CENTER, 0, 45);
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
