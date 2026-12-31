/**
 * ui.h - public interface of the user interface
 * The UI only knows amp_hal.h (device state) and records.h (record catalog).
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>

void ui_init(void);
void ui_show_main(bool animate);
void ui_show_settings(bool animate);
void ui_refresh_all(void);

/* Helpers for automatic screenshots (--screenshot). */
void ui_dev_open_record_picker(void);
void ui_dev_open_source_picker(void);
void ui_dev_close_overlays(void);

#endif
