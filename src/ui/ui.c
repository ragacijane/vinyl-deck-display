/**
 * ui.c - startup, navigation between screens and the link to amp_hal
 */
#include "ui_face.h"

#include <stdio.h>
#include <stdlib.h>

/* The order is also the saved theme number: add new themes at the end. */
static const ui_face_t * const s_faces[] = {
    &ui_face_vinyl, &ui_face_radio, &ui_face_vu,
    &ui_face_nixie, &ui_face_eighties, &ui_face_minimal,
};
static uint32_t s_face;
static void (*s_on_change)(uint32_t theme);
static lv_obj_t * s_main;
static lv_obj_t * s_settings;

/* The state changed outside the UI (e.g. a physical button / encoder). */
static void hal_listener(const amp_state_t * st, uint32_t changed, void * user)
{
    LV_UNUSED(st);
    LV_UNUSED(user);
    uint32_t what = 0;
    if(changed & AMP_CHANGED_VOLUME) what |= UI_REFRESH_VOLUME;
    if(changed & AMP_CHANGED_MUTE)   what |= UI_REFRESH_MUTE;
    if(changed & AMP_CHANGED_SOURCE) what |= UI_REFRESH_SOURCE;
    if(changed & AMP_CHANGED_TONE)   what |= UI_REFRESH_TONE;
    ui_notify(what);
}

uint32_t ui_face_count(void)               { return sizeof(s_faces) / sizeof(s_faces[0]); }
const ui_face_t * ui_face_get(uint32_t i)  { return s_faces[i]; }
uint32_t ui_theme_count(void)              { return ui_face_count(); }
uint32_t ui_theme_current(void)            { return s_face; }
void ui_theme_on_change(void (*cb)(uint32_t theme)) { s_on_change = cb; }

void ui_init(uint32_t theme)
{
    ui_theme_init();
    s_face = theme < ui_face_count() ? theme : 0;
    s_main = s_faces[s_face]->create();
    s_settings = ui_settings_create();
    amp_hal_set_listener(hal_listener, NULL);
    ui_refresh_all();
    lv_screen_load(s_main);
}

void ui_theme_set(uint32_t theme)
{
    if(theme >= ui_face_count() || theme == s_face) return;
    if(s_on_change) s_on_change(theme);     /* the board restarts here and does not return */
    /* the active screen must not be deleted, so switch to settings first */
    if(lv_screen_active() == s_main) lv_screen_load(s_settings);
    lv_obj_delete(s_main);
    s_face = theme;
    s_main = s_faces[s_face]->create();
    ui_refresh_all();
}

void ui_notify(uint32_t what)
{
    s_faces[s_face]->refresh(what);
    if(what & UI_REFRESH_TONE) ui_settings_refresh();
}

void ui_refresh_all(void)
{
    ui_notify(UI_REFRESH_ALL);
}

void ui_refresh_volume(void)
{
    ui_notify(UI_REFRESH_VOLUME);
}

/* No screen sliding: too slow for the ESP32-S3 (it draws both screens every frame),
 * and deleting a theme in the middle of an animation would not be safe. */
void ui_show_main(void)
{
    lv_screen_load(s_main);
}

void ui_show_settings(void)
{
    ui_settings_refresh();
    lv_screen_load(s_settings);
}

/* "+3 dB", "−2 dB", "0 dB" - real minus sign (U+2212) */
void ui_fmt_signed(char * buf, size_t len, int32_t v, const char * unit)
{
    const char * sign = v > 0 ? "+" : (v < 0 ? "\xE2\x88\x92" : "");
    snprintf(buf, len, "%s%d%s%s", sign, (int)abs((int)v), unit ? " " : "", unit ? unit : "");
}

/* short: "C", "L3", "D4"   long: "Centar", "Levo 3", "Desno 4" */
void ui_fmt_balance(char * buf, size_t len, int32_t bal, bool short_form)
{
    if(bal == 0) snprintf(buf, len, "%s", short_form ? "C" : "Centar");
    else if(bal < 0) snprintf(buf, len, short_form ? "L%d" : "Levo %d", (int)-bal);
    else snprintf(buf, len, short_form ? "D%d" : "Desno %d", (int)bal);
}

void ui_dev_open_record_picker(void) { ui_record_picker_open(lv_screen_active()); }
void ui_dev_open_source_picker(void) { ui_source_picker_open(lv_screen_active()); }
void ui_dev_open_theme_picker(void)  { ui_theme_picker_open(lv_screen_active()); }
void ui_dev_close_overlays(void)     { ui_overlay_close_all(lv_screen_active()); }
