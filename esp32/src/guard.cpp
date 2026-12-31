#include "guard.h"

#include <Arduino.h>
#include <driver/temperature_sensor.h>
#include <esp_sleep.h>
#include <esp_task_wdt.h>
#include <math.h>

static constexpr uint32_t MAGIC = 0x6A7D0001;
static constexpr uint32_t STABLE_MS = 60 * 1000;        /* running this long clears the crash counter */
static constexpr uint32_t MAX_CRASHES = 3;
static constexpr uint64_t COOL_US = 120ULL * 1000 * 1000;

RTC_NOINIT_ATTR static uint32_t s_magic, s_crash_count;
static uint32_t s_crashes;
static temperature_sensor_handle_t s_sensor;
static float s_temp = NAN;
static guard_state_t s_state = GUARD_OK;
static int s_hot_reads;

static void measure(void)
{
    float t;
    s_temp = s_sensor && temperature_sensor_get_celsius(s_sensor, &t) == ESP_OK ? t : NAN;
}

static bool was_crash(void)
{
    switch(esp_reset_reason()) {
        case ESP_RST_PANIC: case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT:
        case ESP_RST_BROWNOUT: case ESP_RST_PWR_GLITCH: case ESP_RST_CPU_LOCKUP: return true;
        default: return false;
    }
}

void guard_begin(void)
{
    if(s_magic != MAGIC) s_crash_count = 0;
    s_magic = MAGIC;
    s_crash_count = was_crash() ? s_crash_count + 1 : 0;
    s_crashes = s_crash_count;

    temperature_sensor_config_t cfg = TEMPERATURE_SENSOR_CONFIG_DEFAULT(20, 100);
    if(temperature_sensor_install(&cfg, &s_sensor) != ESP_OK) s_sensor = nullptr;
    else if(temperature_sensor_enable(s_sensor) != ESP_OK) {
        temperature_sensor_uninstall(s_sensor);
        s_sensor = nullptr;
    }
    measure();
    if(s_temp >= GUARD_WARM_C) guard_cool_down();       /* still hot: do not start the screen */
    /* crashing over and over: retry less often instead of looping nonstop */
    if(s_crashes >= MAX_CRASHES) delay(30 * 1000);
}

void guard_watch_task(void) { esp_task_wdt_add(nullptr); }

void guard_feed(void)
{
    esp_task_wdt_reset();
    if(s_crash_count && millis() > STABLE_MS) s_crash_count = 0;
}

guard_state_t guard_check(void)
{
    measure();
    if(isnan(s_temp)) return s_state = GUARD_OK;        /* no sensor: runs, but without protection */
    s_hot_reads = s_temp >= GUARD_HOT_C ? s_hot_reads + 1 : 0;
    if(s_hot_reads >= 2) s_state = GUARD_HOT;           /* twice in a row, not a single spike */
    else if(s_temp >= GUARD_WARM_C) s_state = GUARD_WARM;
    else if(s_temp <= GUARD_COOL_C) s_state = GUARD_OK;
    return s_state;
}

float guard_temp(void)          { return s_temp; }
uint32_t guard_crashes(void)    { return s_crashes; }

void guard_cool_down(void)
{
    esp_deep_sleep(COOL_US);
}
