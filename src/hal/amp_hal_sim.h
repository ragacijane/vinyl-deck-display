/**
 * amp_hal_sim.h - dodatne funkcije koje postoje SAMO u simulaciji.
 * Koristi ih main.c da bi tastatura/tockic misa glumili fizicke kontrole
 * na prednjoj ploci (npr. rotacioni enkoder za jacinu).
 */
#ifndef AMP_HAL_SIM_H
#define AMP_HAL_SIM_H

#include <stdint.h>

void amp_hal_sim_knob(int32_t delta);      /* okretanje "fizickog" dugmeta */
void amp_hal_sim_mute_button(void);        /* "fizicki" taster mute */

#endif
