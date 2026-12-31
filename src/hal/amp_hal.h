/**
 * amp_hal.h - amplifier hardware abstraction
 *
 * This is the ONLY interface between the user interface and the electronics.
 * The UI never touches the hardware directly: it calls amp_hal_set_*() and
 * shows the state it gets from amp_hal_get_state() / the callback.
 *
 * Implementations:
 *   amp_hal_sim.c    - simulation, used by the simulator and the board today
 *   amp_hal_esp32.c  - future implementation for real hardware
 *                      (I2C/SPI volume and tone control, GPIO for mute and
 *                      the input relay, front panel encoder...)
 *
 * Rule: set functions return the value the hardware ACTUALLY accepted (after
 * clamping / rounding to the chip's step), and the UI shows that value.
 */
#ifndef AMP_HAL_H
#define AMP_HAL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- ranges */
/* Temporary values; the final ones depend on the chosen volume/tone chip. */
#define AMP_VOLUME_MIN      0
#define AMP_VOLUME_MAX      100
#define AMP_TONE_MIN_DB     (-10)
#define AMP_TONE_MAX_DB     10
#define AMP_BALANCE_MIN     (-10)   /* -10 = full left */
#define AMP_BALANCE_MAX     10      /* +10 = full right */

typedef enum {
    AMP_SOURCE_PHONO = 0,       /* turntable, the main and real input */
    AMP_SOURCE_BLUETOOTH_DEMO,  /* DEMO ONLY, not in the hardware plan */
    AMP_SOURCE_COUNT
} amp_source_t;

typedef struct {
    int32_t      volume;        /* AMP_VOLUME_MIN..AMP_VOLUME_MAX */
    bool         muted;
    amp_source_t source;
    int32_t      bass_db;       /* AMP_TONE_MIN_DB..AMP_TONE_MAX_DB */
    int32_t      treble_db;
    int32_t      balance;       /* AMP_BALANCE_MIN..AMP_BALANCE_MAX */
} amp_state_t;

/* Which field changed (bit mask), for the callback. */
enum {
    AMP_CHANGED_VOLUME  = 1 << 0,
    AMP_CHANGED_MUTE    = 1 << 1,
    AMP_CHANGED_SOURCE  = 1 << 2,
    AMP_CHANGED_TONE    = 1 << 3,   /* bass, treble or balance */
};

/** Called when the state changes OUTSIDE the UI (e.g. physical encoder,
 *  IR remote, amplifier protection). Must be called from the LVGL task. */
typedef void (*amp_state_cb_t)(const amp_state_t * state, uint32_t changed, void * user);

bool     amp_hal_init(void);
void     amp_hal_set_listener(amp_state_cb_t cb, void * user);
const amp_state_t * amp_hal_get_state(void);

int32_t  amp_hal_set_volume(int32_t volume);
bool     amp_hal_set_mute(bool muted);
amp_source_t amp_hal_set_source(amp_source_t src);
int32_t  amp_hal_set_bass(int32_t db);
int32_t  amp_hal_set_treble(int32_t db);
int32_t  amp_hal_set_balance(int32_t balance);

/** true if the source exists on real hardware (false = demo only). */
bool     amp_hal_source_is_real(amp_source_t src);

#ifdef __cplusplus
}
#endif

#endif /* AMP_HAL_H */
