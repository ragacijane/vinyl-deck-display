/**
 * main.cpp - vinyl deck na Waveshare ESP32-S3-Touch-LCD-5B (1024 x 600)
 *
 * Zamenjuje src/main.c (SDL). Pojacalo je i ovde SIMULIRANO (amp_hal_sim.c):
 * nijedan GPIO osim ekrana, dodira i njihovog I2C ekspandera se ne koristi.
 *
 * LVGL crta direktno u dva frame buffera (PSRAM), koji se menjaju na kraju
 * kadra, pa nema cepanja slike.
 */
#include <Arduino.h>
#include <Preferences.h>
#include <esp_display_panel.hpp>
#include <lvgl.h>
#include <stdarg.h>

extern "C" {
#include "amp_hal.h"
#include "records.h"
#include "ui.h"
}

using namespace esp_panel::board;
using namespace esp_panel::drivers;

static constexpr int BOUNCE_LINES = 20;     /* 600 / 20 = 30 delova: mora biti paran broj */
static constexpr uint32_t UI_TASK_STACK = 16 * 1024;

static TaskHandle_t s_ui_task;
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
    char buf[192];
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

IRAM_ATTR static bool on_frame_done(void * user)
{
    LV_UNUSED(user);
    BaseType_t yield = pdFALSE;
    if(s_ui_task) vTaskNotifyGiveFromISR(s_ui_task, &yield);
    return yield == pdTRUE;
}

static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px)
{
    LV_UNUSED(area);
    if(lv_display_flush_is_last(disp)) {
        auto * lcd = static_cast<LCD *>(lv_display_get_user_data(disp));
        lcd->switchFrameBufferTo(px);
        /* stari bafer sme da se menja tek kad je novi poceo da se prikazuje */
        ulTaskNotifyTake(pdTRUE, 0);
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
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
 * PRAVILO: dok ekran radi, flash se ne upisuje niti se cita kroz NVS.
 * Tada je kes iskljucen, a prekidi ekrana kopiraju sliku iz PSRAM-a kroz njega.
 * Ako se i jedan prekid izgubi, drajver (IDF 5.4, RESTART_IN_VSYNC) trajno
 * pobrka dva prelazna bafera i ostaju vodoravne linije do restarta.
 * Zato se izbor ostavi u RTC memoriji, ploca se restartuje, a upis u NVS se
 * uradi pre paljenja ekrana. */
struct Carry {
    uint32_t    magic;
    uint32_t    theme;
    uint32_t    record;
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
    records_select(s_carry.record);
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
    s_carry.record = records_selected_index();
    s_carry.amp = *amp_hal_get_state();
    s_carry.magic = CARRY_MAGIC;
    say("[TEMA] %u, restart\n", (unsigned)theme);
    auto * light = s_board->getBacklight();
    if(light) light->off();
    delay(50);
    ESP.restart();
}

/* Provera sa racunara, bez dodira (USB serijski port):
 *   0-5  izaberi temu       b  prodji jacinu 0-100-0 i izmeri brzinu crtanja */
static void serial_commands(void)
{
    if(!Serial.available()) return;
    int c = Serial.read();
    if(c >= '0' && c < '0' + (int)ui_theme_count()) {
        ui_theme_set(c - '0');      /* restartuje plocu ako je tema druga */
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
        }
        uint32_t total = millis() - t0;
        amp_hal_set_volume(before);
        ui_refresh_volume();
        say("[TEST] tema %u: %.1f kadrova/s, najsporiji %lu ms\n",
                      (unsigned)ui_theme_current(), 100000.0f / total, (unsigned long)worst);
    }
}

/* Na jezgru 0: prekidi ekrana ostaju na jezgru na kom su pokrenuti, pa ih
 * crtanje na jezgru 1 ne zadrzava. */
static bool start_display(void)
{
    auto * board = s_board = new Board();
    if(!board->init()) { say("[GRESKA] board init\n"); return false; }
    LCD * lcd = board->getLCD();
    if(!lcd) { say("[GRESKA] nema ekrana\n"); return false; }
    lcd->configFrameBufferNumber(2);
    static_cast<BusRGB *>(lcd->getBus())->configRGB_BounceBufferSize(lcd->getFrameWidth() * BOUNCE_LINES);
    if(!board->begin()) { say("[GRESKA] board begin\n"); return false; }

    return true;
}

static bool start_ui(void)
{
    Board * board = s_board;
    LCD * lcd = board->getLCD();
    const int w = lcd->getFrameWidth(), h = lcd->getFrameHeight();
    void * fb0 = lcd->getFrameBufferByIndex(0);
    void * fb1 = lcd->getFrameBufferByIndex(1);
    if(!fb0 || !fb1) { say("[GRESKA] frame bufferi\n"); return false; }
    say("[OK] ekran %dx%d\n", w, h);

    lv_init();
    lv_log_register_print_cb(lvgl_log_cb);
    lv_tick_set_cb([]() -> uint32_t { return millis(); });
    lv_display_t * disp = lv_display_create(w, h);
    lv_display_set_user_data(disp, lcd);
    lv_display_set_flush_cb(disp, flush_cb);
    /* fb0 se prikazuje prvi, pa LVGL pocinje crtanje u fb1 */
    lv_display_set_buffers(disp, fb1, fb0, w * h * 2, LV_DISPLAY_RENDER_MODE_DIRECT);
    lcd->attachRefreshFinishCallback(on_frame_done);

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
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    return true;
}

static void ui_task(void *)
{
    if(!start_ui()) {
        say("[GRESKA] UI nije pokrenut\n");
        vTaskDelete(nullptr);
    }
    uint32_t last = millis();
    for(;;) {
        uint32_t t0 = millis();
        uint32_t idle = lv_timer_handler();
        s_slowest_ms = LV_MAX(s_slowest_ms, millis() - t0);
        serial_commands();
        vTaskDelay(pdMS_TO_TICKS(LV_CLAMP(2, idle, 20)));
        if(millis() - last >= 5000) {
            say("[STAT] %lu kadrova za 5 s, najsporiji %lu ms, stek %u, radi %lu s\n",
                          (unsigned long)s_frames, (unsigned long)s_slowest_ms,
                          (unsigned)uxTaskGetStackHighWaterMark(nullptr), (unsigned long)(millis() / 1000));
            s_frames = 0;
            s_slowest_ms = 0;
            last = millis();
        }
    }
}

static void boot_task(void *)
{
    if(start_display()) xTaskCreatePinnedToCore(ui_task, "ui", UI_TASK_STACK, nullptr, 2, &s_ui_task, 1);
    else say("[GRESKA] ekran nije pokrenut\n");
    vTaskDelete(nullptr);
}

void setup()
{
    Serial.setTxBufferSize(2048);
    Serial.begin(115200);
    load_settings();
    say("Vinyl deck - simulirano pojacalo, tema %u, razlog starta %d\n",
         (unsigned)s_theme, (int)esp_reset_reason());
    xTaskCreatePinnedToCore(boot_task, "boot", 8 * 1024, nullptr, 2, nullptr, 0);
}

void loop() { vTaskDelay(portMAX_DELAY); }
