/**
 * main.cpp - vinyl deck na Waveshare ESP32-S3-Touch-LCD-5B (1024 x 600)
 *
 * Zamenjuje src/main.c (SDL). Pojacalo je i ovde SIMULIRANO (amp_hal_sim.c):
 * nijedan GPIO osim ekrana, dodira i njihovog I2C ekspandera se ne koristi.
 *
 * Slika za ekran je u PSRAM-u i ekran je stalno cita. Zato LVGL crta u internom
 * RAM-u, a u PSRAM ide samo gotov rezultat. Slike su dve (frame_pair.h): nova se
 * prikaze tek kad je cela gotova, pa se ne vidi kako se slaze.
 */
#include <Arduino.h>
#include <Preferences.h>
#include <esp_display_panel.hpp>
#include <lvgl.h>
#include <esp_task_wdt.h>
#include <stdarg.h>

#include "frame_pair.h"
#include "guard.h"
#include "scanout.h"

extern "C" {
#include "amp_hal.h"
#include "ui.h"
}

using namespace esp_panel::board;
using namespace esp_panel::drivers;

static constexpr int BOUNCE_LINES = 20;     /* 600 / 20 = 30 delova: mora biti paran broj */
static constexpr int LINE_US = 65;           /* trajanje reda: 1368 taktova na 21 MHz */
static constexpr int DRAW_LINES = 20;       /* 1024 x 20 x 2 = 40 KB; interni RAM treba i za WiFi */
static constexpr uint32_t UI_TASK_STACK = 10 * 1024;

static FramePair s_pair;
static uint32_t s_frames;
static uint32_t s_slowest_ms;

/* Ispis ne sme da zaustavi UI: ako racunar ne cita port, poruka se odbacuje.
 * (Serial.setTxTimeoutMs(0) u Arduino 3.2.0 tada ulazi u beskonacnu petlju.) */
static void log_text(const char * text)
{
    size_t len = strlen(text);
    if(Serial.availableForWrite() >= (int)len) Serial.write((const uint8_t *)text, len);
}

static void vsay(const char * fmt, va_list ap)
{
    char buf[256];
    vsnprintf(buf, sizeof buf, fmt, ap);
    log_text(buf);
}

static void say(const char * fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsay(fmt, ap);
    va_end(ap);
}

extern "C" void hal_log_printf(const char * fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsay(fmt, ap);
    va_end(ap);
}

static void lvgl_log_cb(lv_log_level_t level, const char * text)
{
    LV_UNUSED(level);
    log_text(text);
}

/* Ceka se na pocetku sledeceg kadra, a ne na kraju ovog: crtanje za to vreme
 * vec tece. Slike se citaju i pisu kroz isti kes, pa ne treba upis kesa. */
static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px)
{
    static bool first = true;
    if(first) {
        scanout_wait();
        s_pair.sync();
    }
    s_pair.write(area->x1, area->y1, area->x2, area->y2, reinterpret_cast<const uint16_t *>(px));
    first = lv_display_flush_is_last(disp);
    if(first) {
        scanout_show(s_pair.swap());
        s_frames++;
    }
    lv_display_flush_ready(disp);
}

static void touch_cb(lv_indev_t * indev, lv_indev_data_t * data)
{
    static lv_point_t last;
    auto * touch = static_cast<Touch *>(lv_indev_get_user_data(indev));
    TouchPoint p;
    if(touch->readPoints(&p, 1, 0) > 0) {
        last.x = p.x;
        last.y = p.y;
        data->state = LV_INDEV_STATE_PRESSED;
    }
    else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
    data->point = last;
}

/* ---------------------------------------------------------------- pamcenje teme
 * PRAVILO: dok ekran radi, u flash (NVS, OTA, fajlovi) pise samo zadatak
 * vezan za jezgro 1. Upis iskljuci kes iza kog je slika. Prekid ekrana je na
 * jezgru 1, pa upis pokrenut odatle ne moze da ga zatekne usred kopiranja; sa
 * jezgra 0 (WiFi, Bluetooth) moze, i to rusi program. Slika svejedno moze da trepne.
 * Izbor teme to zaobilazi: ostavi se u RTC memoriji, ploca se restartuje, a upis
 * u NVS se uradi pre paljenja ekrana. Za WiFi: WiFi.persistent(false). */
struct Carry {
    uint32_t    magic;
    uint32_t    theme;
    amp_state_t amp;
};
static constexpr uint32_t CARRY_MAGIC = 0x5EC7DEC4;
RTC_NOINIT_ATTR static Carry s_carry;
static Board * s_board;
static uint32_t s_theme;
static bool s_carried;

/* zvati pre paljenja ekrana */
static void load_settings(void)
{
    s_carried = esp_reset_reason() == ESP_RST_SW && s_carry.magic == CARRY_MAGIC;
    s_carry.magic = 0;
    Preferences prefs;
    if(!prefs.begin("deck", false)) {
        say("[GRESKA] NVS\n");
        if(s_carried) s_theme = s_carry.theme;
        return;
    }
    if(s_carried) {
        s_theme = s_carry.theme;
        prefs.putUInt("theme", s_theme);
    }
    else s_theme = prefs.getUInt("theme", 0);
    prefs.end();
}

static void restore_state(void)
{
    if(!s_carried) return;
    amp_hal_set_source(s_carry.amp.source);
    amp_hal_set_volume(s_carry.amp.volume);
    amp_hal_set_mute(s_carry.amp.muted);
    amp_hal_set_bass(s_carry.amp.bass_db);
    amp_hal_set_treble(s_carry.amp.treble_db);
    amp_hal_set_balance(s_carry.amp.balance);
}

static void change_theme(uint32_t theme)
{
    s_carry.theme = theme;
    s_carry.amp = *amp_hal_get_state();
    s_carry.magic = CARRY_MAGIC;
    say("[TEMA] %u, restart\n", (unsigned)theme);
    auto * light = s_board->getBacklight();
    if(light) light->off();
    delay(50);
    ESP.restart();
}

/* Provera sa racunara, bez dodira (USB serijski port):
 *   0-1  izaberi temu       b  prodji jacinu 0-100-0 i izmeri brzinu crtanja
 *   p    podesavanja: otvori, pomeri bas gore-dole, zatvori */
static void serial_commands(void)
{
    if(!Serial.available()) return;
    int c = Serial.read();
    if(c >= '0' && c < '0' + (int)ui_theme_count()) {
        ui_theme_set(c - '0');      /* restartuje plocu ako je tema druga */
    }
    else if(c == 'p') {
        const int32_t bass = amp_hal_get_state()->bass_db;
        scanout_worst_us();
        uint32_t t = millis();
        ui_show_settings();
        lv_refr_now(nullptr);
        const uint32_t open_ms = millis() - t;
        t = millis();
        for(int i = 0; i < 40; i++) {
            amp_hal_set_bass(i < 20 ? i - 10 : 30 - i);
            ui_refresh_all();
            lv_refr_now(nullptr);
            guard_feed();
        }
        const uint32_t move_ms = millis() - t;
        amp_hal_set_bass(bass);
        ui_refresh_all();
        t = millis();
        ui_show_main();
        lv_refr_now(nullptr);
        say("[TEST] otvaranje %lu ms, klizac %.1f kadrova/s, povratak %lu ms, najduze punjenje %lu us (granica %d)\n",
            (unsigned long)open_ms, 40000.0f / move_ms, (unsigned long)(millis() - t),
            (unsigned long)scanout_worst_us(), BOUNCE_LINES * LINE_US);
    }
    else if(c == 'b') {
        const int32_t before = amp_hal_get_state()->volume;
        uint32_t worst = 0, t0 = millis();
        for(int i = 0; i < 100; i++) {
            uint32_t t = millis();
            amp_hal_set_volume(i < 50 ? i * 2 : 200 - i * 2);
            ui_refresh_volume();
            lv_refr_now(nullptr);
            worst = LV_MAX(worst, millis() - t);
            guard_feed();
        }
        uint32_t total = millis() - t0;
        amp_hal_set_volume(before);
        ui_refresh_volume();
        say("[TEST] tema %u: %.1f kadrova/s, najsporiji %lu ms\n",
                      (unsigned)ui_theme_current(), 100000.0f / total, (unsigned long)worst);
    }
}

/* Na jezgru 1, zajedno sa crtanjem. Prekidi ekrana ostaju na jezgru na kom su
 * pokrenuti. Kad su na drugom jezgru, crtanje i slanje slike se otimaju za
 * PSRAM, punjenje zakasni i slika zaigra. Ovako prekid zaustavi crtanje, pa
 * uvek ima memoriju za sebe, a jezgro 0 ostaje slobodno za WiFi i Bluetooth. */
static bool start_display(void)
{
    auto * board = s_board = new Board();
    if(!board->init()) { say("[GRESKA] board init\n"); return false; }
    LCD * lcd = board->getLCD();
    if(!lcd) { say("[GRESKA] nema ekrana\n"); return false; }
    if(!scanout_alloc(lcd->getFrameWidth(), lcd->getFrameHeight())) { say("[GRESKA] memorija za sliku\n"); return false; }
    static_cast<BusRGB *>(lcd->getBus())->configRGB_BounceBufferSize(lcd->getFrameWidth() * BOUNCE_LINES);
    if(!board->begin()) { say("[GRESKA] board begin\n"); return false; }
    if(!scanout_running()) { say("[GRESKA] slanje slike\n"); return false; }
    return true;
}

static bool start_ui(void)
{
    Board * board = s_board;
    LCD * lcd = board->getLCD();
    const int w = lcd->getFrameWidth(), h = lcd->getFrameHeight();
    const size_t draw_size = w * DRAW_LINES * 2;
    void * draw = heap_caps_malloc(draw_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if(!draw) { say("[GRESKA] baferi za sliku\n"); return false; }
    say("[OK] ekran %dx%d\n", w, h);

    lv_init();
    lv_log_register_print_cb(lvgl_log_cb);
    lv_tick_set_cb([]() -> uint32_t { return millis(); });
    lv_display_t * disp = lv_display_create(w, h);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_set_buffers(disp, draw, nullptr, draw_size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    s_pair.init(scanout_image(0), scanout_image(1), w);

    Touch * touch = board->getTouch();
    if(touch) {
        lv_indev_t * indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_user_data(indev, touch);
        lv_indev_set_read_cb(indev, touch_cb);
        say("[OK] dodir\n");
    }
    else say("[GRESKA] nema dodira\n");

    amp_hal_init();
    restore_state();
    ui_theme_on_change(change_theme);
    ui_init(s_theme);
    say("[OK] UI spreman, slobodno: interni RAM %u, PSRAM %u\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram());
    return true;
}

/* svakih 5 s; vraca najkraci razmak izmedju dva kruga crtanja */
static uint32_t health_check(void)
{
    const guard_state_t heat = guard_check();
    say("[STAT] %lu kadrova za 5 s, najsporiji %lu ms, ispravljenih bafera %lu, radi %lu s\n",
        (unsigned long)s_frames, (unsigned long)s_slowest_ms,
        (unsigned long)scanout_corrections(), (unsigned long)(millis() / 1000));
    say("[STAT] cip %.0f C, punjenje ekrana %.1f%% jezgra 1, najduze %lu us (granica %d), preskoceno %lu, interni RAM %u (najmanje %u, u komadu %u), stek %u\n",
        guard_temp(), scanout_load(), (unsigned long)scanout_worst_us(), BOUNCE_LINES * LINE_US, (unsigned long)scanout_skipped(),
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
        (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    s_frames = 0;
    s_slowest_ms = 0;
    if(heat == GUARD_HOT) {
        say("[ZASTITA] cip %.0f C: gasim ekran i hladim 2 minuta\n", guard_temp());
        amp_hal_set_mute(true);
        if(auto * light = s_board->getBacklight()) light->off();
        delay(50);
        guard_cool_down();
    }
    if(heat == GUARD_WARM) say("[ZASTITA] cip %.0f C: crtam redje\n", guard_temp());
    return heat == GUARD_WARM ? 100 : 2;
}

static void ui_task(void *)
{
    guard_watch_task();     /* ako se crtanje zaglavi, ploca se sama restartuje */
    if(!start_ui()) {
        say("[GRESKA] UI nije pokrenut\n");
        esp_task_wdt_delete(nullptr);
        vTaskDelete(nullptr);
    }
    uint32_t last = millis(), min_pause = 2;
    for(;;) {
        guard_feed();
        uint32_t t0 = millis();
        uint32_t idle = lv_timer_handler();
        s_slowest_ms = LV_MAX(s_slowest_ms, millis() - t0);
        serial_commands();
        /* prepisi promene u skrivenu sliku odmah, dok se nista ne crta: posle
         * promene celog ekrana to je 1,2 MB i inace bi kocilo prvi sledeci klik */
        if(s_pair.stale() && scanout_shown()) s_pair.sync();
        vTaskDelay(pdMS_TO_TICKS(LV_MAX(min_pause, LV_MIN(idle, 20))));
        if(millis() - last >= 5000) {
            min_pause = health_check();
            last = millis();
        }
    }
}

static void boot_task(void *)
{
    if(start_display()) xTaskCreatePinnedToCore(ui_task, "ui", UI_TASK_STACK, nullptr, 2, nullptr, 1);
    else say("[GRESKA] ekran nije pokrenut\n");
    vTaskDelete(nullptr);
}

void setup()
{
    Serial.setTxBufferSize(2048);
    Serial.begin(115200);
    guard_begin();          /* pre svega ostalog: mozda treba da se ohladi */
    load_settings();
    say("Vinyl deck - simulirano pojacalo, tema %u, razlog starta %d, padova zaredom %lu, cip %.0f C\n",
        (unsigned)s_theme, (int)esp_reset_reason(), (unsigned long)guard_crashes(), guard_temp());
    xTaskCreatePinnedToCore(boot_task, "boot", 8 * 1024, nullptr, 2, nullptr, 1);
}

void loop() { vTaskDelay(portMAX_DELAY); }
