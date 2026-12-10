/* rctest.h - the test programs' check macros and reporting.
 *
 * A test program includes this, calls rc_InitHeadless(), runs its checks and
 * returns rct_Report(). Each program is built and run on its own, so one
 * failure cannot hide another's output. See tests/README.md.
 *
 * The tests are built WITHOUT RC_DEBUG, as a released game is, so they exercise
 * the real functions rather than the checked wrappers. That leaves the public
 * rc_Debug* functions reporting zeros, so the checks read the library side
 * (rc__Dbg*) through the macros below. test_debug.c is the one program built
 * with RC_DEBUG, and it covers the checked layer itself.
 */

#ifndef RCTEST_H
#define RCTEST_H

#include <stdio.h>
#include <string.h>

#include "rc_dev.h"

/* Readback, whether or not this program was built with RC_DEBUG. */
#define PIXEL(x, y)         rc__DbgPixel((x), (y))
#define USAGE(Out)          rc__DbgUsage(&(Out))
#define LINE_INFO(l, Out)   rc__DbgLine((l), &(Out))
#define CHANNEL(Ch, Out)    rc__DbgChannel((Ch), &(Out))
#define INPUT_INFO(Out)     rc__DbgInput(&(Out))
#define DROPPED(List)       rc__DbgDropped(List)
#define DROPPED_LINES(s)    rc__DbgSpriteDroppedLines(s)
#define AUDIO()             rc__DbgAudio()

static int rct_Checks, rct_Fails;

static inline void rct_Group(const char *Name)
{
    printf("-- %s\n", Name);
}

static inline void rct_Check(const char *What, int Pass, const char *File, int Line)
{
    rct_Checks++;
    if (Pass) return;
    rct_Fails++;
    printf("FAIL %s:%d: %s\n", File, Line, What);
}

static inline void rct_Eq(const char *What, long Got, long Want, const char *File, int Line)
{
    rct_Checks++;
    if (Got == Want) return;
    rct_Fails++;
    printf("FAIL %s:%d: %s is %ld, expected %ld\n", File, Line, What, Got, Want);
}

/* Colors are compared as hex, which is how a test writes them. */
static inline void rct_EqColor(const char *What, unsigned Got, unsigned Want, const char *File, int Line)
{
    rct_Checks++;
    if (Got == Want) return;
    rct_Fails++;
    printf("FAIL %s:%d: %s is 0x%04X, expected 0x%04X\n", File, Line, What, Got, Want);
}

static inline int rct_Report(const char *Suite)
{
    if (rct_Fails) printf("%s: %d of %d checks FAILED\n", Suite, rct_Fails, rct_Checks);
    else printf("%s: %d checks passed\n", Suite, rct_Checks);
    fflush(stdout);
    return rct_Fails != 0;
}

#define GROUP(Name)       rct_Group(Name)
#define CHECK(Cond)       rct_Check(#Cond, (Cond) ? 1 : 0, __FILE__, __LINE__)
#define CHECK_EQ(a, b)    rct_Eq(#a, (long)(a), (long)(b), __FILE__, __LINE__)
#define CHECK_COLOR(a, b) rct_EqColor(#a, (unsigned)(a), (unsigned)(b), __FILE__, __LINE__)

/* --- Tile builders ------------------------------------------------------- */

/* A tile whose every pixel has value 0..3. */
static inline void rct_SolidTile(uint8_t Out[RC_TILE_BYTES], int Value)
{
    int Row;
    for (Row = 0; Row < RC_TILE_PIXELS; Row++) {
        Out[Row * 2]     = (uint8_t)((Value & 1) ? 0xFF : 0x00);
        Out[Row * 2 + 1] = (uint8_t)((Value & 2) ? 0xFF : 0x00);
    }
}

/* A tile with one pixel of value 1..3 at (px, py) and value 0 everywhere else,
 * so a test can tell a flip or an offset apart. */
static inline void rct_DotTile(uint8_t Out[RC_TILE_BYTES], int Px, int Py, int Value)
{
    uint8_t Bit = (uint8_t)(1u << (7 - Px));
    memset(Out, 0, RC_TILE_BYTES);
    if (Value & 1) Out[Py * 2]     = Bit;
    if (Value & 2) Out[Py * 2 + 1] = Bit;
}

#endif /* RCTEST_H */
