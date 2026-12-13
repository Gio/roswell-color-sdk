/* clock.c - the system clock (time of day) and the 16-bit system counter,
 * which advances by one frame's ticks each frame.
 */

#include <time.h>

#include "internal.h"

#define CRYSTAL_HZ   4194304u
#define CPU_HZ       (CRYSTAL_HZ / 4)
#define PRESCALER    16u
#define COUNTER_HZ   (CPU_HZ / PRESCALER)

/* The counter must wrap once a second; otherwise this does not build. */
typedef char WrapsEachSecond[COUNTER_HZ == 65536u ? 1 : -1];

static uint32_t Frame;      /* frame within the second */

void rc__ClockStart(void)
{
    Frame = 0;
}

void rc__ClockFrame(void)
{
    Frame = (Frame + 1) % RC_FRAME_RATE;
}

uint32_t rc_SystemClock(void)
{
    time_t Now = time(NULL);

    if (Now < 0) return 0;      /* no clock */
    return (uint32_t)Now;
}

/* Computed from the second's start, so the fractional ticks add up. */
uint16_t rc_SystemCounter(void)
{
    return (uint16_t)(Frame * COUNTER_HZ / RC_FRAME_RATE);
}
