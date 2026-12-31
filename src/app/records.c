#include "records.h"

LV_IMAGE_DECLARE(img_cover_danube);

/* Izmisljen izvodjac i album - samo demonstracioni podaci. */
static const record_t s_record = {
    "Ponoćni Dunav", "Orkestar Tihe Reke", "LP · 1974 · 33⅓ o/min", &img_cover_danube, 0xE07A3A
};

const record_t * records_current(void) { return &s_record; }
