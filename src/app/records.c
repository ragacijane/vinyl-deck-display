#include "records.h"

LV_IMAGE_DECLARE(img_cover_blue_hour);
LV_IMAGE_DECLARE(img_cover_danube);
LV_IMAGE_DECLARE(img_cover_neon);
LV_IMAGE_DECLARE(img_cover_autumn);

/* Izmisljeni izvodjaci i albumi - samo demonstracioni podaci. */
static const record_t s_records[] = {
    { "Ponoćni Dunav", "Orkestar Tihe Reke", "LP · 1974 · 33⅓ o/min",
      &img_cover_danube,    0xE07A3A, 0xC8552E },
    { "Plavi sat",     "Kvartet Marlow",     "LP · 1959 · 33⅓ o/min",
      &img_cover_blue_hour, 0x3E6FB0, 0xE9DFC8 },
    { "Neonski puls",  "Sintija Vektor",     "Maxi singl · 1984 · 45 o/min",
      &img_cover_neon,      0xC0408A, 0x2FC4C2 },
    { "Jesenja svita", "Kamerni ansambl Opus 7", "LP · 1968 · 33⅓ o/min",
      &img_cover_autumn,    0xC08A3E, 0x2E4A3A },
};

static uint32_t s_selected;

uint32_t records_count(void)             { return sizeof(s_records) / sizeof(s_records[0]); }
const record_t * records_get(uint32_t i) { return i < records_count() ? &s_records[i] : NULL; }
uint32_t records_selected_index(void)    { return s_selected; }
const record_t * records_selected(void)  { return &s_records[s_selected]; }

void records_select(uint32_t idx)
{
    if(idx < records_count()) s_selected = idx;
}
