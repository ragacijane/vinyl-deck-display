/* Shared between the ui_*.c files, not part of the public interface. */
#ifndef UI_INTERNAL_H
#define UI_INTERNAL_H

#include "lvgl.h"
#include "ui.h"
#include "ui_theme.h"
#include "amp_hal.h"
#include "records.h"

enum {
    UI_REFRESH_VOLUME = 1 << 0,
    UI_REFRESH_MUTE   = 1 << 1,
    UI_REFRESH_SOURCE = 1 << 2,
    UI_REFRESH_TONE   = 1 << 3,
    UI_REFRESH_RECORD = 1 << 4,
    UI_REFRESH_ALL    = 0xFF,
};

/* ui_main.c */
lv_obj_t * ui_main_create(void);
void       ui_main_refresh(uint32_t what, bool animate);

/* ui_settings.c */
lv_obj_t * ui_settings_create(void);
void       ui_settings_refresh(void);

/* ui_pickers.c */
void       ui_record_picker_open(lv_obj_t * scr);
void       ui_source_picker_open(lv_obj_t * scr);
void       ui_overlay_close_all(lv_obj_t * scr);

/* ui.c - shared */
void       ui_notify(uint32_t what, bool animate);    /* refresh all screens */
void       ui_fmt_signed(char * buf, size_t len, int32_t v, const char * unit);
void       ui_fmt_balance(char * buf, size_t len, int32_t bal, bool short_form);

#endif
