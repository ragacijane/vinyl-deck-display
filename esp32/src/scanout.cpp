#include "scanout.h"

#include <esp_heap_caps.h>
#include <esp_lcd_panel_rgb.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <string.h>
#include "esp32s3/rom/cache.h"

/* sve sto prekid koristi mora biti u internom RAM-u (nije const, nije u flash-u) */
static int s_pixels;
static uint16_t * s_image[2];
static uint8_t * s_bounce[2];
static uint16_t * volatile s_next;              /* zeljena slika */
static uint16_t * volatile s_reading;           /* slika koju ekran cita */
static volatile uint32_t s_corrections;
static TaskHandle_t volatile s_waiter;

IRAM_ATTR static bool fill(esp_lcd_panel_handle_t, void * offered, int pos, int len, void *)
{
    BaseType_t yield = pdFALSE;
    const int px = len / 2;
    const int slot = (pos / px) & 1;            /* slanje svakog kadra krece od bafera 0 */

    /* prva dva poziva dolaze pri pokretanju ekrana, redom za bafer 0 i 1 */
    if(!s_bounce[slot]) s_bounce[slot] = static_cast<uint8_t *>(offered);
    else if(s_bounce[slot] != offered) s_corrections = s_corrections + 1;

    if(pos == 0 && s_reading != s_next) {
        s_reading = s_next;
        if(s_waiter) vTaskNotifyGiveFromISR(s_waiter, &yield);
    }
    memcpy(s_bounce[slot], s_reading + pos, len);

    int next = pos + px;
    if(next >= s_pixels) next = 0;
    Cache_Start_DCache_Preload((uint32_t)((next ? s_reading : s_next) + next), len, 0);
    return yield == pdTRUE;
}

bool scanout_alloc(int width, int height)
{
    s_pixels = width * height;
    for(auto & img : s_image) {
        img = static_cast<uint16_t *>(heap_caps_aligned_calloc(64, s_pixels, 2, MALLOC_CAP_SPIRAM));
        if(!img) return false;
    }
    s_next = s_reading = s_image[0];
    return true;
}

bool scanout_running(void)          { return s_bounce[0] && s_bounce[1] && s_bounce[0] != s_bounce[1]; }
uint16_t * scanout_image(int i)     { return s_image[i]; }
uint32_t scanout_corrections(void)  { return s_corrections; }

void scanout_show(uint16_t * image)
{
    s_waiter = xTaskGetCurrentTaskHandle();
    s_next = image;
}

void scanout_wait(void)
{
    const TickType_t start = xTaskGetTickCount();
    while(s_reading != s_next && xTaskGetTickCount() - start < pdMS_TO_TICKS(200))
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(50));
}

/* ---------------------------------------------------------------- veza sa drajverom */
extern "C" {
esp_err_t __real_esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t *, esp_lcd_panel_handle_t *);
esp_err_t __real_esp_lcd_rgb_panel_register_event_callbacks(esp_lcd_panel_handle_t,
                                                            const esp_lcd_rgb_panel_event_callbacks_t *, void *);

esp_err_t __wrap_esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t * config, esp_lcd_panel_handle_t * panel)
{
    esp_lcd_rgb_panel_config_t c = *config;
    c.num_fbs = 0;
    c.flags.double_fb = 0;
    c.flags.no_fb = 1;
    esp_err_t err = __real_esp_lcd_new_rgb_panel(&c, panel);
    if(err != ESP_OK) return err;
    esp_lcd_rgb_panel_event_callbacks_t cb = {};
    cb.on_bounce_empty = fill;
    return __real_esp_lcd_rgb_panel_register_event_callbacks(*panel, &cb, nullptr);
}

/* biblioteka bi ovde obrisala nase punjenje, a njen signal nam ne treba */
esp_err_t __wrap_esp_lcd_rgb_panel_register_event_callbacks(esp_lcd_panel_handle_t,
                                                            const esp_lcd_rgb_panel_event_callbacks_t *, void *)
{
    return ESP_OK;
}
}
