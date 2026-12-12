/* test_debug.c - the RC_DEBUG build itself: warnings counted per occurrence,
 * the checked calls still doing the work, the on-screen panel staying out of
 * the picture, and a reset clearing the counters. The other suites use the
 * rc_Debug* functions throughout. See rc_dev.h section 15.
 *
 * The warnings this suite prints are what it checks. */

#include "rctest.h"

#define GRAY    RC_RGB(12, 12, 12)

static uint32_t Warnings(void)
{
    rc_Usage u;
    rc_DebugUsage(&u);
    return u.Warnings;
}

bool test_Debug(int Step)
{
    static const rc_Color Gray[RC_BG_PALETTE_COLORS] = { GRAY, GRAY, GRAY, GRAY };
    static const int Sizes[1] = { 4 };
    uint8_t Tiles[4 * RC_TILE_BYTES];
    rc_Usage u;
    rc_ChannelInfo c;
    rc_Voice v;
    int i;

    switch (Step) {
    case 0:
        GROUP("a warning for each occurrence");
        CHECK_EQ(Warnings(), 0);                /* the framework just reset */
        rc_SpriteSet(RC_MAX_SPRITES, 0, 0, 0, 0);
        CHECK_EQ(Warnings(), 1);
        for (i = 0; i < 2; i++) rc_SpriteSet(RC_MAX_SPRITES, 0, 0, 0, 0);  /* one line, twice */
        CHECK_EQ(Warnings(), 3);
        rc_SpriteSet(0, 0, 0, 0, 0);            /* a good call is quiet */
        CHECK_EQ(Warnings(), 3);
        rc_AudioMaster(99, -1);                 /* two values out of range */
        CHECK_EQ(Warnings(), 5);
        rc_Held(0x100);                         /* a bit outside the 8 inputs */
        CHECK_EQ(Warnings(), 6);
        CHECK_EQ(rc_RandomBelow(0), 0);
        CHECK_EQ(rc_RandomRange(5, 4), 5);
        CHECK_EQ(Warnings(), 8);
        CHECK(rc_RandomBelow(6) < 6);
        CHECK_EQ(rc_RandomRange(1, 1), 1);
        CHECK_EQ(Warnings(), 8);

        GROUP("a checked call still does the work");
        rc_BanksSetup(Sizes, 1);
        for (i = 0; i < 4; i++) rct_SolidTile(Tiles + i * RC_TILE_BYTES, 1);
        rc_BankLoad(0, 2, Tiles, 4);            /* warns, and copies the 2 that fit */
        CHECK_EQ(Warnings(), 9);
        rc_DebugUsage(&u);
        CHECK_EQ(u.TilesLoaded, 2);
        memset(&v, 0, sizeof v);
        v.Period = 9999;                        /* warns, and is clamped */
        v.Volume = RC_VOLUME_MAX;
        v.Duty = RC_DUTY_50;
        rc_AudioPlay(RC_CH1, &v);
        CHECK_EQ(Warnings(), 10);
        rc_DebugChannel(RC_CH1, &c);
        CHECK_EQ(c.Period, RC_PERIOD_MAX);
        CHECK(rc_AudioActive(RC_CH1));

        GROUP("the debug panel stays out of the picture");
        rc_BankLoad(0, 0, Tiles, 4);
        rc_BgBind(0, 0, 0);
        rct_BgColors(Gray);
        rc_DebugOverlay(true);
        CHECK(rc_DebugAudio() != NULL);
        CHECK_EQ(rc_DebugPixel(-1, 0), 0);      /* off screen reads 0 */
        CHECK_EQ(rc_DebugPixel(RC_SCREEN_WIDTH, 0), 0);
        CHECK_EQ(rc_DebugPixel(0, -1), 0);
        CHECK_EQ(rc_DebugPixel(0, RC_SCREEN_HEIGHT), 0);
        break;

    case 1:
        CHECK_COLOR(rc_DebugPixel(0, 0), GRAY); /* under the panel's corner */
        CHECK_COLOR(rc_DebugPixel(100, 40), GRAY);
        rc_DebugOverlay(false);

        GROUP("rc_DebugPrint writes the report below");
        rc_DebugPrint();

        GROUP("a reset clears the counters, and debug stays on");
        rc_Reset();
        CHECK_EQ(Warnings(), 0);
        rc_SpriteSet(-1, 0, 0, 0, 0);
        CHECK_EQ(Warnings(), 1);
        break;

    default:
        return false;
    }
    return true;
}
