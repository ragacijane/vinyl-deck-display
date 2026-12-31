/**
 * main.c - SDL simulator (macOS / Linux / Windows)
 *
 * On the ESP32 this file is replaced by esp32/src/main.cpp (panel, touch,
 * LVGL tick); ui_init() and amp_hal stay the same.
 *
 * Options:
 *   --zoom N           enlarge the window N times (e.g. 2 on a Retina screen)
 *   --theme N          start theme 0-5
 *   --screenshot DIR   save screenshots (PPM) to DIR and exit
 *
 * The keyboard / mouse wheel act as the PHYSICAL controls of the future device
 * (they go through amp_hal, so the UI is notified as if by real hardware):
 *   arrow keys, + / -, mouse wheel   volume
 *   M                               mute
 */
#include "lvgl.h"
#include LV_SDL_INCLUDE_PATH

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "amp_hal.h"
#include "amp_hal_sim.h"
#include "records.h"
#include "ui.h"

#define HOR_RES 1024
#define VER_RES 600

/* ---------------------------------------------------------------- simulated physical controls */

static int sdl_watch(void * user, SDL_Event * ev)
{
    (void)user;
    if(ev->type == SDL_KEYDOWN) {
        switch(ev->key.keysym.sym) {
            case SDLK_UP: case SDLK_RIGHT: case SDLK_PLUS: case SDLK_EQUALS: case SDLK_KP_PLUS:
                amp_hal_sim_knob(+1); break;
            case SDLK_DOWN: case SDLK_LEFT: case SDLK_MINUS: case SDLK_KP_MINUS:
                amp_hal_sim_knob(-1); break;
            case SDLK_m:
                if(!ev->key.repeat) amp_hal_sim_mute_button();
                break;
            default: break;
        }
    }
    else if(ev->type == SDL_MOUSEWHEEL) {
        int dy = ev->wheel.y;
        if(ev->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) dy = -dy;
        if(dy) amp_hal_sim_knob(dy > 0 ? 1 : -1);
    }
    return 1;
}

/* ---------------------------------------------------------------- screenshots */

static void run_for(uint32_t ms)
{
    uint32_t start = SDL_GetTicks();
    while(SDL_GetTicks() - start < ms) {
        lv_timer_handler();
        SDL_Delay(5);
    }
}

static bool save_ppm(const char * dir, const char * name)
{
    lv_obj_t * scr = lv_screen_active();
    lv_draw_buf_t * snap = lv_snapshot_take(scr, LV_COLOR_FORMAT_RGB565);
    if(!snap) return false;

    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE * f = fopen(path, "wb");
    if(!f) { lv_draw_buf_destroy(snap); return false; }

    uint32_t w = snap->header.w, h = snap->header.h, stride = snap->header.stride;
    fprintf(f, "P6\n%u %u\n255\n", (unsigned)w, (unsigned)h);
    for(uint32_t y = 0; y < h; y++) {
        const uint16_t * row = (const uint16_t *)(snap->data + y * stride);
        for(uint32_t x = 0; x < w; x++) {
            uint16_t c = row[x];
            uint8_t rgb[3] = {
                (uint8_t)(((c >> 11) & 0x1F) * 255 / 31),
                (uint8_t)(((c >> 5) & 0x3F) * 255 / 63),
                (uint8_t)((c & 0x1F) * 255 / 31),
            };
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    lv_draw_buf_destroy(snap);
    printf("[SCREENSHOT] %s\n", path);
    return true;
}

static void make_screenshots(const char * dir)
{
    run_for(1200);                          /* let the UI settle */
    save_ppm(dir, "01_vinyl");

    ui_dev_open_record_picker();
    run_for(400);
    save_ppm(dir, "02_record_picker");
    ui_dev_close_overlays();

    records_select(1);
    amp_hal_set_volume(58);
    amp_hal_set_mute(true);
    ui_refresh_all();
    run_for(300);
    save_ppm(dir, "03_vinyl_mute");

    amp_hal_set_mute(false);
    ui_refresh_all();
    ui_dev_open_source_picker();
    run_for(400);
    save_ppm(dir, "04_source_picker");
    ui_dev_close_overlays();

    amp_hal_set_source(AMP_SOURCE_BLUETOOTH_DEMO);
    ui_refresh_all();
    run_for(300);
    save_ppm(dir, "05_bluetooth_demo");

    amp_hal_set_source(AMP_SOURCE_PHONO);
    amp_hal_set_bass(4);
    amp_hal_set_treble(-3);
    amp_hal_set_balance(-2);
    ui_refresh_all();
    ui_show_settings();
    run_for(300);
    save_ppm(dir, "06_tone_settings");

    ui_dev_open_theme_picker();
    run_for(400);
    save_ppm(dir, "07_theme_picker");
    ui_dev_close_overlays();

    static const char * names[] = { "", "08_retro_radio", "09_vu_meters", "10_nixie", "11_hifi_80s", "12_minimal" };
    amp_hal_set_balance(-2);
    records_select(0);
    for(uint32_t i = 1; i < ui_theme_count(); i++) {
        ui_theme_set(i);
        amp_hal_set_volume(58);
        amp_hal_set_mute(false);
        ui_refresh_all();
        ui_show_main();
        run_for(300);
        save_ppm(dir, names[i]);
        amp_hal_set_volume(100);
        amp_hal_set_mute(true);
        ui_refresh_all();
        run_for(200);
        char muted[40];
        snprintf(muted, sizeof muted, "x%s_mute", names[i]);
        save_ppm(dir, muted);
    }
    /* going back to the first theme must repaint the backdrop */
    ui_theme_set(0);
    amp_hal_set_mute(false);
    ui_refresh_all();
    ui_show_main();
    run_for(300);
    save_ppm(dir, "x_vinyl_again");
}

/* ---------------------------------------------------------------- main */

int main(int argc, char ** argv)
{
    const char * shot_dir = NULL;
    int zoom = 1;
    int theme = 0;
    for(int i = 1; i < argc; i++) {
        if(!strcmp(argv[i], "--screenshot") && i + 1 < argc) shot_dir = argv[++i];
        else if(!strcmp(argv[i], "--zoom") && i + 1 < argc) zoom = atoi(argv[++i]);
        else if(!strcmp(argv[i], "--theme") && i + 1 < argc) theme = atoi(argv[++i]);
        else {
            printf("Usage: %s [--zoom N] [--theme 0-5] [--screenshot DIR]\n", argv[0]);
            return 1;
        }
    }

    setvbuf(stdout, NULL, _IOLBF, 0);   /* print [HAL-SIM] lines right away */
    lv_init();
    lv_display_t * disp = lv_sdl_window_create(HOR_RES, VER_RES);
    if(!disp) {
        fprintf(stderr, "Cannot open the SDL window.\n");
        return 1;
    }
    lv_sdl_window_set_title(disp, "Vinyl deck display · simulator 1024x600");
    if(zoom > 1) lv_sdl_window_set_zoom(disp, (uint8_t)zoom);
    lv_sdl_mouse_create();
    SDL_AddEventWatch(sdl_watch, NULL);

    amp_hal_init();
    ui_init((uint32_t)theme);

    if(shot_dir) {
        make_screenshots(shot_dir);
        return 0;
    }

    printf("Running. Mouse: all controls. Keyboard: arrows/+/- = volume, M = mute.\n");
    while(1) {
        uint32_t idle = lv_timer_handler();
        if(idle > 16) idle = 16;
        SDL_Delay(idle);
    }
    return 0;
}
