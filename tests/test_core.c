/* test_core.c - the console's lifecycle: the frame counter, rc_Run() changing
 * frame functions, what rc_Reset() returns to power-on, the limits and colors.
 * See rc_dev.h sections 3, 4 and 5. */

#include "rctest.h"

#define RED     RC_RGB(31, 0, 0)
#define GRAY    RC_RGB(10, 10, 10)

static int   Marker, Probes;
static void *ProbeUser;
static long  ProbeFrame;

/* A frame function of the suite's own: it runs once, then hands back. */
static void Probe(void *User)
{
    Probes++;
    ProbeUser = User;
    ProbeFrame = (long)rc_FrameCount();
    rc_Run(rct_Frame, NULL);
}

bool test_Core(int Step)
{
    static const int OneBank[1] = { 4 };
    static const uint8_t Wave[RC_WAVE_BYTES] = {
        0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0,
        0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0 };
    static const rc_MusicEvent Events[1] = {
        { .Frame = 0, .Channel = RC_CH2, .Op = RC_MUSIC_PLAY,
          .Voice = { .Period = 1000, .Volume = 10, .Duty = RC_DUTY_50 } } };
    static const rc_Music Song = { Events, 1, 60, 0 };
    static const rc_Color Bg[RC_BG_PALETTE_COLORS] = { GRAY, GRAY, GRAY, GRAY };
    static const rc_Color Spr[RC_SPRITE_PALETTE_COLORS] = { RED, RED, RED };
    uint8_t Tiles[2 * RC_TILE_BYTES];
    rc_Voice v;
    rc_ChannelInfo c;
    rc_InputInfo In;
    rc_Usage u;
    rc_MapEntry e;

    switch (Step) {
    case 0:
        GROUP("the frame counter");
        CHECK_EQ(rc_FrameCount(), 0);           /* the framework just reset */
        break;

    case 1:
        CHECK_EQ(rc_FrameCount(), 1);

        GROUP("rc_Run() inside a frame switches from the next frame");
        rc_Run(NULL, &Marker);                  /* ignored: the next step still runs */
        rc_Run(Probe, &Marker);
        CHECK_EQ(Probes, 0);                    /* it returned without calling it */
        break;

    case 2:                                     /* Probe ran on the frame between */
        CHECK_EQ(Probes, 1);
        CHECK(ProbeUser == &Marker);
        CHECK_EQ(ProbeFrame, 2);
        CHECK_EQ(rc_FrameCount(), 3);

        GROUP("rc_Reset() returns everything to power-on");
        rc_BanksSetup(OneBank, 1);
        rct_SolidTile(Tiles, 1);
        rc_BankLoad(0, 0, Tiles, 1);
        rc_BgBind(0, 0, 0);
        rc_SpriteBind(0, 0, 0);
        rc_MapSet(RC_LAYER_BG, 5, 6, rct_Cell(3, 0));
        rc_MapSet(RC_LAYER_WINDOW, 1, 2, rct_Cell(4, 0));
        rc_SpriteSet(7, 10, 10, 0, 0);
        rc_SpriteSize(RC_SPRITE_8X16);
        memset(&v, 0, sizeof v);
        v.Period = 1000;
        v.Volume = RC_VOLUME_MAX;
        v.Duty = RC_DUTY_50;
        rc_AudioPlay(RC_CH1, &v);
        rc_AudioPan(RC_CH4, RC_PAN_LEFT);
        rc_AudioWave(Wave);
        rc_MusicPlay(&Song);
        rc_InputFeed(RC_BTN_A);
        rc_Seed(1234u);
        CHECK_EQ(rc_RandomBelow(0), 0);         /* a checked call that warns */
        break;

    case 3:                                     /* all of it is in effect... */
        CHECK_EQ(rc_BankCount(), 1);
        CHECK(rc_AudioActive(RC_CH1));
        CHECK(rc_MusicPlaying());
        CHECK(rc_Held(RC_BTN_A));
        CHECK_EQ(rc_SeedCurrent(), 1234u);
        rc_DebugUsage(&u);
        CHECK_EQ(u.SpritesVisible, 1);
        CHECK(u.Warnings > 0);

        rc_Reset();                             /* ...until the reset */
        CHECK_EQ(rc_FrameCount(), 0);
        CHECK_EQ(rc_BankCount(), 0);
        CHECK_EQ(rc_BankSize(0), 0);
        e = rc_MapGet(RC_LAYER_BG, 5, 6);
        CHECK_EQ(e.Tile, 0);
        CHECK_EQ(e.Attr, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 1, 2).Tile, 0);
        CHECK(!rc_AudioActive(RC_CH1));
        CHECK(!rc_AudioActive(RC_CH2));
        rc_DebugChannel(RC_CH4, &c);
        CHECK_EQ(c.Pan, RC_PAN_BOTH);
        CHECK(!rc_MusicPlaying());
        CHECK(!rc_Held(RC_BTN_A));
        CHECK_EQ(rc_SeedCurrent(), RC_SEED_DEFAULT);
        rc_DebugUsage(&u);
        CHECK_EQ(u.Warnings, 0);
        CHECK_EQ(u.Banks, 0);
        CHECK_EQ(u.TilesReserved, 0);
        CHECK_EQ(u.TilesLoaded, 0);
        CHECK_EQ(u.BgTilesBound, 0);
        CHECK_EQ(u.SpriteTilesBound, 0);
        break;

    case 4:
        CHECK_EQ(rc_FrameCount(), 1);           /* counting again from 0 */
        rc_DebugUsage(&u);
        CHECK_EQ(u.SpritesVisible, 0);
        rc_DebugInput(&In);
        CHECK_EQ(In.Physical, 0);               /* the feed is off */
        CHECK_EQ(In.Held, 0);
#ifndef RC_DMG
        CHECK_COLOR(rc_DebugPixel(0, 0), RC_RGB(0, 0, 0));  /* palettes are black */
        CHECK_COLOR(rc_DebugPixel(159, 143), RC_RGB(0, 0, 0));
#endif
        /* Wave RAM is zeros again, so the wave channel plays silence. */
        memset(&v, 0, sizeof v);
        v.Period = 1024;
        v.WaveLevel = RC_WAVE_100;
        rc_AudioPlay(RC_CH3, &v);
        /* The sprite size is 8x8 again: tile 0's sprite does not reach row 8. */
        rc_BanksSetup(OneBank, 1);
        rct_SolidTile(Tiles, 1);
        rct_SolidTile(Tiles + RC_TILE_BYTES, 1);
        rc_BankLoad(0, 0, Tiles, 2);
        rc_SpriteBind(0, 0, 0);
        rct_BgColors(Bg);
        rct_SpriteColors(0, Spr);
        rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
        break;

    case 5:
        CHECK(rc_AudioActive(RC_CH3));
        CHECK_EQ(rct_Peak(0), 0);
        CHECK_COLOR(rc_DebugPixel(0, 7), RED);
        CHECK_COLOR(rc_DebugPixel(0, 8), GRAY);

        GROUP("limits");
        CHECK_EQ(RC_SCREEN_WIDTH, 160);
        CHECK_EQ(RC_SCREEN_HEIGHT, 144);
        CHECK_EQ(RC_AUDIO_FRAME_SAMPLES * RC_FRAME_RATE, RC_AUDIO_RATE);
#ifdef RC_DMG
        CHECK_EQ(RC_MAX_TILES, 384);
        CHECK_EQ(RC_MAX_BANKS, 384);
        CHECK_EQ(RC_BIND_SLOTS, 1);
        CHECK_EQ(RC_MAX_BG_TILES, 256);
        CHECK_EQ(RC_MAX_SPRITE_TILES, 256);
        CHECK_EQ(RC_BG_PALETTES, 1);
        CHECK_EQ(RC_SPRITE_PALETTES, 2);
        CHECK_EQ(RC_MAX_SCREEN_COLORS, 10);
#else
        CHECK_EQ(RC_MAX_TILES, 768);
        CHECK_EQ(RC_MAX_BANKS, 768);
        CHECK_EQ(RC_BIND_SLOTS, 2);
        CHECK_EQ(RC_MAX_BG_TILES, 512);
        CHECK_EQ(RC_MAX_SPRITE_TILES, 512);
        CHECK_EQ(RC_BG_PALETTES, 8);
        CHECK_EQ(RC_SPRITE_PALETTES, 8);
        CHECK_EQ(RC_MAX_SCREEN_COLORS, 56);
#endif

        GROUP("colors are 15-bit RGB, 0bbbbbgggggrrrrr");
        CHECK_EQ(RC_RGB(31, 0, 0), 0x001F);
        CHECK_EQ(RC_RGB(0, 31, 0), 0x03E0);
        CHECK_EQ(RC_RGB(0, 0, 31), 0x7C00);
        CHECK_EQ(RC_RGB(32 + 1, 64 + 2, 96 + 3), RC_RGB(1, 2, 3));     /* higher bits dropped */
        CHECK_EQ(RC_COLOR_R(RC_RGB(5, 6, 7)), 5);
        CHECK_EQ(RC_COLOR_G(RC_RGB(5, 6, 7)), 6);
        CHECK_EQ(RC_COLOR_B(RC_RGB(5, 6, 7)), 7);
        break;

    default:
        return false;
    }
    return true;
}
