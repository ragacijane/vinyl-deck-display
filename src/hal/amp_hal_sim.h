/**
 * amp_hal_sim.h - extra functions that exist ONLY in the simulation.
 * main.c uses them so the keyboard / mouse wheel can act as the physical
 * front panel controls (e.g. a rotary volume encoder).
 */
#ifndef AMP_HAL_SIM_H
#define AMP_HAL_SIM_H

#include <stdint.h>

void amp_hal_sim_knob(int32_t delta);      /* turn the "physical" knob */
void amp_hal_sim_mute_button(void);        /* "physical" mute button */

#endif
