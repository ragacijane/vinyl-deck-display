/**
 * records.h - demo record catalog
 *
 * A plain turntable sends no album data, so the record is picked BY HAND
 * from a catalog. Here the catalog is fixed (4 demo records built into the
 * firmware). Later: a catalog on SD card / flash, adding records from a
 * phone or an NFC sticker on the cover. Not decided yet.
 */
#ifndef RECORDS_H
#define RECORDS_H

#include "lvgl.h"

typedef struct {
    const char *            title;
    const char *            artist;
    const char *            meta;        /* e.g. "LP · 1959 · 33⅓ o/min" */
    const lv_image_dsc_t *  cover;       /* 375x375 */
    uint32_t                accent;      /* 0xRRGGBB, ambient glow */
    uint32_t                label;       /* 0xRRGGBB, vinyl label */
} record_t;

uint32_t         records_count(void);
const record_t * records_get(uint32_t idx);
uint32_t         records_selected_index(void);
const record_t * records_selected(void);
void             records_select(uint32_t idx);

#endif
