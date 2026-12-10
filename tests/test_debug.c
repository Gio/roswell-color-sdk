/* test_debug.c - the RC_DEBUG build: the checked calls, the warning count and
 * the debug API. This is the one test program compiled with RC_DEBUG, so the
 * warnings it prints below are the point, not a problem. */

#include "rctest.h"

#ifndef RC_DEBUG
#error "test_debug.c must be built with RC_DEBUG (the Makefile does this)."
#endif

int main(void)
{
    static const rc_Color Bg[RC_BG_PALETTE_COLORS] = {
        RC_RGB(1, 1, 1), RC_RGB(31, 0, 0), RC_RGB(0, 31, 0), RC_RGB(0, 0, 31) };
    static const rc_Color WithBit15[RC_BG_PALETTE_COLORS] = { 0xFFFF, 0, 0, 0 };
    const int Sizes[1] = { 4 };
    uint8_t Tiles[4 * RC_TILE_BYTES];
    rc_Usage u;
    rc_LineInfo Li;
    rc_ChannelInfo c;
    rc_InputInfo In;
    rc_Voice v;
    rc_MapEntry e;
    int List[RC_MAX_SPRITES], i;

    rc_InitHeadless();
    rc_DebugOverlay(false);         /* there is no window to draw on anyway */

    GROUP("the debug API reports real data");
    rc_BanksSetup(Sizes, 1);
    rc_DebugUsage(&u);
    CHECK_EQ(u.Banks, 1);
    CHECK_EQ(u.TilesReserved, 4);
    CHECK_EQ(u.Warnings, 0);
    CHECK(rc_DebugAudio() != NULL);

    for (i = 0; i < 4; i++) rct_SolidTile(Tiles + i * RC_TILE_BYTES, 1);
    rc_BankLoad(0, 0, Tiles, 4);
    rc_BgBind(0, 0, 0);
    rc_BgPalette(0, Bg);
    e.Tile = 0;
    e.Attr = RC_MAP_PALETTE(0);
    rc_MapFill(RC_LAYER_BG, e);
    rc_Step();
    CHECK_COLOR(rc_DebugPixel(0, 0), RC_RGB(31, 0, 0));

    /* NULL outputs are ignored rather than crashing. */
    rc_DebugUsage(NULL);
    rc_DebugLine(0, NULL);
    rc_DebugChannel(RC_CH1, NULL);
    rc_DebugInput(NULL);
    CHECK_EQ(rc_DebugDropped(NULL), 0);

    GROUP("a warning per occurrence, printed once per line");
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 0);
    rc_BgPalette(RC_BG_PALETTES, Bg);               /* out of range */
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 1);
    rc_BgPalette(RC_BG_PALETTES, Bg);               /* a new occurrence... */
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 2);                        /* ...counted, printed once */

    rc_BgPalette(0, WithBit15);                     /* one color uses bit 15 */
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 3);
    rc_BgPalette(0, NULL);                          /* colors are NULL */
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 4);
    rc_BgPalette(0, Bg);                            /* a good call warns not */
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 4);

    GROUP("a checked call still does the work");
    rc_BankLoad(0, 2, Tiles, 4);                    /* warns, copies the 2 that fit */
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 5);
    CHECK_EQ(u.TilesLoaded, 4);                     /* 4 were already loaded */
    rc_BankClear(0);
    rc_BankLoad(0, 2, Tiles, 4);
    rc_DebugUsage(&u);
    CHECK_EQ(u.TilesLoaded, 2);                     /* exactly the part that fits */

    memset(&v, 0, sizeof v);
    v.Period = 9999;                                /* clamped, and warned about */
    v.Volume = RC_VOLUME_MAX;
    v.Duty = RC_DUTY_50;
    rc_DebugUsage(&u);
    i = (int)u.Warnings;
    rc_AudioPlay(RC_CH1, &v);
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, i + 1);
    rc_DebugChannel(RC_CH1, &c);
    CHECK_EQ(c.Period, RC_PERIOD_MAX);
    CHECK(rc_AudioActive(RC_CH1));

    GROUP("the generator is checked too");
    rc_DebugUsage(&u);
    i = (int)u.Warnings;
    CHECK_EQ(rc_RandomBelow(0), 0);
    CHECK_EQ(rc_RandomRange(5, 4), 5);
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, i + 2);
    /* Good calls stay quiet. */
    CHECK(rc_RandomBelow(6) < 6);
    CHECK(rc_RandomRange(1, 1) == 1);
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, i + 2);

    GROUP("other checked calls");
    rc_DebugUsage(&u);
    i = (int)u.Warnings;
    rc_SpriteSet(RC_MAX_SPRITES, 0, 0, 0, 0);       /* no such sprite */
    rc_MapSet(RC_LAYER_BG, RC_MAP_SIZE, 0, e);      /* no such cell */
    rc_Held(0x100);                                 /* a bit outside the inputs */
    rc_AudioMaster(99, 99);                         /* two values out of range */
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, i + 5);

    GROUP("dropped sprites are reported");
    rc_SpritesHideAll();
    for (i = 0; i < 11; i++) rc_SpriteSet(i, i * 8, 0, 0, 0);
    rc_Step();
    rc_DebugLine(0, &Li);
    CHECK_EQ(Li.Covering, 11);
    CHECK_EQ(Li.DrawnCount, RC_MAX_SPRITES_PER_LINE);
    CHECK_EQ(Li.DroppedCount, 1);
    CHECK_EQ(rc_DebugDropped(List), 1);
    CHECK_EQ(List[0], 10);
    CHECK_EQ(rc_DebugSpriteDroppedLines(10), RC_TILE_PIXELS);
    rc_DebugInput(&In);
    CHECK_EQ(In.Held, 0);

    GROUP("rc_DebugPrint writes the report");
    rc_DebugPrint();                /* the block of text below is the report */

    GROUP("a reset clears the counters");
    rc_Reset();
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 0);
    CHECK_EQ(u.Banks, 0);
    CHECK_EQ(u.SpritesVisible, 0);
    /* And debug is still on after it. */
    rc_BgPalette(RC_BG_PALETTES, Bg);
    rc_DebugUsage(&u);
    CHECK_EQ(u.Warnings, 1);

    return rct_Report("debug");
}
