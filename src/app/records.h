/**
 * records.h - demonstracioni katalog ploca
 *
 * Obican gramofon ne salje nikakve podatke o albumu. Zato se ploca bira
 * RUCNO iz kataloga; ovde je katalog fiksan (4 demo ploce ugradjene u
 * firmware). Kasnije: katalog na SD kartici / flash-u, dodavanje ploca
 * preko telefona ili NFC nalepnice na omotu - odluka jos nije doneta.
 */
#ifndef RECORDS_H
#define RECORDS_H

#include "lvgl.h"

typedef struct {
    const char *            title;
    const char *            artist;
    const char *            meta;        /* npr. "LP · 1959 · 33⅓ o/min" */
    const lv_image_dsc_t *  cover;       /* 300x300 */
    uint32_t                accent;      /* 0xRRGGBB - ambijentalni sjaj */
    uint32_t                label;       /* 0xRRGGBB - etiketa na vinilu */
} record_t;

uint32_t         records_count(void);
const record_t * records_get(uint32_t idx);
uint32_t         records_selected_index(void);
const record_t * records_selected(void);
void             records_select(uint32_t idx);

#endif
