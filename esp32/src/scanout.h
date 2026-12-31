/**
 * scanout.h - slanje slike iz PSRAM-a ekranu (umesto ugradjenog u IDF 5.4.1)
 *
 * Ekran dobija sliku kroz dva mala bafera u internom RAM-u: dok se jedan salje,
 * drugi se puni. Drajver u Arduino-ESP32 3.2.0 (LCD_RGB_RESTART_IN_VSYNC) nikad
 * ne ponistava svoj brojac bafera. Ako se jednom izgubi neparan broj prekida,
 * do restarta puni bas onaj koji se upravo salje, pa se na pocetku svakog
 * dvadesetog reda vide ostaci stare slike (crtice uz levu ivicu, treperenje).
 *
 * Zato drajver radi bez svoje slike, a punjenje je ovde: pravi bafer se bira po
 * polozaju u slici, ne po brojacu. Vezuje se preko --wrap u platformio.ini.
 */
#pragma once
#include <stdint.h>

bool scanout_alloc(int width, int height);      /* dve slike; pre pokretanja ekrana */
bool scanout_running(void);                     /* da li su baferi poznati */
uint16_t * scanout_image(int i);                /* 0 = prva prikazana, 1 = skrivena */
void scanout_show(uint16_t * image);            /* od sledeceg kadra */
bool scanout_shown(void);                       /* da li je ekran presao na nju */
void scanout_wait(void);                        /* dok ne predje */
uint32_t scanout_corrections(void);             /* koliko puta je drajver ponudio pogresan bafer */
uint32_t scanout_skipped(void);                 /* punjenja preskocena zbog upisa u flash */
float scanout_load(void);                       /* % jezgra na punjenje, od proslog poziva */
uint32_t scanout_worst_us(void);                /* najduze punjenje od proslog poziva */
