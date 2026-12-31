/**
 * guard.h - board protection: overheating, hung program, repeated crashes
 *
 * The temperature is the one INSIDE the chip, so it is always higher than the
 * ambient. The N16R8 module is rated for up to 65 C ambient. The limits below are
 * our own, deliberately cautious, and must be checked inside the amplifier case.
 */
#pragma once
#include <stdint.h>

static constexpr float GUARD_WARM_C = 80.0f;    /* draw less often */
static constexpr float GUARD_COOL_C = 72.0f;    /* back to normal */
static constexpr float GUARD_HOT_C  = 90.0f;    /* shut down and wait to cool */

enum guard_state_t { GUARD_OK, GUARD_WARM, GUARD_HOT };

void guard_begin(void);             /* first in setup(): counts crashes, measures before the screen starts */
void guard_watch_task(void);        /* call from the task the watchdog should watch */
void guard_feed(void);              /* in every loop of that task */
guard_state_t guard_check(void);    /* every few seconds */
float guard_temp(void);             /* last reading, NAN if the sensor does not work */
uint32_t guard_crashes(void);       /* crashes in a row before this start */
[[noreturn]] void guard_cool_down(void);        /* 2 min deep sleep, then a fresh start */
