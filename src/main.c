/**
 * main.c - SDL simulator (macOS / Linux / Windows)
 *
 * Na ESP32 ovaj fajl se zamenjuje inicijalizacijom panela, touch
 * kontrolera i LVGL tick-a; ui_init() i amp_hal ostaju isti.
 *
 * Opcije:
 *   --zoom N           uvecaj prozor N puta (npr. 2 na Retina ekranu)
 *   --theme N          pocetna tema 0-5
 *   --screenshot DIR   napravi snimke ekrana (PPM) u DIR i izadji
 *
 * Tastatura / tockic misa glume FIZICKE kontrole buduceg uredjaja
 * (idu kroz amp_hal, pa UI dobija obavestenje kao od pravog hardvera):
 *   strelice gore/dole, + / -, tockic misa   jacina
 *   M                                        mute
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

/* ---------------------------------------------------------------- simulirane fizicke kontrole */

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

/* ---------------------------------------------------------------- snimci ekrana */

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
    run_for(1200);                          /* pocetna animacija */
    save_ppm(dir, "01_glavni_ekran");

    ui_dev_open_record_picker();
    run_for(400);
    save_ppm(dir, "02_izbor_ploce");
    ui_dev_close_overlays();

    records_select(1);
    amp_hal_set_volume(58);
    amp_hal_set_mute(true);
    ui_refresh_all();
    run_for(300);
    save_ppm(dir, "03_druga_ploca_mute");

    amp_hal_set_mute(false);
    ui_refresh_all();
    ui_dev_open_source_picker();
    run_for(400);
    save_ppm(dir, "04_izbor_izvora");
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
    save_ppm(dir, "06_podesavanje_tona");

    ui_dev_open_theme_picker();
    run_for(400);
    save_ppm(dir, "07_izbor_teme");
    ui_dev_close_overlays();

    static const char * names[] = { "", "08_retro_radio", "09_vu_metri", "10_lampas", "11_hifi_80", "12_minimal" };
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
    /* povratak na prvu temu mora ponovo da popuni pozadinu */
    ui_theme_set(0);
    amp_hal_set_mute(false);
    ui_refresh_all();
    ui_show_main();
    run_for(300);
    save_ppm(dir, "x_opet_vinyl");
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
            printf("Upotreba: %s [--zoom N] [--theme 0-5] [--screenshot DIR]\n", argv[0]);
            return 1;
        }
    }

    setvbuf(stdout, NULL, _IOLBF, 0);   /* [HAL-SIM] linije odmah u terminal/log */
    lv_init();
    lv_display_t * disp = lv_sdl_window_create(HOR_RES, VER_RES);
    if(!disp) {
        fprintf(stderr, "Ne mogu da otvorim SDL prozor.\n");
        return 1;
    }
    lv_sdl_window_set_title(disp, "Hi-Fi pojacalo · LVGL prototip 1024x600");
    if(zoom > 1) lv_sdl_window_set_zoom(disp, (uint8_t)zoom);
    lv_sdl_mouse_create();
    SDL_AddEventWatch(sdl_watch, NULL);

    amp_hal_init();
    ui_init((uint32_t)theme);

    if(shot_dir) {
        make_screenshots(shot_dir);
        return 0;
    }

    printf("Prototip radi. Misem: sve kontrole. Tastatura: strelice/+/- = jacina, M = mute.\n");
    while(1) {
        uint32_t idle = lv_timer_handler();
        if(idle > 16) idle = 16;
        SDL_Delay(idle);
    }
    return 0;
}
