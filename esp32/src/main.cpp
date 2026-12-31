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
#include <soc/gdma_channel.h>
#include <soc/gdma_struct.h>
#include <soc/lcd_cam_struct.h>
#include <stdarg.h>

extern "C" {
#include "amp_hal.h"
#include "ui.h"
}

using namespace esp_panel::board;
using namespace esp_panel::drivers;

static constexpr int BOUNCE_LINES = 10;
static constexpr uint32_t UI_TASK_STACK = 16 * 1024;

static TaskHandle_t s_ui_task;
static uint32_t s_frames;
static uint32_t s_slowest_ms;

extern "C" void hal_log_printf(const char * fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    Serial.print(buf);
}

static void lvgl_log_cb(lv_log_level_t level, const char * text)
{
    LV_UNUSED(level);
    Serial.print(text);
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

/* Dok traje upis u flash, kes je iskljucen, a prekidi ekrana kopiraju sliku iz
 * PSRAM-a kroz taj kes, pa bi upis oborio program. Zato se ti prekidi zaustave;
 * drajver posle toga sam pokrene prenos ispocetka na sledecem VSYNC-u.
 * Zvati samo iz UI zadatka (prekidi ekrana su na istom jezgru). */
class DisplayIrqPause {
public:
    DisplayIrqPause()
    {
        for(auto & ch : GDMA.channel) {
            if(ch.out.peri_sel.sel == SOC_GDMA_TRIG_PERIPH_LCD0) m_dma = &ch.out.int_ena.val;
        }
        m_lcd_ena = LCD_CAM.lc_dma_int_ena.val;
        LCD_CAM.lc_dma_int_ena.val = 0;
        if(m_dma) {
            m_dma_ena = *m_dma;
            *m_dma = 0;
        }
    }
    ~DisplayIrqPause()
    {
        if(m_dma) *m_dma = m_dma_ena;
        LCD_CAM.lc_dma_int_ena.val = m_lcd_ena;
    }
private:
    volatile uint32_t * m_dma = nullptr;
    uint32_t m_dma_ena = 0, m_lcd_ena = 0;
};

static void save_theme(uint32_t theme)
{
    DisplayIrqPause pause;
    Preferences prefs;
    if(prefs.begin("deck", false)) {
        prefs.putUInt("theme", theme);
        prefs.end();
    }
    Serial.printf("[TEMA] %u\n", (unsigned)theme);
}

/* Provera sa racunara, bez dodira (USB serijski port):
 *   0-5  izaberi temu       b  prodji jacinu 0-100-0 i izmeri brzinu crtanja */
static void serial_commands(void)
{
    if(!Serial.available()) return;
    int c = Serial.read();
    if(c >= '0' && c < '0' + (int)ui_theme_count()) {
        uint32_t t0 = millis();
        ui_theme_set(c - '0');
        ui_show_main();
        lv_refr_now(nullptr);
        Serial.printf("[TEST] tema %c za %lu ms, slobodno PSRAM %u\n", c,
                      (unsigned long)(millis() - t0), (unsigned)ESP.getFreePsram());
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
        Serial.printf("[TEST] tema %u: %.1f kadrova/s, najsporiji %lu ms\n",
                      (unsigned)ui_theme_current(), 100000.0f / total, (unsigned long)worst);
    }
}

static bool start_all(void)
{
    auto * board = new Board();
    if(!board->init()) { Serial.println("[GRESKA] board init"); return false; }
    LCD * lcd = board->getLCD();
    if(!lcd) { Serial.println("[GRESKA] nema ekrana"); return false; }
    lcd->configFrameBufferNumber(2);
    static_cast<BusRGB *>(lcd->getBus())->configRGB_BounceBufferSize(lcd->getFrameWidth() * BOUNCE_LINES);
    if(!board->begin()) { Serial.println("[GRESKA] board begin"); return false; }

    const int w = lcd->getFrameWidth(), h = lcd->getFrameHeight();
    void * fb0 = lcd->getFrameBufferByIndex(0);
    void * fb1 = lcd->getFrameBufferByIndex(1);
    if(!fb0 || !fb1) { Serial.println("[GRESKA] frame bufferi"); return false; }
    Serial.printf("[OK] ekran %dx%d\n", w, h);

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
        Serial.println("[OK] dodir");
    }
    else Serial.println("[GRESKA] nema dodira");

    amp_hal_init();
    Preferences prefs;
    uint32_t theme = 0;
    if(prefs.begin("deck", true)) {
        theme = prefs.getUInt("theme", 0);
        prefs.end();
    }
    ui_theme_on_change(save_theme);
    ui_init(theme);
    Serial.printf("[OK] UI spreman, slobodno: interni RAM %u, PSRAM %u\n",
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    return true;
}

static void ui_task(void *)
{
    if(!start_all()) {
        Serial.println("[GRESKA] UI nije pokrenut");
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
            Serial.printf("[STAT] %lu kadrova za 5 s, najsporiji %lu ms, stek %u, radi %lu s\n",
                          (unsigned long)s_frames, (unsigned long)s_slowest_ms,
                          (unsigned)uxTaskGetStackHighWaterMark(nullptr), (unsigned long)(millis() / 1000));
            s_frames = 0;
            s_slowest_ms = 0;
            last = millis();
        }
    }
}

void setup()
{
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);   /* bez racunara na USB-u ispis ne sme da koci UI */
    delay(300);
    Serial.println("Vinyl deck - simulirano pojacalo");
    xTaskCreatePinnedToCore(ui_task, "ui", UI_TASK_STACK, nullptr, 2, &s_ui_task, 1);
}

void loop() { vTaskDelay(portMAX_DELAY); }
