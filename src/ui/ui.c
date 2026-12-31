/**
 * ui.c - inicijalizacija, navigacija izmedju ekrana i veza sa amp_hal
 */
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>

/* Klizanje celog ekrana je presporo za ESP32-S3 (crta oba ekrana u svakom kadru). */
#ifdef ARDUINO
#define SCREEN_ANIM(a) false
#else
#define SCREEN_ANIM(a) (a)
#endif

static lv_obj_t * s_main;
static lv_obj_t * s_settings;

/* Stanje se promenilo izvan UI-ja (npr. fizicko dugme / enkoder). */
static void hal_listener(const amp_state_t * st, uint32_t changed, void * user)
{
    LV_UNUSED(st);
    LV_UNUSED(user);
    uint32_t what = 0;
    if(changed & AMP_CHANGED_VOLUME) what |= UI_REFRESH_VOLUME;
    if(changed & AMP_CHANGED_MUTE)   what |= UI_REFRESH_MUTE;
    if(changed & AMP_CHANGED_SOURCE) what |= UI_REFRESH_SOURCE;
    if(changed & AMP_CHANGED_TONE)   what |= UI_REFRESH_TONE;
    ui_notify(what, true);
}

void ui_init(void)
{
    ui_theme_init();
    s_main = ui_main_create();
    s_settings = ui_settings_create();
    amp_hal_set_listener(hal_listener, NULL);
    ui_refresh_all();
    lv_screen_load(s_main);
    ui_main_refresh(UI_REFRESH_RECORD, true);   /* vinil izlazi iz omota */
}

void ui_notify(uint32_t what, bool animate)
{
    ui_main_refresh(what, animate);
    if(what & UI_REFRESH_TONE) ui_settings_refresh();
}

void ui_refresh_all(void)
{
    ui_notify(UI_REFRESH_ALL, false);
}

void ui_show_main(bool animate)
{
    LV_UNUSED(animate);
    if(SCREEN_ANIM(animate)) lv_screen_load_anim(s_main, LV_SCR_LOAD_ANIM_MOVE_RIGHT, 260, 0, false);
    else lv_screen_load(s_main);
}

void ui_show_settings(bool animate)
{
    LV_UNUSED(animate);
    ui_settings_refresh();
    if(SCREEN_ANIM(animate)) lv_screen_load_anim(s_settings, LV_SCR_LOAD_ANIM_MOVE_LEFT, 260, 0, false);
    else lv_screen_load(s_settings);
}

/* "+3 dB", "−2 dB", "0 dB" - pravi znak minus (U+2212) */
void ui_fmt_signed(char * buf, size_t len, int32_t v, const char * unit)
{
    const char * sign = v > 0 ? "+" : (v < 0 ? "\xE2\x88\x92" : "");
    snprintf(buf, len, "%s%d%s%s", sign, (int)abs((int)v), unit ? " " : "", unit ? unit : "");
}

/* short: "C", "L3", "D4"   dugo: "Centar", "Levo 3", "Desno 4" */
void ui_fmt_balance(char * buf, size_t len, int32_t bal, bool short_form)
{
    if(bal == 0) snprintf(buf, len, "%s", short_form ? "C" : "Centar");
    else if(bal < 0) snprintf(buf, len, short_form ? "L%d" : "Levo %d", (int)-bal);
    else snprintf(buf, len, short_form ? "D%d" : "Desno %d", (int)bal);
}

void ui_dev_open_record_picker(void) { ui_record_picker_open(lv_screen_active()); }
void ui_dev_open_source_picker(void) { ui_source_picker_open(lv_screen_active()); }
void ui_dev_close_overlays(void)     { ui_overlay_close_all(lv_screen_active()); }
