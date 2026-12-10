/* test_core.c - the console lifecycle, the frame, and what a reset clears. */

#include "rctest.h"

static int FrameCalls;

static void CountFrame(void *User)
{
    (void)User;
    FrameCalls++;
}

int main(void)
{
    rc_Usage u;
    rc_InputInfo In;
    rc_MapEntry Entry;
    rc_Voice Voice;
    const int Sizes[2] = { 4, 8 };
    static const rc_Color Bg[RC_BG_PALETTE_COLORS] = {
        RC_RGB(31, 31, 31), RC_RGB(31, 0, 0), RC_RGB(0, 31, 0), RC_RGB(0, 0, 31) };
    uint8_t Tile[RC_TILE_BYTES];
    int Ch;

    rc_InitHeadless();

    GROUP("the frame counter");
    CHECK_EQ(rc_FrameCount(), 0);
    rc_Step();
    CHECK_EQ(rc_FrameCount(), 1);
    rc_Step();
    rc_Step();
    CHECK_EQ(rc_FrameCount(), 3);

    GROUP("rc_Run in headless mode");
    rc_Run(CountFrame, NULL);
    CHECK_EQ(FrameCalls, 0);            /* returns at once, without a frame */
    rc_Run(NULL, NULL);                 /* a NULL frame function is ignored */
    CHECK_EQ(FrameCalls, 0);

    GROUP("rc_Step composes the picture");
    {
        const int One[1] = { 1 };
        rc_BanksSetup(One, 1);
        rct_SolidTile(Tile, 2);
        rc_BankLoad(0, 0, Tile, 1);
        rc_BgBind(0, 0, 0);
        rc_BgPalette(0, Bg);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(0, 31, 0));
        CHECK_COLOR(PIXEL(RC_SCREEN_WIDTH - 1, RC_SCREEN_HEIGHT - 1), RC_RGB(0, 31, 0));
        /* Outside the screen reads as 0. */
        CHECK_COLOR(PIXEL(-1, 0), 0);
        CHECK_COLOR(PIXEL(0, RC_SCREEN_HEIGHT), 0);
    }

    GROUP("a reset returns the console to power-on");
    rc_BanksSetup(Sizes, 2);
    rct_SolidTile(Tile, 3);
    rc_BankLoad(0, 0, Tile, 4);
    rc_BgBind(0, 0, 0);
    rc_SpriteBind(0, 1, 0);
    Entry.Tile = 2;
    Entry.Attr = RC_MAP_PALETTE(3);
    rc_MapFill(RC_LAYER_BG, Entry);
    rc_BgScroll(40, 40);
    rc_WindowShow(true);
    rc_SpriteSet(0, 10, 10, 0, 0);
    rc_SpriteSize(RC_SPRITE_8X16);
    memset(&Voice, 0, sizeof Voice);
    Voice.Period = 1000;
    Voice.Volume = 10;
    rc_AudioPlay(RC_CH1, &Voice);
    rc_AudioMaster(0, 0);
    rc_InputFeed(RC_BTN_A);
    rc_Seed(999u);
    rc_Step();
    CHECK(rc_AudioActive(RC_CH1));
    CHECK(rc_Held(RC_BTN_A));

    rc_Reset();

    CHECK_EQ(rc_FrameCount(), 0);
    CHECK_EQ(rc_BankCount(), 0);
    CHECK_EQ(rc_BankSize(0), 0);
    USAGE(u);
    CHECK_EQ(u.Banks, 0);
    CHECK_EQ(u.TilesReserved, 0);
    CHECK_EQ(u.TilesLoaded, 0);
    CHECK_EQ(u.BgTilesBound, 0);
    CHECK_EQ(u.SpriteTilesBound, 0);
    CHECK_EQ(u.SpritesVisible, 0);
    CHECK_EQ(u.SpritesDropped, 0);
    Entry = rc_MapGet(RC_LAYER_BG, 0, 0);
    CHECK_EQ(Entry.Tile, 0);
    CHECK_EQ(Entry.Attr, 0);
    for (Ch = RC_CH1; Ch <= RC_CH4; Ch++) CHECK(!rc_AudioActive(Ch));
    CHECK(!rc_MusicPlaying());
    CHECK(!rc_Held(RC_BTN_ALL));
    CHECK_EQ(rc_SeedCurrent(), RC_SEED_DEFAULT);
    /* All palettes are black again, so the picture is black. */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), 0);
    CHECK_COLOR(PIXEL(80, 72), 0);
    /* The input feed is off, so no device reports anything in headless mode. */
    INPUT_INFO(In);
    CHECK_EQ(In.Physical, 0);
    CHECK_EQ(In.Held, 0);

    GROUP("init after headless only resets");
    rc_Step();
    rc_Init("a title that opens no window");
    CHECK_EQ(rc_FrameCount(), 0);
    rc_Step();
    CHECK_EQ(rc_FrameCount(), 1);
    rc_InitHeadless();                  /* may be called again for a clean start */
    CHECK_EQ(rc_FrameCount(), 0);

    GROUP("NULL and out-of-range arguments are ignored");
    CHECK_EQ(rc_BanksSetup(NULL, 4), 0);
    rc_BankLoad(0, 0, NULL, 1);
    rc_BankClear(-1);
    rc_BgPalette(0, NULL);
    rc_SpritePalette(0, NULL);
    rc_PaletteLoad(NULL);
    rc_MapLoad(RC_LAYER_BG, 0, 0, NULL);
    rc_MapSet(9, 0, 0, Entry);
    rc_SpriteSet(RC_MAX_SPRITES, 0, 0, 0, 0);
    rc_SpriteShow(-1, true);
    rc_AudioPlay(RC_CH1, NULL);
    rc_AudioPlay(99, &Voice);
    rc_AudioStop(99);
    rc_AudioWave(NULL);
    rc_MusicPlay(NULL);
    CHECK(!rc_MusicPlaying());
    rc_Step();
    CHECK_EQ(rc_FrameCount(), 1);       /* the console is still running */

    GROUP("a color game is not a DMG game");
    rc_Reset();
    CHECK(!rc_Dmg());                   /* this program was built without RC_DMG */
    CHECK_EQ(RC_MAX_TILES, 768);
    CHECK_EQ(RC_BIND_SLOTS, 2);
    CHECK_EQ(RC_BG_PALETTES, 8);
    CHECK_EQ(RC_SPRITE_PALETTES, 8);
    CHECK_EQ(RC_MAX_SCREEN_COLORS, 56);
    rc_BgPalette(0, Bg);                /* the colors are this game's to set */
    rc_DmgBgShades(3, 3, 3, 3);         /* and shades do nothing for it */
    rc_DmgSpriteShades(0, 1, 1, 1);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), Bg[0]);    /* no tiles: pixel value 0, palette 0 */
    Entry.Tile = 0;                     /* and its map keeps its attributes */
    Entry.Attr = RC_FLIP_X | RC_MAP_PRIORITY;
    rc_MapSet(RC_LAYER_BG, 0, 0, Entry);
    CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Attr, RC_FLIP_X | RC_MAP_PRIORITY);
    Entry.Attr = 0;
    rc_MapFill(RC_LAYER_BG, Entry);

    GROUP("without RC_DEBUG nothing is counted or warned");
    rc_BgPalette(99, Bg);               /* out of range: silent in this build */
    USAGE(u);
    CHECK_EQ(u.Warnings, 0);
    CHECK_EQ(rc_DebugPixel(0, 0), 0);   /* the public debug API reports zeros */
    CHECK(rc_DebugAudio() == NULL);

    return rct_Report("core");
}
