/**
 * ui_face.h - teme glavnog ekrana i zajednicki delovi za njih
 *
 * Nova tema = jedan ui_face_*.c sa create() i refresh() + red u tabeli
 * s_faces u ui.c. Istovremeno postoji samo ekran izabrane teme.
 */
#ifndef UI_FACE_H
#define UI_FACE_H

#include "ui_internal.h"

typedef struct {
    const char * name;
    uint32_t     bg, fg, accent;                     /* slicica u izboru teme */
    lv_obj_t * (*create)(void);
    void       (*refresh)(uint32_t what, bool animate);
} ui_face_t;

extern const ui_face_t ui_face_vinyl, ui_face_radio, ui_face_vu,
                       ui_face_nixie, ui_face_eighties, ui_face_minimal;

uint32_t          ui_face_count(void);
const ui_face_t * ui_face_get(uint32_t i);

/* ---------------------------------------------------------------- pozadina
 * Jedan RGB565 bafer preko celog ekrana, zajednicki za sve teme.
 * Tema ga popuni pri izradi (ui_px), pa se posle samo kopira. */
#define UI_W 1024
#define UI_H 600
uint16_t * ui_backdrop_px(void);                     /* NULL ako nema memorije */
lv_obj_t * ui_backdrop_create(lv_obj_t * scr);
void       ui_backdrop_commit(lv_obj_t * img);

/* boja 0..255 po kanalu -> RGB565 uz dithering (manje stepenica) */
static inline uint16_t ui_px(int32_t x, int32_t y, int32_t r, int32_t g, int32_t b)
{
    static const uint8_t bayer[4][4] = {
        {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}
    };
    int32_t d = bayer[y & 3][x & 3];
    r = LV_CLAMP(0, r + d / 2, 255);
    g = LV_CLAMP(0, g + d / 4, 255);
    b = LV_CLAMP(0, b + d / 2, 255);
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

/* pseudo-slucajni sum 0..255, isti pri svakom crtanju */
static inline int32_t ui_noise(uint32_t x, uint32_t y)
{
    uint32_t h = x * 374761393u + y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (int32_t)((h ^ (h >> 16)) & 0xFF);
}

/* ---------------------------------------------------------------- kontrole */
typedef struct {
    uint32_t bg, bg_on, fg, fg_on, border;
    int32_t  radius;
} ui_btn_look_t;

lv_obj_t * ui_face_button(lv_obj_t * scr, const ui_btn_look_t * look, int32_t x, int32_t y,
                          int32_t w, int32_t h, const char * text, const lv_font_t * font);
/* gotove radnje za dugmad */
void ui_act_step(lv_obj_t * btn, int32_t step);
void ui_act_mute(lv_obj_t * btn);
void ui_act_sources(lv_obj_t * btn);
void ui_act_records(lv_obj_t * btn);
void ui_act_settings(lv_obj_t * btn);

/* nevidljiva povrsina: prevlacenje levo-desno menja jacinu 0..100 */
lv_obj_t * ui_drag_area(lv_obj_t * scr, int32_t x, int32_t y, int32_t w, int32_t h);
lv_obj_t * ui_face_slider(lv_obj_t * scr, int32_t x, int32_t y, int32_t w,
                          uint32_t track, uint32_t fill, uint32_t knob);
lv_obj_t * ui_plain_rect(lv_obj_t * parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);

/* jacina po kanalu posle balansa i mute-a, 0..100 */
void         ui_level_lr(int32_t * l, int32_t * r);
const char * ui_source_name(void);                   /* "PHONO" / "BLUETOOTH DEMO" */
const char * ui_now_title(void);
const char * ui_now_artist(void);

#endif
