/* test_tiles.c - the bank layout and the tile pool, loading and clearing tiles,
 * the tile format, binding slots and swapping art by rebinding, and the
 * palettes. See USAGE.md sections 6, 7 and 12. */

#include "rctest.h"

#define C0      RC_RGB(1, 1, 1)
#define C1      RC_RGB(31, 0, 0)
#define C2      RC_RGB(0, 31, 0)
#define C3      RC_RGB(0, 0, 31)

static rc_Usage Usage(void)
{
    rc_Usage u;
    rc_DebugUsage(&u);
    return u;
}

bool test_Tiles(int Step)
{
    static const rc_Color Plain[RC_BG_PALETTE_COLORS] = { C0, C1, C2, C3 };
    static const int Two[2] = { 4, 8 };
    static const int Negative[2] = { -5, 3 };
    static const int Big[2] = { RC_MAX_TILES - 24, 100 };
    static const int Oversize[1] = { RC_MAX_TILES + 100 };
    static const int WholePool[3] = { RC_MAX_TILES, 8, 8 };
    static const int OneBank[1] = { 300 };
    static const int Small[1] = { 4 };
    static const int Pair[2] = { 2, 2 };
    static int Many[RC_MAX_BANKS + 1];
    uint8_t Tile[RC_TILE_BYTES], Four[4 * RC_TILE_BYTES];
    int i, x;

    switch (Step) {
    case 0:
        GROUP("the bank layout");
        CHECK_EQ(rc_BankCount(), 0);            /* power-on: no banks */
        CHECK_EQ(rc_BanksSetup(Two, 2), 2);
        CHECK_EQ(rc_BankCount(), 2);
        CHECK_EQ(rc_BankSize(0), 4);
        CHECK_EQ(rc_BankSize(1), 8);
        CHECK_EQ(rc_BankSize(2), 0);            /* no such bank */
        CHECK_EQ(rc_BankSize(-1), 0);
        CHECK_EQ(Usage().Banks, 2);
        CHECK_EQ(Usage().TilesReserved, 12);
        CHECK_EQ(rc_BanksSetup(Negative, 2), 2);
        CHECK_EQ(rc_BankSize(0), 0);            /* a negative size counts as 0 */
        CHECK_EQ(rc_BankSize(1), 3);
        CHECK_EQ(rc_BanksSetup(Two, 0), 0);     /* a layout of no banks */
        CHECK_EQ(rc_BankCount(), 0);

        GROUP("the tile pool");
        CHECK_EQ(rc_BanksSetup(Big, 2), 2);
        CHECK_EQ(rc_BankSize(0), RC_MAX_TILES - 24);
        CHECK_EQ(rc_BankSize(1), 24);           /* cut to the tiles left */
        CHECK_EQ(Usage().TilesReserved, RC_MAX_TILES);
        CHECK_EQ(rc_BanksSetup(Oversize, 1), 1);
        CHECK_EQ(rc_BankSize(0), RC_MAX_TILES);
        CHECK_EQ(rc_BanksSetup(WholePool, 3), 3);
        CHECK_EQ(rc_BankSize(0), RC_MAX_TILES);
        CHECK_EQ(rc_BankSize(1), 0);            /* later banks get size 0 */
        CHECK_EQ(rc_BankSize(2), 0);
        for (i = 0; i < RC_MAX_BANKS + 1; i++) Many[i] = 1;
        CHECK_EQ(rc_BanksSetup(Many, RC_MAX_BANKS + 1), RC_MAX_BANKS);
        CHECK_EQ(rc_BankCount(), RC_MAX_BANKS);  /* the extra bank is not created */
        CHECK_EQ(rc_BankSize(RC_MAX_BANKS - 1), 1);
        CHECK_EQ(rc_BankSize(RC_MAX_BANKS), 0);

        GROUP("loading and clearing tiles");
        rc_BanksSetup(Two, 2);
        CHECK_EQ(Usage().TilesLoaded, 0);
        rct_SolidTile(Tile, 1);
        for (i = 0; i < 4; i++) rct_SolidTile(Four + i * RC_TILE_BYTES, 2);
        rc_BankLoad(0, 0, Tile, 1);
        CHECK_EQ(Usage().TilesLoaded, 1);
        rc_BankLoad(0, 2, Four, 4);             /* the 2 that fit are copied */
        CHECK_EQ(Usage().TilesLoaded, 3);
        rc_BankLoad(0, 4, Four, 1);             /* first tile past the end */
        rc_BankLoad(0, -1, Four, 1);
        rc_BankLoad(2, 0, Four, 1);             /* no such bank */
        rc_BankLoad(0, 1, Four, 0);             /* no tiles */
        rc_BankLoad(0, 1, Four, -3);
        CHECK_EQ(Usage().TilesLoaded, 3);
        rc_BankLoad(0, 0, Four, 1);             /* loading a tile again counts once */
        CHECK_EQ(Usage().TilesLoaded, 3);
        rc_BankLoad(1, 0, Four, 4);             /* the other bank is its own */
        CHECK_EQ(Usage().TilesLoaded, 7);
        rc_BankClear(0);
        CHECK_EQ(Usage().TilesLoaded, 4);
        rc_BankClear(5);                        /* no such bank */
        CHECK_EQ(Usage().TilesLoaded, 4);
        rc_BankClear(1);
        CHECK_EQ(Usage().TilesLoaded, 0);
        rc_BankLoad(1, 0, Four, 4);
        rc_BanksSetup(Two, 2);                  /* a new layout clears all tiles */
        CHECK_EQ(Usage().TilesLoaded, 0);

        GROUP("binding slots");
        rc_BanksSetup(OneBank, 1);
        CHECK_EQ(Usage().BgTilesBound, 0);      /* all slots start unbound */
        rc_BgBind(0, 0, 0);
        CHECK_EQ(Usage().BgTilesBound, RC_SLOT_TILES);
        rc_BgBind(0, 0, 100);
        CHECK_EQ(Usage().BgTilesBound, 200);    /* 100..299: the rest is past the end */
        rc_BgBind(0, 0, 300);                   /* first tile past the end: unbound */
        CHECK_EQ(Usage().BgTilesBound, 0);
        rc_BgBind(0, 0, 0);
        rc_BgBind(0, 0, -1);
        CHECK_EQ(Usage().BgTilesBound, 0);
        rc_BgBind(0, 0, 0);
        rc_BgBind(RC_BIND_SLOTS, 0, 50);        /* no such slot */
        rc_BgBind(-1, 0, 50);
        CHECK_EQ(Usage().BgTilesBound, RC_SLOT_TILES);
#ifndef RC_DMG
        rc_BgBind(1, 0, 100);
        CHECK_EQ(Usage().BgTilesBound, 300);    /* 0..255 and 100..299, each counted once */
        rc_BgBind(1, RC_NO_BANK, 0);
        CHECK_EQ(Usage().BgTilesBound, RC_SLOT_TILES);
#endif
        rc_BgBind(0, RC_NO_BANK, 0);
        CHECK_EQ(Usage().BgTilesBound, 0);
        rc_SpriteBind(0, 0, 44);
        CHECK_EQ(Usage().SpriteTilesBound, RC_SLOT_TILES);
        CHECK_EQ(Usage().BgTilesBound, 0);      /* the two groups are apart */
        rc_BgBind(0, 0, 0);
        rc_BanksSetup(OneBank, 1);              /* a new layout unbinds every slot */
        CHECK_EQ(Usage().BgTilesBound, 0);
        CHECK_EQ(Usage().SpriteTilesBound, 0);

        GROUP("tiles are drawn as they were loaded");
        rc_BanksSetup(Small, 1);
        rct_SolidTile(Tile, 1);
        rc_BankLoad(0, 0, Tile, 1);
        rct_SolidTile(Tile, 3);                 /* the bank kept its own copy */
        /* Tile 2 is the format's own example: a row of 0,1,2,3,0,1,2,3 is low
         * byte 0x55 and high byte 0x33. Only its top row is set. */
        memset(Tile, 0, sizeof Tile);
        Tile[0] = 0x55;
        Tile[1] = 0x33;
        rc_BankLoad(0, 2, Tile, 1);
        rc_BgBind(0, 0, 0);
        rct_BgColors(Plain);
        rc_MapFill(RC_LAYER_BG, rct_Cell(0, 0));
        rc_MapSet(RC_LAYER_BG, 1, 0, rct_Cell(1, 0));       /* never loaded */
        rc_MapSet(RC_LAYER_BG, 2, 0, rct_Cell(200, 0));     /* past the end of the bank */
        rc_MapSet(RC_LAYER_BG, 3, 0, rct_Cell(0, RC_MAP_SLOT1));   /* an unbound slot */
        rc_MapSet(RC_LAYER_BG, 4, 0, rct_Cell(2, 0));
        break;

    case 1:
        CHECK_COLOR(rc_DebugPixel(0, 0), C1);
        CHECK_COLOR(rc_DebugPixel(7, 7), C1);
        CHECK_COLOR(rc_DebugPixel(8, 0), C0);   /* each of these draws as value 0 */
        CHECK_COLOR(rc_DebugPixel(16, 0), C0);
#ifdef RC_DMG
        CHECK_COLOR(rc_DebugPixel(24, 0), C1);  /* a DMG game has no slot 1 bit */
#else
        CHECK_COLOR(rc_DebugPixel(24, 0), C0);
#endif
        for (x = 0; x < 8; x++) CHECK_COLOR(rc_DebugPixel(32 + x, 0), Plain[x % 4]);
        CHECK_COLOR(rc_DebugPixel(33, 1), C0);
        rc_BankClear(0);
        break;

    case 2:
        CHECK_COLOR(rc_DebugPixel(0, 0), C0);   /* cleared tiles are value 0 */
        CHECK_COLOR(rc_DebugPixel(33, 0), C0);

        GROUP("rebinding a slot swaps the art");
        rc_BanksSetup(Pair, 2);
        rct_SolidTile(Tile, 1);
        rc_BankLoad(0, 0, Tile, 1);
        rct_SolidTile(Tile, 3);
        rc_BankLoad(0, 1, Tile, 1);
        rct_SolidTile(Tile, 2);
        rc_BankLoad(1, 0, Tile, 1);
        rc_BgBind(0, 0, 0);
        rc_MapFill(RC_LAYER_BG, rct_Cell(0, 0));
        break;

    case 3:
        CHECK_COLOR(rc_DebugPixel(0, 0), C1);   /* bank 0, tile 0 */
        rc_BgBind(0, 1, 0);
        break;

    case 4:
        CHECK_COLOR(rc_DebugPixel(0, 0), C2);   /* bank 1, tile 0 */
        rc_BgBind(0, 0, 1);
        break;

    case 5:
        CHECK_COLOR(rc_DebugPixel(0, 0), C3);   /* index 0 is bank 0's tile 1 */
        rc_BgBind(0, RC_NO_BANK, 0);
        break;

    case 6:
        CHECK_COLOR(rc_DebugPixel(0, 0), C0);   /* unbound: value 0 */
        rc_BanksSetup(Pair, 2);                 /* the same layout, cleared */
        rc_BgBind(0, 0, 0);
        break;

    case 7:
        CHECK_COLOR(rc_DebugPixel(0, 0), C0);
        break;

#ifndef RC_DMG
    case 8:
        GROUP("background palettes");
        {
            static const rc_Color Pal0[RC_BG_PALETTE_COLORS] = { C0, 0x8000 | C1, C2, C3 };
            static const rc_Color Pal7[RC_BG_PALETTE_COLORS] = { C0, C2, C2, C2 };
            static const rc_Color Wrong[RC_BG_PALETTE_COLORS] = { C3, C3, C3, C3 };

            rc_BanksSetup(Small, 1);
            rct_SolidTile(Tile, 1);
            rc_BankLoad(0, 0, Tile, 1);
            rc_BgBind(0, 0, 0);
            rc_SpriteBind(0, 0, 0);
            rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(0, RC_MAP_PALETTE(0)));
            rc_MapSet(RC_LAYER_BG, 1, 0, rct_Cell(0, RC_MAP_PALETTE(7)));
            rc_BgPalette(0, Pal0);
            rc_BgPalette(7, Pal7);
            rc_BgPalette(RC_BG_PALETTES, Wrong);    /* no such palette */
            rc_BgPalette(-1, Wrong);
        }
        break;

    case 9:
        CHECK_COLOR(rc_DebugPixel(0, 0), C1);   /* bit 15 is ignored */
        CHECK_COLOR(rc_DebugPixel(8, 0), C2);
        {
            static rc_Color Bg[RC_BG_PALETTES * RC_BG_PALETTE_COLORS];
            static rc_Color Spr[RC_SPRITE_PALETTES * RC_SPRITE_PALETTE_COLORS];
            rc_PaletteData Data;

            GROUP("rc_PaletteLoad");
            for (i = 0; i < RC_BG_PALETTES * RC_BG_PALETTE_COLORS; i++) Bg[i] = RC_RGB(i, 0, 0);
            for (i = 0; i < RC_SPRITE_PALETTES * RC_SPRITE_PALETTE_COLORS; i++) Spr[i] = RC_RGB(0, i, 0);
            Data.Bg = Bg;
            Data.Sprite = Spr;
            Data.BgCount = RC_BG_PALETTES;
            Data.SpriteCount = RC_SPRITE_PALETTES;
            rc_PaletteLoad(&Data);
            rc_SpriteSet(0, 16, 8, 0, RC_SPRITE_PALETTE(7));
        }
        break;

    case 10:
        CHECK_COLOR(rc_DebugPixel(0, 0), RC_RGB(1, 0, 0));                           /* palette 0, value 1 */
        CHECK_COLOR(rc_DebugPixel(8, 0), RC_RGB(7 * RC_BG_PALETTE_COLORS + 1, 0, 0)); /* palette 7 */
        CHECK_COLOR(rc_DebugPixel(16, 8), RC_RGB(0, 7 * RC_SPRITE_PALETTE_COLORS, 0)); /* sprite palette 7 */
        {
            static rc_Color Blue[2 * RC_BG_PALETTE_COLORS];
            static rc_Color Spr[RC_SPRITE_PALETTE_COLORS];
            rc_PaletteData Data;

            for (i = 0; i < 2 * RC_BG_PALETTE_COLORS; i++) Blue[i] = C3;
            Data.Bg = Blue;                     /* palettes 0 and 1 only */
            Data.Sprite = Spr;
            Data.BgCount = 2;
            Data.SpriteCount = 0;               /* no sprite palettes */
            rc_PaletteLoad(&Data);
        }
        break;

    case 11:
        CHECK_COLOR(rc_DebugPixel(0, 0), C3);
        CHECK_COLOR(rc_DebugPixel(8, 0), RC_RGB(7 * RC_BG_PALETTE_COLORS + 1, 0, 0));
        CHECK_COLOR(rc_DebugPixel(16, 8), RC_RGB(0, 7 * RC_SPRITE_PALETTE_COLORS, 0));
        {
            static rc_Color Bg[RC_BG_PALETTES * RC_BG_PALETTE_COLORS];
            rc_PaletteData Data;

            for (i = 0; i < RC_BG_PALETTES * RC_BG_PALETTE_COLORS; i++) Bg[i] = C2;
            Data.Bg = Bg;
            Data.Sprite = NULL;
            Data.BgCount = 99;                  /* clamped to the 8 that exist */
            Data.SpriteCount = 0;
            rc_PaletteLoad(&Data);
        }
        break;

    case 12:
        CHECK_COLOR(rc_DebugPixel(8, 0), C2);   /* palette 7 was loaded */
        break;
#endif /* !RC_DMG */

    default:
        return false;
    }
    return true;
}
