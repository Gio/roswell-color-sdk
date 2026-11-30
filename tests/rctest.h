/* rctest.h - the test programs' check macros and reporting.
 *
 * A test program includes this, calls rc_init_headless(), runs its checks and
 * returns rct_report(). Each program is built and run on its own, so one
 * failure cannot hide another's output. See tests/README.md.
 *
 * The tests are built WITHOUT RC_DEBUG, as a released game is, so they exercise
 * the real functions rather than the checked wrappers. That leaves the public
 * rc_debug_* functions reporting zeros, so the checks read the library side
 * (rc__dbg_*) through the macros below. test_debug.c is the one program built
 * with RC_DEBUG, and it covers the checked layer itself.
 */

#ifndef RCTEST_H
#define RCTEST_H

#include <stdio.h>
#include <string.h>

#include "rc_dev.h"

/* Readback, whether or not this program was built with RC_DEBUG. */
#define PIXEL(x, y)         rc__dbg_pixel((x), (y))
#define USAGE(out)          rc__dbg_usage(&(out))
#define LINE_INFO(l, out)   rc__dbg_line((l), &(out))
#define CHANNEL(ch, out)    rc__dbg_channel((ch), &(out))
#define INPUT_INFO(out)     rc__dbg_input(&(out))
#define DROPPED(list)       rc__dbg_dropped(list)
#define DROPPED_LINES(s)    rc__dbg_sprite_dropped_lines(s)
#define AUDIO()             rc__dbg_audio()

static int rct_checks, rct_fails;

static inline void rct_group(const char *name)
{
    printf("-- %s\n", name);
}

static inline void rct_check(const char *what, int pass, const char *file, int line)
{
    rct_checks++;
    if (pass) return;
    rct_fails++;
    printf("FAIL %s:%d: %s\n", file, line, what);
}

static inline void rct_eq(const char *what, long got, long want, const char *file, int line)
{
    rct_checks++;
    if (got == want) return;
    rct_fails++;
    printf("FAIL %s:%d: %s is %ld, expected %ld\n", file, line, what, got, want);
}

/* Colors are compared as hex, which is how a test writes them. */
static inline void rct_eq_color(const char *what, unsigned got, unsigned want, const char *file, int line)
{
    rct_checks++;
    if (got == want) return;
    rct_fails++;
    printf("FAIL %s:%d: %s is 0x%04X, expected 0x%04X\n", file, line, what, got, want);
}

static inline int rct_report(const char *suite)
{
    if (rct_fails) printf("%s: %d of %d checks FAILED\n", suite, rct_fails, rct_checks);
    else printf("%s: %d checks passed\n", suite, rct_checks);
    fflush(stdout);
    return rct_fails != 0;
}

#define GROUP(name)       rct_group(name)
#define CHECK(cond)       rct_check(#cond, (cond) ? 1 : 0, __FILE__, __LINE__)
#define CHECK_EQ(a, b)    rct_eq(#a, (long)(a), (long)(b), __FILE__, __LINE__)
#define CHECK_COLOR(a, b) rct_eq_color(#a, (unsigned)(a), (unsigned)(b), __FILE__, __LINE__)

/* --- Tile builders ------------------------------------------------------- */

/* A tile whose every pixel has value 0..3. */
static inline void rct_solid_tile(uint8_t out[RC_TILE_BYTES], int value)
{
    int row;
    for (row = 0; row < RC_TILE_PIXELS; row++) {
        out[row * 2]     = (uint8_t)((value & 1) ? 0xFF : 0x00);
        out[row * 2 + 1] = (uint8_t)((value & 2) ? 0xFF : 0x00);
    }
}

/* A tile with one pixel of value 1..3 at (px, py) and value 0 everywhere else,
 * so a test can tell a flip or an offset apart. */
static inline void rct_dot_tile(uint8_t out[RC_TILE_BYTES], int px, int py, int value)
{
    uint8_t bit = (uint8_t)(1u << (7 - px));
    memset(out, 0, RC_TILE_BYTES);
    if (value & 1) out[py * 2]     = bit;
    if (value & 2) out[py * 2 + 1] = bit;
}

#endif /* RCTEST_H */
