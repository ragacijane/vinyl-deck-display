/**
 * ui.h - javni interfejs korisnickog interfejsa
 * UI zna samo za amp_hal.h (stanje uredjaja) i records.h (katalog ploca).
 */
#ifndef UI_PUBLIC_H
#define UI_PUBLIC_H

#include <stdbool.h>
#include <stdint.h>

void ui_init(uint32_t theme);                        /* nepoznata tema -> 0 (Vinyl) */
uint32_t ui_theme_count(void);
uint32_t ui_theme_current(void);
void ui_theme_set(uint32_t theme);
/* poziva se kad se tema promeni, da bi je platforma zapamtila */
void ui_theme_on_change(void (*cb)(uint32_t theme));
void ui_show_main(void);
void ui_show_settings(void);
void ui_refresh_all(void);
void ui_refresh_volume(void);

/* Pomocne funkcije za automatske snimke ekrana (--screenshot). */
void ui_dev_open_record_picker(void);
void ui_dev_open_source_picker(void);
void ui_dev_open_theme_picker(void);
void ui_dev_close_overlays(void);

#endif
