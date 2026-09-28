/**
 * ui.h - javni interfejs korisnickog interfejsa
 * UI zna samo za amp_hal.h (stanje uredjaja) i records.h (katalog ploca).
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>

void ui_init(void);
void ui_show_main(bool animate);
void ui_show_settings(bool animate);
void ui_refresh_all(void);

/* Pomocne funkcije za automatske snimke ekrana (--screenshot). */
void ui_dev_open_record_picker(void);
void ui_dev_open_source_picker(void);
void ui_dev_close_overlays(void);

#endif
