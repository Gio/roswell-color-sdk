/* test_dmg.c - DMG mode: shades and the ramps the console pushes, the green
 * screen before any ramp, what a reset keeps, the missing attribute byte and
 * second slot. In the color build, that the DMG calls do nothing. See USAGE.md
 * section 14; the smaller limits are checked in test_core.c and test_tiles.c. */

#include "rctest.h"

#define RED     RC_RGB(31, 0, 0)
#define GREEN   RC_RGB(0, 31, 0)
#define BLUE    RC_RGB(0, 0, 31)
#define YELLOW  RC_RGB(31, 31, 0)
#define CYAN    RC_RGB(0, 31, 31)
#define MAGENTA RC_RGB(31, 0, 31)
#define WHITE   RC_RGB(31, 31, 31)
#define GRAY    RC_RGB(15, 15, 15)

/* Background pixel value v is drawn at (v * 8, 0). Sprite 0 at (0, 16) and
 * sprite 1 at (8, 16) are pixel value 1, in palettes 0 and 5. Sprite 2 at
 * (16, 16) is pixel value 2 in palette 0, through slot 1. */
static void SetUp(void)
{
    static const int Sizes[1] = { 8 };
    uint8_t Tiles[4 * RC_TILE_BYTES];
    int v;

    rc_BanksSetup(Sizes, 1);
    for (v = 0; v < 4; v++) rct_SolidTile(Tiles + v * RC_TILE_BYTES, v);
    rc_BankLoad(0, 0, Tiles, 4);
    rc_BgBind(0, 0, 0);
    rc_SpriteBind(0, 0, 0);
    for (v = 0; v < 4; v++) rc_MapSet(RC_LAYER_BG, v, 0, rct_Cell(v, 0));
    rc_SpriteSet(0, 0, 16, 1, RC_SPRITE_PALETTE(0));
    rc_SpriteSet(1, 8, 16, 1, RC_SPRITE_PALETTE(5));
    rc_SpriteSet(2, 16, 16, 2, RC_SPRITE_PALETTE(0) | RC_SPRITE_SLOT1);
}

static rc_Color BgPixel(int Value) { return rc_DebugPixel(Value * 8, 0); }

#ifdef RC_DMG

bool test_Dmg(int Step)
{
    static const rc_Color Ramp[RC_DMG_SHADES] = { RED, GREEN, BLUE, YELLOW };
    static const rc_Color Obp0[RC_DMG_SHADES] = { WHITE, CYAN, MAGENTA, GRAY };
    static const rc_Color Obp1[RC_DMG_SHADES] = { GRAY, YELLOW, RED, BLUE };
    static const rc_Color Other[RC_BG_PALETTE_COLORS] = { WHITE, WHITE, WHITE, WHITE };
    static const rc_MapEntry Block[2] = { { 1, RC_FLIP_X }, { 2, RC_MAP_PALETTE(1) } };
    rc_PaletteData Data;
    rc_MapData Map;
    rc_Usage u;
    int v, Bound;

    switch (Step) {
    case 0:
        GROUP("a DMG game");
        CHECK(rc_Dmg());
        SetUp();
        break;

    case 1:
        GROUP("the DMG's own green screen, before a ramp is pushed");
        for (v = 0; v < 4; v++) {
            rc_Color c = BgPixel(v);
            CHECK(RC_COLOR_G(c) > RC_COLOR_R(c) && RC_COLOR_G(c) > RC_COLOR_B(c));
        }
        CHECK(RC_COLOR_G(BgPixel(0)) > RC_COLOR_G(BgPixel(1)));     /* light to dark */
        CHECK(RC_COLOR_G(BgPixel(1)) > RC_COLOR_G(BgPixel(2)));
        CHECK(RC_COLOR_G(BgPixel(2)) > RC_COLOR_G(BgPixel(3)));
        CHECK_COLOR(rc_DebugPixel(0, 16), BgPixel(1));               /* the sprites' too */
        CHECK_COLOR(rc_DebugPixel(8, 16), BgPixel(1));

        GROUP("the ramps the console pushes");
        bios__DmgBgColors(Ramp);
        bios__DmgSpriteColors(0, Obp0);
        bios__DmgSpriteColors(1, Obp1);
        break;

    case 2:
        for (v = 0; v < 4; v++) CHECK_COLOR(BgPixel(v), Ramp[v]);
        CHECK_COLOR(rc_DebugPixel(0, 16), Obp0[1]);
        CHECK_COLOR(rc_DebugPixel(8, 16), Obp1[1]);     /* palette 5 is palette 1 */
        CHECK_COLOR(rc_DebugPixel(16, 16), Obp0[2]);    /* RC_SPRITE_SLOT1 dropped */

        bios__DmgBgColors(NULL);                        /* no ramp: unchanged */
        bios__DmgSpriteColors(0, NULL);
        bios__DmgSpriteColors(2, Other);                /* no such palette */
        bios__DmgSpriteColors(-1, Other);

        GROUP("shade selectors");
        rc_DmgBgShades(3, 2, 1, 0);
        rc_DmgSpriteShades(0, 3, 3, 3);
        rc_DmgSpriteShades(2, 0, 0, 0);                 /* no such palette */
        rc_DmgSpriteShades(-1, 0, 0, 0);
        break;

    case 3:
        for (v = 0; v < 4; v++) CHECK_COLOR(BgPixel(v), Ramp[3 - v]);
        CHECK_COLOR(rc_DebugPixel(0, 16), Obp0[3]);
        CHECK_COLOR(rc_DebugPixel(8, 16), Obp1[1]);
        rc_DmgBgShades(-1, 9, 0, 0);                    /* clamped to 0..3 */
        rc_DmgSpriteShades(1, -4, 2, 3);
        break;

    case 4:
        CHECK_COLOR(BgPixel(0), Ramp[0]);
        CHECK_COLOR(BgPixel(1), Ramp[3]);
        CHECK_COLOR(rc_DebugPixel(8, 16), Obp1[0]);

        GROUP("no colors of its own");
        rc_BgPalette(0, Other);
        rc_SpritePalette(0, Other);
        rc_SpritePalette(1, Other);
        Data.Bg = Other;
        Data.Sprite = Other;
        Data.BgCount = 1;
        Data.SpriteCount = 1;
        rc_PaletteLoad(&Data);
        break;

    case 5:
        CHECK_COLOR(BgPixel(0), Ramp[0]);
        CHECK_COLOR(BgPixel(1), Ramp[3]);
        CHECK_COLOR(rc_DebugPixel(0, 16), Obp0[3]);

        GROUP("no attribute byte");
        rc_MapSet(RC_LAYER_BG, 10, 10, rct_Cell(5, RC_MAP_PALETTE(3) | RC_MAP_SLOT1 | RC_FLIP_X | RC_MAP_PRIORITY));
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 10, 10).Tile, 5);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 10, 10).Attr, 0);
        rc_MapFill(RC_LAYER_WINDOW, rct_Cell(6, RC_FLIP_Y));
        CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 31, 31).Tile, 6);
        CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 31, 31).Attr, 0);
        Map.Entries = Block;
        Map.Width = 2;
        Map.Height = 1;
        rc_MapLoad(RC_LAYER_BG, 20, 20, &Map);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 20, 20).Tile, 1);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 20, 20).Attr, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 21, 20).Attr, 0);

        GROUP("one slot per group");
        rc_DebugUsage(&u);
        Bound = u.BgTilesBound;
        CHECK(Bound > 0);
        rc_BgBind(1, 0, 0);
        rc_SpriteBind(1, 0, 0);
        rc_DebugUsage(&u);
        CHECK_EQ(u.BgTilesBound, Bound);
        CHECK_EQ(u.SpriteTilesBound, Bound);

        GROUP("a reset keeps the ramps and returns the selectors to 0,1,2,3");
        rc_Reset();
        CHECK(rc_Dmg());
        SetUp();
        break;

    case 6:
        for (v = 0; v < 4; v++) CHECK_COLOR(BgPixel(v), Ramp[v]);
        CHECK_COLOR(rc_DebugPixel(0, 16), Obp0[1]);
        CHECK_COLOR(rc_DebugPixel(8, 16), Obp1[1]);
        break;

    default:
        return false;
    }
    return true;
}

#else /* a color game */

bool test_Dmg(int Step)
{
    static const rc_Color Colors[RC_BG_PALETTE_COLORS] = { RED, GREEN, BLUE, YELLOW };
    static const rc_Color Sprite[RC_SPRITE_PALETTE_COLORS] = { CYAN, MAGENTA, GRAY };
    static const rc_Color Other[RC_DMG_SHADES] = { WHITE, WHITE, WHITE, WHITE };
    int v;

    switch (Step) {
    case 0:
        GROUP("a color game is not a DMG game");
        CHECK(!rc_Dmg());
        SetUp();
        rc_BgPalette(0, Colors);
        rc_SpritePalette(0, Sprite);
        break;

    case 1:
        GROUP("the DMG calls do nothing in it");
        for (v = 0; v < 4; v++) CHECK_COLOR(BgPixel(v), Colors[v]);
        CHECK_COLOR(rc_DebugPixel(0, 16), Sprite[0]);
        rc_DmgBgShades(3, 3, 3, 3);
        rc_DmgSpriteShades(0, 0, 0, 0);
        bios__DmgBgColors(Other);
        bios__DmgSpriteColors(0, Other);
        CHECK(!rc_Dmg());
        break;

    case 2:
        for (v = 0; v < 4; v++) CHECK_COLOR(BgPixel(v), Colors[v]);
        CHECK_COLOR(rc_DebugPixel(0, 16), Sprite[0]);
        break;

    default:
        return false;
    }
    return true;
}

#endif /* RC_DMG */
