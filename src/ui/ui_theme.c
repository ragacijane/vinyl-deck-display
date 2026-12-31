#include "ui_theme.h"

static lv_style_t s_pill;
static lv_style_t s_pill_pressed;
static lv_style_t s_pill_checked;

void ui_theme_init(void)
{
    lv_display_t * disp = lv_display_get_default();
    lv_theme_t * th = lv_theme_default_init(disp, UI_COL(UI_C_ACCENT), UI_COL(UI_C_MUTE),
                                            true, &ui_font_inter_20);
    lv_display_set_theme(disp, th);

    lv_style_init(&s_pill);
    lv_style_set_radius(&s_pill, LV_RADIUS_CIRCLE);
    lv_style_set_bg_color(&s_pill, UI_COL(UI_C_PANEL));
    lv_style_set_bg_opa(&s_pill, LV_OPA_COVER);
    lv_style_set_border_color(&s_pill, UI_COL(UI_C_LINE));
    lv_style_set_border_width(&s_pill, 1);
    lv_style_set_shadow_width(&s_pill, 0);
    lv_style_set_text_color(&s_pill, UI_COL(UI_C_TEXT));
    lv_style_set_pad_hor(&s_pill, 23);
    lv_style_set_pad_ver(&s_pill, 0);
    lv_style_set_pad_column(&s_pill, 13);

    lv_style_init(&s_pill_pressed);
    lv_style_set_bg_color(&s_pill_pressed, UI_COL(UI_C_PANEL_HI));
    lv_style_set_border_color(&s_pill_pressed, UI_COL(UI_C_ACCENT_DIM));

    lv_style_init(&s_pill_checked);
    lv_style_set_bg_color(&s_pill_checked, UI_COL(0x3A1D18));
    lv_style_set_border_color(&s_pill_checked, UI_COL(UI_C_MUTE));
    lv_style_set_text_color(&s_pill_checked, UI_COL(UI_C_MUTE));
}

void ui_style_screen(lv_obj_t * scr)
{
    lv_obj_set_style_bg_color(scr, UI_COL(UI_C_BG_TOP), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
}

void ui_obj_reset(lv_obj_t * obj)
{
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

lv_obj_t * ui_label(lv_obj_t * parent, const lv_font_t * font, uint32_t color, const char * text)
{
    lv_obj_t * l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, UI_COL(color), 0);
    lv_label_set_text(l, text);
    return l;
}

lv_obj_t * ui_overline(lv_obj_t * parent, uint32_t color, const char * text)
{
    lv_obj_t * l = ui_label(parent, &ui_font_inter_16, color, text);
    lv_obj_set_style_text_letter_space(l, 4, 0);
    return l;
}

lv_obj_t * ui_icon(lv_obj_t * parent, const char * symbol, const lv_font_t * font, uint32_t color)
{
    return ui_label(parent, font, color, symbol);
}

lv_obj_t * ui_pill_button(lv_obj_t * parent, const char * symbol, const char * text)
{
    lv_obj_t * b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_add_style(b, &s_pill, 0);
    lv_obj_add_style(b, &s_pill_pressed, LV_STATE_PRESSED);
    lv_obj_add_style(b, &s_pill_checked, LV_STATE_CHECKED);
    lv_obj_set_height(b, 55);
    lv_obj_set_width(b, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    if(symbol) {
        lv_obj_t * i = lv_label_create(b);
        lv_obj_set_style_text_font(i, &lv_font_montserrat_20, 0);
        lv_label_set_text(i, symbol);
    }
    if(text) {
        lv_obj_t * t = lv_label_create(b);
        lv_obj_set_style_text_font(t, &ui_font_inter_20, 0);
        lv_label_set_text(t, text);
    }
    return b;
}

lv_obj_t * ui_round_button(lv_obj_t * parent, int32_t size, const char * symbol, const lv_font_t * font)
{
    lv_obj_t * b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_add_style(b, &s_pill, 0);
    lv_obj_add_style(b, &s_pill_pressed, LV_STATE_PRESSED);
    lv_obj_add_style(b, &s_pill_checked, LV_STATE_CHECKED);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_size(b, size, size);
    lv_obj_t * i = lv_label_create(b);
    lv_obj_set_style_text_font(i, font, 0);
    lv_label_set_text(i, symbol);
    lv_obj_center(i);
    return b;
}

lv_obj_t * ui_demo_tag(lv_obj_t * parent)
{
    lv_obj_t * t = lv_label_create(parent);
    lv_obj_set_style_text_font(t, &ui_font_inter_16, 0);
    lv_obj_set_style_text_color(t, UI_COL(UI_C_DEMO), 0);
    lv_obj_set_style_text_letter_space(t, 2, 0);
    lv_obj_set_style_border_color(t, UI_COL(UI_C_DEMO), 0);
    lv_obj_set_style_border_width(t, 1, 0);
    lv_obj_set_style_border_opa(t, LV_OPA_70, 0);
    lv_obj_set_style_radius(t, 5, 0);
    lv_obj_set_style_pad_hor(t, 8, 0);
    lv_obj_set_style_pad_ver(t, 2, 0);
    lv_label_set_text(t, "DEMO");
    return t;
}

void ui_set_hidden(lv_obj_t * obj, bool hidden)
{
    if(hidden) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void ui_label_single_line(lv_obj_t * label)
{
    const lv_font_t * f = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_height(label, lv_font_get_line_height(f));
}
