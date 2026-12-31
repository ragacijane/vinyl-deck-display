/**
 * main.cpp - vinyl deck on the Waveshare ESP32-S3-Touch-LCD-5B (1024 x 600)
 *
 * Replaces src/main.c (SDL). The amplifier is SIMULATED here too (amp_hal_sim.c):
 * no GPIO is used except for the screen, touch and their I2C expander.
 *
 * The picture lives in PSRAM and the screen reads it all the time. So LVGL draws in
 * internal RAM and only the finished result goes to PSRAM. There are two pictures
 * (frame_pair.h): a new one is shown only once complete, so you never see it build up.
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
#include "records.h"
#include "ui.h"
}

using namespace esp_panel::board;
using namespace esp_panel::drivers;

static constexpr int BOUNCE_LINES = 20;     /* 600 / 20 = 30 chunks: must be an even number */
static constexpr int LINE_US = 65;           /* duration of one row: 1368 clocks at 21 MHz */
static constexpr int DRAW_LINES = 20;       /* 1024 x 20 x 2 = 40 KB; WiFi needs internal RAM too */
static constexpr uint32_t UI_TASK_STACK = 10 * 1024;

static FramePair s_pair;
static uint32_t s_frames;
static uint32_t s_slowest_ms;

/* Logging must never block the UI: if the computer is not reading, drop the message.
 * (Serial.setTxTimeoutMs(0) in Arduino 3.2.0 loops forever in that case.) */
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

/* Wait at the start of the next frame, not at the end of this one, so drawing can
 * already run. Pictures are read and written through the same cache: no flush needed. */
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

/* ---------------------------------------------------------------- saving the theme
 * RULE: while the screen runs, only a task pinned to core 1 may write to flash
 * (NVS, OTA, files). A write turns off the cache the picture is behind. The screen
 * interrupt is on core 1, so a write started there cannot catch it in the middle of a
 * copy; from core 0 (WiFi, Bluetooth) it can, and that crashes. A blink is still possible.
 * The theme choice avoids all this: it is left in RTC memory, the board restarts, and
 * NVS is written before the screen starts. For WiFi: WiFi.persistent(false). */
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

/* call before the screen starts */
static void load_settings(void)
{
    s_carried = esp_reset_reason() == ESP_RST_SW && s_carry.magic == CARRY_MAGIC;
    s_carry.magic = 0;
    Preferences prefs;
    if(!prefs.begin("deck", false)) {
        say("[ERROR] NVS\n");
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
    say("[THEME] %u, restart\n", (unsigned)theme);
    auto * light = s_board->getBacklight();
    if(light) light->off();
    delay(50);
    ESP.restart();
}

/* Checks from a computer, without touch (USB serial port):
 *   0-5  pick a theme       b  sweep volume 0-100-0 and measure drawing speed
 *   p    settings: open, move bass up and down, close */
static void serial_commands(void)
{
    if(!Serial.available()) return;
    int c = Serial.read();
    if(c >= '0' && c < '0' + (int)ui_theme_count()) {
        ui_theme_set(c - '0');      /* restarts the board if the theme differs */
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
        say("[TEST] open %lu ms, slider %.1f fps, back %lu ms, longest fill %lu us (limit %d)\n",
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
        say("[TEST] theme %u: %.1f fps, slowest %lu ms\n",
                      (unsigned)ui_theme_current(), 100000.0f / total, (unsigned long)worst);
    }
}

/* On core 1, together with drawing. The screen interrupts stay on the core that
 * started them. On different cores, drawing and feeding the screen fight for PSRAM,
 * the fill comes late and the picture jumps. This way the interrupt pauses drawing
 * and has the memory to itself, and core 0 stays free for WiFi and Bluetooth. */
static bool start_display(void)
{
    auto * board = s_board = new Board();
    if(!board->init()) { say("[ERROR] board init\n"); return false; }
    LCD * lcd = board->getLCD();
    if(!lcd) { say("[ERROR] no screen\n"); return false; }
    if(!scanout_alloc(lcd->getFrameWidth(), lcd->getFrameHeight())) { say("[ERROR] no memory for the picture\n"); return false; }
    static_cast<BusRGB *>(lcd->getBus())->configRGB_BounceBufferSize(lcd->getFrameWidth() * BOUNCE_LINES);
    if(!board->begin()) { say("[ERROR] board begin\n"); return false; }
    if(!scanout_running()) { say("[ERROR] scanout not running\n"); return false; }
    return true;
}

static bool start_ui(void)
{
    Board * board = s_board;
    LCD * lcd = board->getLCD();
    const int w = lcd->getFrameWidth(), h = lcd->getFrameHeight();
    const size_t draw_size = w * DRAW_LINES * 2;
    void * draw = heap_caps_malloc(draw_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if(!draw) { say("[ERROR] no memory for the draw buffer\n"); return false; }
    say("[OK] screen %dx%d\n", w, h);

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
        say("[OK] touch\n");
    }
    else say("[ERROR] no touch\n");

    amp_hal_init();
    restore_state();
    ui_theme_on_change(change_theme);
    ui_init(s_theme);
    say("[OK] UI ready, free: internal RAM %u, PSRAM %u\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram());
    return true;
}

/* every 5 s; returns the shortest pause between two drawing rounds */
static uint32_t health_check(void)
{
    const guard_state_t heat = guard_check();
    say("[STAT] %lu frames in 5 s, slowest %lu ms, corrected buffers %lu, uptime %lu s\n",
        (unsigned long)s_frames, (unsigned long)s_slowest_ms,
        (unsigned long)scanout_corrections(), (unsigned long)(millis() / 1000));
    say("[STAT] chip %.0f C, screen fill %.1f%% of core 1, longest %lu us (limit %d), skipped %lu, internal RAM %u (min %u, largest block %u), stack %u\n",
        guard_temp(), scanout_load(), (unsigned long)scanout_worst_us(), BOUNCE_LINES * LINE_US, (unsigned long)scanout_skipped(),
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
        (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    s_frames = 0;
    s_slowest_ms = 0;
    if(heat == GUARD_HOT) {
        say("[GUARD] chip %.0f C: screen off, cooling for 2 minutes\n", guard_temp());
        amp_hal_set_mute(true);
        if(auto * light = s_board->getBacklight()) light->off();
        delay(50);
        guard_cool_down();
    }
    if(heat == GUARD_WARM) say("[GUARD] chip %.0f C: drawing less often\n", guard_temp());
    return heat == GUARD_WARM ? 100 : 2;
}

static void ui_task(void *)
{
    guard_watch_task();     /* if drawing hangs, the board restarts by itself */
    if(!start_ui()) {
        say("[ERROR] UI not started\n");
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
        /* copy changes to the hidden picture right away, while nothing is drawn: after a
         * full-screen change that is 1.2 MB and would otherwise delay the next tap */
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
    else say("[ERROR] screen not started\n");
    vTaskDelete(nullptr);
}

void setup()
{
    Serial.setTxBufferSize(2048);
    Serial.begin(115200);
    guard_begin();          /* before anything else: it may need to cool down */
    load_settings();
    say("Vinyl deck - simulated amplifier, theme %u, reset reason %d, crashes in a row %lu, chip %.0f C\n",
        (unsigned)s_theme, (int)esp_reset_reason(), (unsigned long)guard_crashes(), guard_temp());
    xTaskCreatePinnedToCore(boot_task, "boot", 8 * 1024, nullptr, 2, nullptr, 1);
}

void loop() { vTaskDelay(portMAX_DELAY); }
