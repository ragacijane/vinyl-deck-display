/**
 * ui.h - public interface of the user interface
 * The UI only knows amp_hal.h (device state) and records.h (record catalog).
 */
#ifndef UI_PUBLIC_H
#define UI_PUBLIC_H

#include <stdbool.h>
#include <stdint.h>

void ui_init(uint32_t theme);                        /* unknown theme -> 0 (Vinyl) */
uint32_t ui_theme_count(void);
uint32_t ui_theme_current(void);
void ui_theme_set(uint32_t theme);
/* called when the theme changes, so the platform can save it */
void ui_theme_on_change(void (*cb)(uint32_t theme));
void ui_show_main(void);
void ui_show_settings(void);
void ui_refresh_all(void);
void ui_refresh_volume(void);

/* Helpers for automatic screenshots (--screenshot). */
void ui_dev_open_record_picker(void);
void ui_dev_open_source_picker(void);
void ui_dev_open_theme_picker(void);
void ui_dev_close_overlays(void);

#endif
