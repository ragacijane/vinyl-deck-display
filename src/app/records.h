/**
 * records.h - ploca koja je prikazana na ekranu
 *
 * Obican gramofon ne salje nikakve podatke o albumu, pa je ovde jedna
 * ugradjena demo ploca. Rucni izbor iz kataloga je na grani "sest-tema".
 */
#ifndef RECORDS_H
#define RECORDS_H

#include "lvgl.h"

typedef struct {
    const char *            title;
    const char *            artist;
    const char *            meta;        /* npr. "LP · 1959 · 33⅓ o/min" */
    const lv_image_dsc_t *  cover;       /* 375x375 */
    uint32_t                accent;      /* 0xRRGGBB - ambijentalni sjaj */
} record_t;

const record_t * records_current(void);

#endif
