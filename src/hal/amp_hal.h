/**
 * amp_hal.h - hardverska apstrakcija pojacala
 *
 * Ovo je JEDINI interfejs izmedju korisnickog interfejsa i elektronike.
 * UI nikada ne pristupa hardveru direktno: poziva amp_hal_set_*() i
 * prikazuje stanje koje dobije kroz amp_hal_get_state() / callback.
 *
 * Implementacije:
 *   amp_hal_sim.c    - simulacija za SDL prototip (ovaj projekat)
 *   amp_hal_esp32.c  - buduca implementacija za stvarni hardver
 *                      (I2C/SPI kontrola jacine i tona, GPIO za mute i
 *                      relej izbora ulaza, enkoder na prednjoj ploci...)
 *
 * Pravilo: set funkcije vracaju vrednost koju je hardver STVARNO prihvatio
 * (posle ogranicavanja/zaokruzivanja na korak cipa), a UI prikazuje nju.
 */
#ifndef AMP_HAL_H
#define AMP_HAL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- opsezi */
/* Privremene vrednosti; konacne zavise od izabranog cipa za jacinu/ton. */
#define AMP_VOLUME_MIN      0
#define AMP_VOLUME_MAX      100
#define AMP_TONE_MIN_DB     (-10)
#define AMP_TONE_MAX_DB     10
#define AMP_BALANCE_MIN     (-10)   /* -10 = potpuno levo */
#define AMP_BALANCE_MAX     10      /* +10 = potpuno desno */

typedef enum {
    AMP_SOURCE_PHONO = 0,       /* gramofon - osnovni, stvarni ulaz */
    AMP_SOURCE_BLUETOOTH_DEMO,  /* SAMO DEMONSTRACIJA - nije u planu hardvera */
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

/* Koje polje se promenilo (bit maska) - za callback. */
enum {
    AMP_CHANGED_VOLUME  = 1 << 0,
    AMP_CHANGED_MUTE    = 1 << 1,
    AMP_CHANGED_SOURCE  = 1 << 2,
    AMP_CHANGED_TONE    = 1 << 3,   /* bass, treble ili balance */
};

/** Poziva se kad se stanje promeni IZVAN UI-ja (npr. fizicki enkoder,
 *  IR daljinski, zastita pojacala). Poziva se iz glavne (LVGL) niti. */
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

/** true ako izvor postoji na stvarnom hardveru (false = samo demo). */
bool     amp_hal_source_is_real(amp_source_t src);

#ifdef __cplusplus
}
#endif

#endif /* AMP_HAL_H */
