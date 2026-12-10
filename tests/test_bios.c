/* test_bios.c - the boot sequence in bios/: the logo, the hand-over, and a DMG game's
 * scheme picker. Built twice: as a color game, and as a DMG game (test_biosdmg.c). */

#include "bios.h"       /* first: the game's header, as in a game */
#include "rctest.h"

#define BOOT_FRAMES 150     /* FADE + HOLD + FADE in bios.c */
#define LETTER_X    57      /* a lit pixel of the Z: map cell 7, pixel 1 of its row */
#define LETTER_Y    64

static int Applied;

/* Two schemes for the picker to cycle, and what pushing one does. A color game has
 * none of this: it names its own colors. */
#ifdef RC_DMG
static const rc_Color RAMPS[2][RC_DMG_SHADES] = {
    { 0x7FFF, 0x5294, 0x294A, 0x0000 },     /* 0: white down to black */
    { 0x0000, 0x4200, 0x037F, 0x7FFF }      /* 1: black up to white */
};

static void Apply(int k)
{
    Applied = k;
    rc_DmgBgColors(RAMPS[k]);
    rc_DmgSpriteColors(0, RAMPS[k]);
    rc_DmgSpriteColors(1, RAMPS[k]);
}

#define SCHEMES 2
#define APPLY   Apply
#else
#define SCHEMES 0
#define APPLY   NULL
#endif

/* Frames of the boot sequence until it hands over, up to a sane limit. */
static int Boot(void)
{
    int n = 0;
    while (n < 1000 && bios_Frame(SCHEMES, APPLY)) {
        rc_Step();
        n++;
    }
    return n;
}

int main(void)
{
    rc_Usage u;
    int n;

    rc_InitHeadless();
    Applied = -1;

    GROUP("it owns the frame until it is done");
    CHECK(bios_Frame(SCHEMES, APPLY));              /* the first frame draws it */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), PIXEL(LETTER_X, LETTER_Y));    /* faded right out: one color */
    USAGE(u);
    CHECK_EQ(u.Banks, 1);                  /* the logo's own bank */
    CHECK(u.TilesLoaded >= 9);

    GROUP("it fades in, holds, and fades out");
    for (n = 1; n < 40; n++) {                      /* into the hold */
        CHECK(bios_Frame(SCHEMES, APPLY));
        rc_Step();
    }
    CHECK(PIXEL(LETTER_X, LETTER_Y) != PIXEL(0, 0));    /* the wordmark is up */
    n += Boot();
    CHECK_EQ(n, BOOT_FRAMES);                       /* 150 frames in all */
    CHECK(!bios_Frame(SCHEMES, APPLY));             /* and it stays done */
    CHECK(!bios_Frame(SCHEMES, APPLY));

    GROUP("it hands over a clean console");
    USAGE(u);
    CHECK_EQ(u.Banks, 0);                  /* the logo's tiles are gone */
    CHECK_EQ(u.TilesLoaded, 0);
    CHECK_EQ(rc_MapGet(RC_LAYER_BG, 7, 8).Tile, 0);
    CHECK_EQ(rc_FrameCount(), 0);                   /* the game's first frame is frame 0 */

    GROUP("Start skips it");
    bios_Again();
    CHECK(bios_Frame(SCHEMES, APPLY));
    rc_Step();
    rc_InputFeed(RC_BTN_START);
    rc_Step();                                      /* now Start reads as pressed */
    CHECK(!bios_Frame(SCHEMES, APPLY));             /* skipped, and handed over */
    rc_InputFeed(0);
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.Banks, 0);

#ifdef RC_DMG
    GROUP("a DMG game picks its scheme");
    CHECK(rc_Dmg());
    bios_Again();
    Applied = -1;
    CHECK(bios_Frame(SCHEMES, APPLY));
    CHECK_EQ(Applied, 0);                           /* scheme 0 is pushed as it starts */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), RAMPS[0][0]);          /* the screen is its shade 0 */
    for (n = 0; n < 40; n++) {                      /* into the hold, where the picker lives */
        bios_Frame(SCHEMES, APPLY);
        rc_Step();
    }
    CHECK_COLOR(PIXEL(LETTER_X, LETTER_Y), RAMPS[0][3]);    /* the wordmark, shade 3 */

    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_Step();
    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C | RC_BTN_DOWN);
    rc_Step();                                      /* Down pressed with all three held */
    bios_Frame(SCHEMES, APPLY);
    CHECK_EQ(Applied, 1);                           /* cycled to the next scheme */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), RAMPS[1][0]);          /* and the logo is shown in it */
    CHECK_COLOR(PIXEL(LETTER_X, LETTER_Y), RAMPS[1][3]);
    CHECK_EQ(bios_Scheme(), 1);

    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_Step();
    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C | RC_BTN_DOWN);
    rc_Step();
    bios_Frame(SCHEMES, APPLY);
    CHECK_EQ(Applied, 0);                           /* two schemes, so it wraps */
    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_Step();
    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C | RC_BTN_UP);
    rc_Step();
    bios_Frame(SCHEMES, APPLY);
    CHECK_EQ(Applied, 1);                           /* and Up goes the other way */

    GROUP("A and B and C, all three");
    rc_InputFeed(RC_BTN_A | RC_BTN_B);
    rc_Step();
    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_DOWN);
    rc_Step();
    bios_Frame(SCHEMES, APPLY);
    CHECK_EQ(Applied, 1);                           /* two of them is not the combination */
    rc_InputFeed(0);
    rc_Step();

    GROUP("the hold waits while the player picks");
    bios_Again();
    for (n = 0; n < 40; n++) {                      /* into the hold */
        bios_Frame(SCHEMES, APPLY);
        rc_Step();
    }
    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_Step();
    for (n = 0; n < 200; n++) {                     /* held down for far longer than it lasts */
        CHECK(bios_Frame(SCHEMES, APPLY));
        rc_Step();
    }
    rc_InputFeed(0);
    rc_Step();
    CHECK(bios_Frame(SCHEMES, APPLY));              /* still up */
    rc_Step();
    n = Boot();
    CHECK(n > 0 && n < BOOT_FRAMES);                /* it carries on from where it paused */

    GROUP("the colors it pushed are the player's, and are kept");
    CHECK_EQ(bios_Scheme(), 1);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), RAMPS[1][0]);          /* after the reset, still scheme 1 */
    rc_InitHeadless();                              /* and after a whole reset */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), RAMPS[1][0]);
#else
    GROUP("a color game has no scheme to pick");
    CHECK(!rc_Dmg());
    bios_Again();
    Applied = -1;
    for (n = 0; n < 40; n++) {
        bios_Frame(SCHEMES, APPLY);
        rc_Step();
    }
    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_Step();
    rc_InputFeed(RC_BTN_A | RC_BTN_B | RC_BTN_C | RC_BTN_DOWN);
    rc_Step();
    CHECK(bios_Frame(SCHEMES, APPLY));
    CHECK_EQ(Applied, -1);                          /* nothing was pushed */
    rc_InputFeed(0);
    rc_Step();
    n = Boot();
    CHECK(n > 0);                                   /* and the hold ran down as usual */

    GROUP("it paints the logo in its own colors");
    bios_Again();
    for (n = 0; n < 40; n++) {
        bios_Frame(SCHEMES, APPLY);
        rc_Step();
    }
    CHECK_COLOR(PIXEL(0, 0), RC_RGB(31, 31, 31));   /* white behind */
    CHECK_COLOR(PIXEL(LETTER_X, LETTER_Y), RC_RGB(0, 0, 0));    /* black letters */
    Boot();
#endif

    return rct_Report(rc_Dmg() ? "bios (DMG)" : "bios");
}
