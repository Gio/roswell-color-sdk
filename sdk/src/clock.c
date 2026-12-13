/* clock.c - the system clock and the system counter.
 *
 * The system clock is the time of day, read from the computer's clock.
 *
 * The system counter is the microcontroller's 16-bit free-running counter. The
 * crystal runs at 4,194,304 Hz (2^22); the processor clock is the crystal / 4,
 * 1,048,576 Hz, and the counter counts it through a fixed / 16 prescaler, at
 * 65,536 Hz. It counts game time, not the computer's: each frame advances it by
 * one frame's worth of ticks, so the same frames always read the same values.
 */

#include <time.h>

#include "internal.h"

#define CRYSTAL_HZ   4194304u
#define CPU_HZ       (CRYSTAL_HZ / 4)
#define PRESCALER    16u
#define COUNTER_HZ   (CPU_HZ / PRESCALER)

/* At 65,536 Hz the 16-bit counter wraps exactly once a second, so its value
 * depends only on which frame of the second it is. A size of -1 here stops the
 * build if the rates above stop agreeing with that. */
typedef char WrapsEachSecond[COUNTER_HZ == 65536u ? 1 : -1];

static uint32_t Frame;      /* frames since power-on, counted within the second */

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

    if (Now < 0) return 0;      /* the computer has no clock to read */
    return (uint32_t)Now;
}

/* A frame is 65,536 / 60 = 1,092.27 ticks. Counting from the start of the second
 * carries the fraction, so the ticks of a second's 60 frames add up exactly. */
uint16_t rc_SystemCounter(void)
{
    return (uint16_t)(Frame * COUNTER_HZ / RC_FRAME_RATE);
}
