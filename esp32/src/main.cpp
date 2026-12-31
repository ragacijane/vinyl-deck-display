/**
 * main.cpp - vinyl deck on the Waveshare ESP32-S3-Touch-LCD-5B (1024 x 600)
 *
 * Replaces src/main.c (SDL). The amplifier is SIMULATED here too (amp_hal_sim.c):
 * no GPIO is used except for the screen, touch and their I2C expander.
 *
 * LVGL draws directly into two frame buffers (PSRAM) that are swapped at the end
 * of a frame, so the picture does not tear.
 */
#include <Arduino.h>
#include <esp_display_panel.hpp>
#include <lvgl.h>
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

/* Log text is dropped if the computer is not reading the port.
 * setTxTimeoutMs(0) froze the program for good in that case. */
static void log_text(const char * t)
{
    size_t n = strlen(t);
    if(Serial.availableForWrite() >= (int)n) Serial.write((const uint8_t *)t, n);
}

extern "C" void hal_log_printf(const char * fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    log_text(buf);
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
        /* the old buffer may be changed only once the new one is on screen */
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

static bool start_all(void)
{
    auto * board = new Board();
    if(!board->init()) { Serial.println("[ERROR] board init"); return false; }
    LCD * lcd = board->getLCD();
    if(!lcd) { Serial.println("[ERROR] no screen"); return false; }
    lcd->configFrameBufferNumber(2);
    static_cast<BusRGB *>(lcd->getBus())->configRGB_BounceBufferSize(lcd->getFrameWidth() * BOUNCE_LINES);
    if(!board->begin()) { Serial.println("[ERROR] board begin"); return false; }

    const int w = lcd->getFrameWidth(), h = lcd->getFrameHeight();
    void * fb0 = lcd->getFrameBufferByIndex(0);
    void * fb1 = lcd->getFrameBufferByIndex(1);
    if(!fb0 || !fb1) { Serial.println("[ERROR] frame buffers"); return false; }
    Serial.printf("[OK] screen %dx%d\n", w, h);

    lv_init();
    lv_log_register_print_cb(lvgl_log_cb);
    lv_tick_set_cb([]() -> uint32_t { return millis(); });
    lv_display_t * disp = lv_display_create(w, h);
    lv_display_set_user_data(disp, lcd);
    lv_display_set_flush_cb(disp, flush_cb);
    /* fb0 is shown first, so LVGL starts drawing in fb1 */
    lv_display_set_buffers(disp, fb1, fb0, w * h * 2, LV_DISPLAY_RENDER_MODE_DIRECT);
    lcd->attachRefreshFinishCallback(on_frame_done);

    Touch * touch = board->getTouch();
    if(touch) {
        lv_indev_t * indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_user_data(indev, touch);
        lv_indev_set_read_cb(indev, touch_cb);
        Serial.println("[OK] touch");
    }
    else Serial.println("[ERROR] no touch");

    amp_hal_init();
    ui_init();
    Serial.printf("[OK] UI ready, free: internal RAM %u, PSRAM %u\n",
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    return true;
}

static void ui_task(void *)
{
    if(!start_all()) {
        Serial.println("[ERROR] UI not started");
        vTaskDelete(nullptr);
    }
    uint32_t last = millis();
    for(;;) {
        uint32_t idle = lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(LV_CLAMP(2, idle, 20)));
        if(millis() - last >= 5000) {
            hal_log_printf("[STAT] %.1f fps, stack %u, uptime %lu s\n", s_frames / 5.0f,
                          (unsigned)uxTaskGetStackHighWaterMark(nullptr), (unsigned long)(millis() / 1000));
            s_frames = 0;
            last = millis();
        }
    }
}

void setup()
{
    Serial.setTxBufferSize(2048);
    Serial.begin(115200);
    delay(300);
    Serial.println("Vinyl deck - simulated amplifier");
    xTaskCreatePinnedToCore(ui_task, "ui", UI_TASK_STACK, nullptr, 2, &s_ui_task, 1);
}

void loop() { vTaskDelay(portMAX_DELAY); }
