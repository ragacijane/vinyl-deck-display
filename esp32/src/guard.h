/**
 * guard.h - zastita ploce: pregrevanje, zaglavljen program, uzastopni padovi
 *
 * Temperatura je ona UNUTAR cipa (senzor gresi do 2 C), pa je uvek visa od
 * okoline. Modul N16R8 je predvidjen za okolinu do 65 C. Granice ispod su
 * nase, namerno opreznije, i treba ih proveriti u kucistu pojacala.
 */
#pragma once
#include <stdint.h>

static constexpr float GUARD_WARM_C = 80.0f;    /* crtaj redje */
static constexpr float GUARD_COOL_C = 72.0f;    /* opet normalno */
static constexpr float GUARD_HOT_C  = 90.0f;    /* ugasi se i sacekaj da se ohladi */

enum guard_state_t { GUARD_OK, GUARD_WARM, GUARD_HOT };

void guard_begin(void);             /* prvo u setup(): broji padove, meri pre paljenja ekrana */
void guard_watch_task(void);        /* pozvati iz zadatka koji nadgleda watchdog */
void guard_feed(void);              /* u svakom krugu tog zadatka */
guard_state_t guard_check(void);    /* svakih nekoliko sekundi */
float guard_temp(void);             /* poslednje merenje, NAN ako senzor ne radi */
uint32_t guard_crashes(void);       /* uzastopni padovi pre ovog starta */
[[noreturn]] void guard_cool_down(void);        /* duboki san 2 min, pa novi start */
