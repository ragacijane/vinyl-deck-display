/**
 * amp_hal_sim.c - simulirana implementacija amp_hal.h
 *
 * Nema nikakvog hardvera: stanje se cuva u memoriji, a svaka promena se
 * ispisuje u terminal ("[HAL-SIM] ...") da bi se video tok komandi koje ce
 * kasnije ici ka elektronici.
 */
#include "amp_hal.h"
#include "amp_hal_sim.h"

#include <stdio.h>

/* Na ploci ispis ide na USB serijski port (vidi esp32/src/main.cpp). */
#ifdef ARDUINO
void hal_log_printf(const char * fmt, ...);
#define printf hal_log_printf
#endif

static amp_state_t s_state = {
    .volume    = 32,
    .muted     = false,
    .source    = AMP_SOURCE_PHONO,
    .bass_db   = 0,
    .treble_db = 0,
    .balance   = 0,
};

static amp_state_cb_t s_cb;
static void *         s_cb_user;

static int32_t clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static void notify(uint32_t changed)
{
    if(s_cb) s_cb(&s_state, changed, s_cb_user);
}

bool amp_hal_init(void)
{
    printf("[HAL-SIM] init: simulirano pojacalo (nema hardvera)\n");
    return true;
}

void amp_hal_set_listener(amp_state_cb_t cb, void * user)
{
    s_cb = cb;
    s_cb_user = user;
}

const amp_state_t * amp_hal_get_state(void)
{
    return &s_state;
}

int32_t amp_hal_set_volume(int32_t volume)
{
    volume = clamp(volume, AMP_VOLUME_MIN, AMP_VOLUME_MAX);
    if(volume != s_state.volume) {
        s_state.volume = volume;
        printf("[HAL-SIM] volume -> %d\n", (int)volume);
    }
    return s_state.volume;
}

bool amp_hal_set_mute(bool muted)
{
    if(muted != s_state.muted) {
        s_state.muted = muted;
        printf("[HAL-SIM] mute -> %s\n", muted ? "ON" : "OFF");
    }
    return s_state.muted;
}

amp_source_t amp_hal_set_source(amp_source_t src)
{
    if(src >= AMP_SOURCE_COUNT) return s_state.source;
    if(src != s_state.source) {
        s_state.source = src;
        printf("[HAL-SIM] source -> %s\n", src == AMP_SOURCE_PHONO ? "PHONO" : "BLUETOOTH (demo)");
    }
    return s_state.source;
}

int32_t amp_hal_set_bass(int32_t db)
{
    db = clamp(db, AMP_TONE_MIN_DB, AMP_TONE_MAX_DB);
    if(db != s_state.bass_db) {
        s_state.bass_db = db;
        printf("[HAL-SIM] bass -> %+d dB\n", (int)db);
    }
    return s_state.bass_db;
}

int32_t amp_hal_set_treble(int32_t db)
{
    db = clamp(db, AMP_TONE_MIN_DB, AMP_TONE_MAX_DB);
    if(db != s_state.treble_db) {
        s_state.treble_db = db;
        printf("[HAL-SIM] treble -> %+d dB\n", (int)db);
    }
    return s_state.treble_db;
}

int32_t amp_hal_set_balance(int32_t balance)
{
    balance = clamp(balance, AMP_BALANCE_MIN, AMP_BALANCE_MAX);
    if(balance != s_state.balance) {
        s_state.balance = balance;
        printf("[HAL-SIM] balance -> %+d\n", (int)balance);
    }
    return s_state.balance;
}

bool amp_hal_source_is_real(amp_source_t src)
{
    return src == AMP_SOURCE_PHONO;
}

/* ---------------------------------------------------------------- samo simulacija */

void amp_hal_sim_knob(int32_t delta)
{
    int32_t before = s_state.volume;
    amp_hal_set_volume(s_state.volume + delta);
    if(s_state.volume != before) notify(AMP_CHANGED_VOLUME);
}

void amp_hal_sim_mute_button(void)
{
    amp_hal_set_mute(!s_state.muted);
    notify(AMP_CHANGED_MUTE);
}
