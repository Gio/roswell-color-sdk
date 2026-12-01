/* test_bios.c - the boot sequence in bios/: the logo, the hand-over, and a DMG game's
 * scheme picker. Built twice: as a color game, and as a DMG game (test_biosdmg.c). */

#include "rctest.h"
#include "bios.h"

#define BOOT_FRAMES 150     /* FADE + HOLD + FADE in bios.c */
#define LETTER_X    57      /* a lit pixel of the Z: map cell 7, pixel 1 of its row */
#define LETTER_Y    64

static int g_applied;

/* Two schemes for the picker to cycle, and what pushing one does. A color game has
 * none of this: it names its own colors. */
#ifdef RC_DMG
static const rc_color RAMPS[2][RC_DMG_SHADES] = {
    { 0x7FFF, 0x5294, 0x294A, 0x0000 },     /* 0: white down to black */
    { 0x0000, 0x4200, 0x037F, 0x7FFF }      /* 1: black up to white */
};

static void apply(int k)
{
    g_applied = k;
    rc_dmg_bg_colors(RAMPS[k]);
    rc_dmg_sprite_colors(0, RAMPS[k]);
    rc_dmg_sprite_colors(1, RAMPS[k]);
}

#define SCHEMES 2
#define APPLY   apply
#else
#define SCHEMES 0
#define APPLY   NULL
#endif

/* Frames of the boot sequence until it hands over, up to a sane limit. */
static int boot(void)
{
    int n = 0;
    while (n < 1000 && bios_frame(SCHEMES, APPLY)) {
        rc_step();
        n++;
    }
    return n;
}

int main(void)
{
    rc_usage u;
    int n;

    rc_init_headless();
    g_applied = -1;

    GROUP("it owns the frame until it is done");
    CHECK(bios_frame(SCHEMES, APPLY));              /* the first frame draws it */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), PIXEL(LETTER_X, LETTER_Y));    /* faded right out: one color */
    USAGE(u);
    CHECK_EQ(u.banks, 1);                  /* the logo's own bank */
    CHECK(u.tiles_loaded >= 9);

    GROUP("it fades in, holds, and fades out");
    for (n = 1; n < 40; n++) {                      /* into the hold */
        CHECK(bios_frame(SCHEMES, APPLY));
        rc_step();
    }
    CHECK(PIXEL(LETTER_X, LETTER_Y) != PIXEL(0, 0));    /* the wordmark is up */
    n += boot();
    CHECK_EQ(n, BOOT_FRAMES);                       /* 150 frames in all */
    CHECK(!bios_frame(SCHEMES, APPLY));             /* and it stays done */
    CHECK(!bios_frame(SCHEMES, APPLY));

    GROUP("it hands over a clean console");
    USAGE(u);
    CHECK_EQ(u.banks, 0);                  /* the logo's tiles are gone */
    CHECK_EQ(u.tiles_loaded, 0);
    CHECK_EQ(rc_map_get(RC_LAYER_BG, 7, 8).tile, 0);
    CHECK_EQ(rc_frame_count(), 0);                  /* the game's first frame is frame 0 */

    GROUP("Start skips it");
    bios_again();
    CHECK(bios_frame(SCHEMES, APPLY));
    rc_step();
    rc_input_feed(RC_BTN_START);
    rc_step();                                      /* now Start reads as pressed */
    CHECK(!bios_frame(SCHEMES, APPLY));             /* skipped, and handed over */
    rc_input_feed(0);
    rc_step();
    USAGE(u);
    CHECK_EQ(u.banks, 0);

#ifdef RC_DMG
    GROUP("a DMG game picks its scheme");
    CHECK(rc_dmg());
    bios_again();
    g_applied = -1;
    CHECK(bios_frame(SCHEMES, APPLY));
    CHECK_EQ(g_applied, 0);                         /* scheme 0 is pushed as it starts */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), RAMPS[0][0]);          /* the screen is its shade 0 */
    for (n = 0; n < 40; n++) {                      /* into the hold, where the picker lives */
        bios_frame(SCHEMES, APPLY);
        rc_step();
    }
    CHECK_COLOR(PIXEL(LETTER_X, LETTER_Y), RAMPS[0][3]);    /* the wordmark, shade 3 */

    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_step();
    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C | RC_BTN_DOWN);
    rc_step();                                      /* Down pressed with all three held */
    bios_frame(SCHEMES, APPLY);
    CHECK_EQ(g_applied, 1);                         /* cycled to the next scheme */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), RAMPS[1][0]);          /* and the logo is shown in it */
    CHECK_COLOR(PIXEL(LETTER_X, LETTER_Y), RAMPS[1][3]);
    CHECK_EQ(bios_scheme(), 1);

    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_step();
    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C | RC_BTN_DOWN);
    rc_step();
    bios_frame(SCHEMES, APPLY);
    CHECK_EQ(g_applied, 0);                         /* two schemes, so it wraps */
    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_step();
    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C | RC_BTN_UP);
    rc_step();
    bios_frame(SCHEMES, APPLY);
    CHECK_EQ(g_applied, 1);                         /* and Up goes the other way */

    GROUP("A and B and C, all three");
    rc_input_feed(RC_BTN_A | RC_BTN_B);
    rc_step();
    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_DOWN);
    rc_step();
    bios_frame(SCHEMES, APPLY);
    CHECK_EQ(g_applied, 1);                         /* two of them is not the combination */
    rc_input_feed(0);
    rc_step();

    GROUP("the hold waits while the player picks");
    bios_again();
    for (n = 0; n < 40; n++) {                      /* into the hold */
        bios_frame(SCHEMES, APPLY);
        rc_step();
    }
    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_step();
    for (n = 0; n < 200; n++) {                     /* held down for far longer than it lasts */
        CHECK(bios_frame(SCHEMES, APPLY));
        rc_step();
    }
    rc_input_feed(0);
    rc_step();
    CHECK(bios_frame(SCHEMES, APPLY));              /* still up */
    rc_step();
    n = boot();
    CHECK(n > 0 && n < BOOT_FRAMES);                /* it carries on from where it paused */

    GROUP("the colors it pushed are the player's, and are kept");
    CHECK_EQ(bios_scheme(), 1);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), RAMPS[1][0]);          /* after the reset, still scheme 1 */
    rc_init_headless();                             /* and after a whole reset */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), RAMPS[1][0]);
#else
    GROUP("a color game has no scheme to pick");
    CHECK(!rc_dmg());
    bios_again();
    g_applied = -1;
    for (n = 0; n < 40; n++) {
        bios_frame(SCHEMES, APPLY);
        rc_step();
    }
    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C);
    rc_step();
    rc_input_feed(RC_BTN_A | RC_BTN_B | RC_BTN_C | RC_BTN_DOWN);
    rc_step();
    CHECK(bios_frame(SCHEMES, APPLY));
    CHECK_EQ(g_applied, -1);                        /* nothing was pushed */
    rc_input_feed(0);
    rc_step();
    n = boot();
    CHECK(n > 0);                                   /* and the hold ran down as usual */

    GROUP("it paints the logo in its own colors");
    bios_again();
    for (n = 0; n < 40; n++) {
        bios_frame(SCHEMES, APPLY);
        rc_step();
    }
    CHECK_COLOR(PIXEL(0, 0), RC_RGB(31, 31, 31));   /* white behind */
    CHECK_COLOR(PIXEL(LETTER_X, LETTER_Y), RC_RGB(0, 0, 0));    /* black letters */
    boot();
#endif

    return rct_report(rc_dmg() ? "bios (DMG)" : "bios");
}
