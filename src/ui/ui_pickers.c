/**
 * ui_pickers.c - modalni prozori: izbor teme i izbor izvora
 * (Phono = stvarni ulaz, Bluetooth = samo demonstracija)
 */
#include "ui_face.h"

#define OVERLAY_TAG  ((void *)0x0FE1)   /* prepoznavanje overlay objekata */

/* ================================================================ overlay */

/* Prozor pokriva ceo ekran (da uhvati klik pored panela), ali se crta samo
 * panel. Bez ovoga bi svako otvaranje i zatvaranje precrtalo ceo ekran, sto
 * na ploci traje i opterecuje memoriju iz koje se napaja slika. */
static void invalidate_panel(lv_obj_t * overlay)
{
    lv_obj_invalidate(lv_obj_get_child(overlay, 0));
}

static void overlay_close(lv_obj_t * overlay)
{
    lv_display_t * disp = lv_obj_get_display(overlay);
    invalidate_panel(overlay);
    lv_display_enable_invalidation(disp, false);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);   /* skriven objekat se brise bez crtanja */
    lv_display_enable_invalidation(disp, true);
    lv_obj_delete_async(overlay);
}

/* zvati kad je panel popunjen; par sa overlay_create */
static void overlay_show(lv_obj_t * overlay)
{
    lv_obj_update_layout(overlay);
    lv_display_enable_invalidation(lv_obj_get_display(overlay), true);
    invalidate_panel(overlay);
}

static void overlay_bg_cb(lv_event_t * e)
{
    /* klik pored panela zatvara prozor */
    if(lv_event_get_target(e) == lv_event_get_current_target(e))
        overlay_close(lv_event_get_current_target(e));
}

static void close_btn_cb(lv_event_t * e)
{
    overlay_close((lv_obj_t *)lv_event_get_user_data(e));
}

static lv_obj_t * overlay_create(lv_obj_t * scr, int32_t w, lv_obj_t ** overlay_out)
{
    lv_obj_update_layout(scr);
    lv_display_enable_invalidation(lv_obj_get_display(scr), false);     /* do overlay_show */
    lv_obj_t * ov = lv_obj_create(scr);
    ui_obj_reset(ov);
    lv_obj_set_size(ov, LV_PCT(100), LV_PCT(100));
    lv_obj_add_flag(ov, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(ov, OVERLAY_TAG);
    lv_obj_add_event_cb(ov, overlay_bg_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t * p = lv_obj_create(ov);
    ui_obj_reset(p);
    lv_obj_set_size(p, w, LV_SIZE_CONTENT);
    lv_obj_center(p);
    lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(p, 23, 0);
    lv_obj_set_style_bg_color(p, UI_COL(0x1A1511), 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(p, UI_COL(UI_C_ACCENT_DIM), 0);
    lv_obj_set_style_border_width(p, 2, 0);
    lv_obj_set_style_pad_all(p, 30, 0);
    lv_obj_set_style_pad_row(p, 15, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);

    lv_obj_t * x = ui_round_button(p, 50, LV_SYMBOL_CLOSE, &lv_font_montserrat_20);
    lv_obj_add_flag(x, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_align(x, LV_ALIGN_TOP_RIGHT, 10, -10);
    lv_obj_add_event_cb(x, close_btn_cb, LV_EVENT_CLICKED, ov);

    *overlay_out = ov;
    return p;
}

void ui_overlay_close_all(lv_obj_t * scr)
{
    for(int32_t i = (int32_t)lv_obj_get_child_count(scr) - 1; i >= 0; i--) {
        lv_obj_t * ch = lv_obj_get_child(scr, i);
        if(lv_obj_get_user_data(ch) == OVERLAY_TAG) lv_obj_delete(ch);
    }
}

/* ================================================================ izbor izvora */

static void source_click_cb(lv_event_t * e)
{
    amp_source_t src = (amp_source_t)(intptr_t)lv_event_get_user_data(e);
    lv_obj_t * row = lv_event_get_current_target(e);
    lv_obj_t * ov = lv_obj_get_parent(lv_obj_get_parent(row));
    bool changed = amp_hal_get_state()->source != src;
    amp_hal_set_source(src);
    overlay_close(ov);
    if(changed) ui_notify(UI_REFRESH_SOURCE);
}

static void source_row(lv_obj_t * p, amp_source_t src, const char * name, const char * desc)
{
    bool sel = amp_hal_get_state()->source == src;
    bool real = amp_hal_source_is_real(src);

    lv_obj_t * r = lv_obj_create(p);
    ui_obj_reset(r);
    lv_obj_set_size(r, LV_PCT(100), 95);
    lv_obj_set_style_radius(r, 15, 0);
    lv_obj_set_style_bg_color(r, UI_COL(UI_C_PANEL), 0);
    lv_obj_set_style_bg_color(r, UI_COL(UI_C_PANEL_HI), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(r, sel ? 2 : 1, 0);
    lv_obj_set_style_border_color(r, UI_COL(sel ? (real ? UI_C_ACCENT : UI_C_DEMO) : UI_C_LINE), 0);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, source_click_cb, LV_EVENT_CLICKED, (void *)(intptr_t)src);

    lv_obj_t * dot = lv_obj_create(r);
    ui_obj_reset(dot);
    lv_obj_set_size(dot, 25, 25);
    lv_obj_align(dot, LV_ALIGN_LEFT_MID, 25, 0);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, 2, 0);
    lv_obj_set_style_border_color(dot, UI_COL(sel ? (real ? UI_C_ACCENT : UI_C_DEMO) : UI_C_TEXT_3), 0);
    if(sel) {
        lv_obj_t * in = lv_obj_create(dot);
        ui_obj_reset(in);
        lv_obj_set_size(in, 13, 13);
        lv_obj_center(in);
        lv_obj_set_style_radius(in, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(in, UI_COL(real ? UI_C_ACCENT : UI_C_DEMO), 0);
        lv_obj_set_style_bg_opa(in, LV_OPA_COVER, 0);
    }

    lv_obj_t * n = ui_label(r, &ui_font_inter_22_med, UI_C_TEXT, name);
    lv_obj_set_pos(n, 73, 18);
    lv_obj_t * d = ui_label(r, &ui_font_inter_16, UI_C_TEXT_3, desc);
    lv_obj_set_pos(d, 73, 53);

    if(!real) {
        lv_obj_t * tag = ui_demo_tag(r);
        lv_obj_align(tag, LV_ALIGN_RIGHT_MID, -23, 0);
    }
}

void ui_source_picker_open(lv_obj_t * scr)
{
    lv_obj_t * ov;
    lv_obj_t * p = overlay_create(scr, 625, &ov);

    ui_label(p, &ui_font_playfair_32, UI_C_TEXT, "Izvor zvuka");
    lv_obj_t * s1 = ui_overline(p, UI_C_TEXT_3, "ULAZI POJAČALA");
    lv_obj_set_style_pad_top(s1, 8, 0);
    source_row(p, AMP_SOURCE_PHONO, "Phono · Gramofon", "Osnovni ulaz, planiran u stvarnom hardveru");

    lv_obj_t * s2 = ui_overline(p, UI_C_DEMO, "SAMO ZA DEMONSTRACIJU");
    lv_obj_set_style_pad_top(s2, 13, 0);
    source_row(p, AMP_SOURCE_BLUETOOTH_DEMO, "Bluetooth",
               "Simulacija promene izvora, nije u hardveru");
    overlay_show(ov);
}

/* ================================================================ izbor teme */

static void theme_click_cb(lv_event_t * e)
{
    uint32_t idx = (uint32_t)(intptr_t)lv_event_get_user_data(e);
    lv_obj_t * card = lv_event_get_current_target(e);
    overlay_close(lv_obj_get_parent(lv_obj_get_parent(lv_obj_get_parent(card))));
    ui_theme_set(idx);
    ui_show_main();
}

void ui_theme_picker_open(lv_obj_t * scr)
{
    lv_obj_t * ov;
    lv_obj_t * p = overlay_create(scr, 590, &ov);
    ui_label(p, &ui_font_playfair_32, UI_C_TEXT, "Izaberi temu");

    lv_obj_t * grid = lv_obj_create(p);
    ui_obj_reset(grid);
    lv_obj_set_size(grid, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(grid, 16, 0);
    lv_obj_set_style_pad_column(grid, 16, 0);
    lv_obj_set_style_pad_top(grid, 8, 0);

    for(uint32_t i = 0; i < ui_face_count(); i++) {
        const ui_face_t * f = ui_face_get(i);
        bool sel = i == ui_theme_current();
        lv_obj_t * c = lv_button_create(grid);
        lv_obj_remove_style_all(c);
        lv_obj_set_size(c, 255, 160);
        lv_obj_set_style_radius(c, 14, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(c, UI_COL(f->bg), 0);
        lv_obj_set_style_border_width(c, sel ? 4 : 1, 0);
        lv_obj_set_style_border_color(c, UI_COL(sel ? UI_C_ACCENT : UI_C_LINE), 0);
        lv_obj_add_event_cb(c, theme_click_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t * num = ui_label(c, &ui_font_inter_40_light, f->fg, "32");
        lv_obj_align(num, LV_ALIGN_TOP_LEFT, 20, 18);
        lv_obj_t * line = ui_plain_rect(c, 20, 82, 215, 5, f->fg);
        lv_obj_set_style_bg_opa(line, LV_OPA_30, 0);
        ui_plain_rect(c, 20, 82, 69, 5, f->accent);
        lv_obj_t * n = ui_label(c, &ui_font_inter_22_med, f->fg, f->name);
        lv_obj_align(n, LV_ALIGN_BOTTOM_LEFT, 20, -20);
    }
    overlay_show(ov);
}
