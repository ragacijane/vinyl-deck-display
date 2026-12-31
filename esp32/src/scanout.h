/**
 * scanout.h - feeds the picture from PSRAM to the screen (replaces the IDF 5.4.1 code)
 *
 * The screen gets the picture through two small buffers in internal RAM: while one
 * is sent, the other is filled. The driver in Arduino-ESP32 3.2.0
 * (LCD_RGB_RESTART_IN_VSYNC) never resets its buffer counter. If an odd number of
 * interrupts is ever lost, until a restart it fills the very buffer being sent, and
 * leftovers show at the start of every 20th row (dashes at the left edge, flicker).
 *
 * So the driver runs without its own picture and the filling is done here: the buffer
 * is chosen by position in the picture, not by a counter. Hooked via --wrap in platformio.ini.
 */
#pragma once
#include <stdint.h>

bool scanout_alloc(int width, int height);      /* two pictures; before the screen starts */
bool scanout_running(void);                     /* are the buffers known */
uint16_t * scanout_image(int i);                /* 0 = shown first, 1 = hidden */
void scanout_show(uint16_t * image);            /* from the next frame */
bool scanout_shown(void);                       /* has the screen switched to it */
void scanout_wait(void);                        /* until it switches */
uint32_t scanout_corrections(void);             /* how often the driver offered the wrong buffer */
uint32_t scanout_skipped(void);                 /* fills skipped because of a flash write */
float scanout_load(void);                       /* % of the core spent filling, since the last call */
uint32_t scanout_worst_us(void);                /* longest fill since the last call */
