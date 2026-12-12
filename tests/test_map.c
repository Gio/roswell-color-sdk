/* test_map.c - the two map layers: setting, reading, filling and loading cells,
 * drawing the background, scrolling, flips, palettes and the second slot, and
 * the window. See rc_dev.h section 7. */

#include "rctest.h"

#define C0      RC_RGB(1, 1, 1)
#define C1      RC_RGB(31, 0, 0)
#define C2      RC_RGB(0, 31, 0)
#define C3      RC_RGB(0, 0, 31)
#define YELLOW  RC_RGB(31, 31, 0)

/* A DMG game has no attribute byte: a cell reads back attr 0. */
#ifdef RC_DMG
#define KEPT(Attr) 0
#else
#define KEPT(Attr) (Attr)
#endif

/* Tile 0: value 1   tile 1: value 2   tile 2: a value-3 dot at its top-left
 * tile 3: a value-3 dot at its top-right   tile 4: never loaded, so value 0 */
static void LoadTiles(void)
{
    static const int Sizes[1] = { 8 };
    static const rc_Color Plain[RC_BG_PALETTE_COLORS] = { C0, C1, C2, C3 };
    uint8_t Tiles[4 * RC_TILE_BYTES];

    rc_BanksSetup(Sizes, 1);
    rct_SolidTile(Tiles + 0 * RC_TILE_BYTES, 1);
    rct_SolidTile(Tiles + 1 * RC_TILE_BYTES, 2);
    rct_DotTile(Tiles + 2 * RC_TILE_BYTES, 0, 0, 3);
    rct_DotTile(Tiles + 3 * RC_TILE_BYTES, 7, 0, 3);
    rc_BankLoad(0, 0, Tiles, 4);
    rc_BgBind(0, 0, 0);
    rct_BgColors(Plain);
}

bool test_Map(int Step)
{
    static const rc_MapEntry Block[6] = {
        { 1, RC_FLIP_X }, { 2, 0 }, { 3, 0 },
        { 4, 0 },         { 5, 0 }, { 6, 0 } };
    rc_MapData Data;
    rc_MapEntry e;
    int x, y, Wrong;

    switch (Step) {
    case 0:
        GROUP("setting and reading cells");
        e = rc_MapGet(RC_LAYER_BG, 3, 4);       /* power-on: zero entries */
        CHECK_EQ(e.Tile, 0);
        CHECK_EQ(e.Attr, 0);
        rc_MapSet(RC_LAYER_BG, 3, 4, rct_Cell(7, RC_MAP_PALETTE(2) | RC_FLIP_X));
        e = rc_MapGet(RC_LAYER_BG, 3, 4);
        CHECK_EQ(e.Tile, 7);
        CHECK_EQ(e.Attr, KEPT(RC_MAP_PALETTE(2) | RC_FLIP_X));
        CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 3, 4).Tile, 0);     /* the window is its own map */
        rc_MapSet(RC_LAYER_WINDOW, 31, 31, rct_Cell(9, 0));
        CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 31, 31).Tile, 9);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 31, 31).Tile, 0);
        rc_MapSet(RC_LAYER_BG, RC_MAP_SIZE, 0, rct_Cell(9, 0));     /* no such cell */
        rc_MapSet(RC_LAYER_BG, 0, RC_MAP_SIZE, rct_Cell(9, 0));
        rc_MapSet(RC_LAYER_BG, -1, 0, rct_Cell(9, 0));
        rc_MapSet(RC_LAYER_BG, 0, -1, rct_Cell(9, 0));
        rc_MapSet(2, 0, 0, rct_Cell(9, 0));                         /* no such layer */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 31, 0).Tile, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 31).Tile, 0);
        e = rc_MapGet(RC_LAYER_BG, RC_MAP_SIZE, 4);                 /* a zero entry */
        CHECK_EQ(e.Tile, 0);
        CHECK_EQ(e.Attr, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, -1).Tile, 0);
        CHECK_EQ(rc_MapGet(2, 3, 4).Tile, 0);

        GROUP("rc_MapFill");
        rc_MapFill(RC_LAYER_BG, rct_Cell(5, RC_MAP_PALETTE(1)));
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 5);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 31, 31).Tile, 5);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, 4).Attr, KEPT(RC_MAP_PALETTE(1)));
        CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 0, 0).Tile, 0);
        rc_MapFill(2, rct_Cell(6, 0));                              /* no such layer */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 5);
        CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 0, 0).Tile, 0);

        GROUP("rc_MapLoad");
        Data.Entries = Block;
        Data.Width = 3;
        Data.Height = 2;
        rc_MapFill(RC_LAYER_BG, rct_Cell(0, 0));
        rc_MapLoad(RC_LAYER_BG, 1, 1, &Data);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 1).Tile, 1);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 1).Attr, KEPT(RC_FLIP_X));
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, 1).Tile, 3);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 2).Tile, 4);             /* row by row */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, 2).Tile, 6);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 1).Tile, 0);             /* untouched around it */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 4, 1).Tile, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 3).Tile, 0);
        rc_MapFill(RC_LAYER_BG, rct_Cell(0, 0));
        rc_MapLoad(RC_LAYER_BG, 30, 31, &Data); /* only the cells inside are copied */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 30, 31).Tile, 1);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 31, 31).Tile, 2);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 31).Tile, 0);            /* nothing wraps */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 30, 0).Tile, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 0);
        rc_MapFill(RC_LAYER_BG, rct_Cell(0, 0));
        rc_MapLoad(RC_LAYER_BG, -1, -1, &Data); /* a corner off the top-left */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 5);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 0).Tile, 6);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 31, 31).Tile, 0);
        rc_MapLoad(RC_LAYER_WINDOW, 0, 0, &Data);
        CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 2, 1).Tile, 6);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 2, 1).Tile, 0);
        rc_MapLoad(2, 0, 0, &Data);                                 /* no such layer */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 5);

        GROUP("drawing the background");
        LoadTiles();
        rc_MapFill(RC_LAYER_BG, rct_Cell(0, 0));
        rc_MapFill(RC_LAYER_WINDOW, rct_Cell(0, 0));
        rc_MapSet(RC_LAYER_BG, 1, 0, rct_Cell(1, 0));
        rc_MapSet(RC_LAYER_BG, 2, 0, rct_Cell(4, 0));
        break;

    case 1:
        CHECK_COLOR(rc_DebugPixel(0, 0), C1);
        CHECK_COLOR(rc_DebugPixel(7, 7), C1);
        CHECK_COLOR(rc_DebugPixel(8, 0), C2);
        CHECK_COLOR(rc_DebugPixel(16, 0), C0);
        CHECK_COLOR(rc_DebugPixel(159, 143), C1);
        CHECK_EQ(rc_DebugPixel(-1, 0), 0);      /* off screen reads 0 */
        CHECK_EQ(rc_DebugPixel(0, RC_SCREEN_HEIGHT), 0);

        GROUP("scrolling wraps at 256");
        rc_BgScroll(8, 0);                      /* cell (1,0) at the left edge */
        break;

    case 2:
        CHECK_COLOR(rc_DebugPixel(0, 0), C2);
        CHECK_COLOR(rc_DebugPixel(8, 0), C0);
        rc_BgScroll(8 + 256, 0);
        break;

    case 3:
        CHECK_COLOR(rc_DebugPixel(0, 0), C2);
        rc_MapSet(RC_LAYER_BG, 31, 0, rct_Cell(1, 0));
        rc_BgScroll(-8, 0);                     /* 248: cell (31,0) */
        break;

    case 4:
        CHECK_COLOR(rc_DebugPixel(0, 0), C2);
        CHECK_COLOR(rc_DebugPixel(8, 0), C1);   /* then cell (0,0) */
        rc_MapSet(RC_LAYER_BG, 0, 31, rct_Cell(1, 0));
        rc_BgScroll(0, 8 * 31 - 256 * 3);       /* row 31 at the top */
        break;

    case 5:
        CHECK_COLOR(rc_DebugPixel(0, 0), C2);
        CHECK_COLOR(rc_DebugPixel(0, 8), C1);
        rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(3, 0));   /* a dot at x 7 */
        rc_BgScroll(1, 0);                      /* one pixel */
        break;

    case 6:
        CHECK_COLOR(rc_DebugPixel(6, 0), C3);
        CHECK_COLOR(rc_DebugPixel(5, 0), C0);
        CHECK_COLOR(rc_DebugPixel(7, 0), C2);   /* map x 8: cell (1,0) */
        rc_BgScroll(0, 0);

        GROUP("flipping a cell");
        rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(2, RC_FLIP_X));       /* a dot at the top-left */
        break;

    case 7:
#ifdef RC_DMG
        CHECK_COLOR(rc_DebugPixel(0, 0), C3);   /* no flips in a DMG game's map */
        CHECK_COLOR(rc_DebugPixel(7, 0), C0);
#else
        CHECK_COLOR(rc_DebugPixel(7, 0), C3);
        CHECK_COLOR(rc_DebugPixel(0, 0), C0);
#endif
        rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(2, RC_FLIP_Y));
        break;

    case 8:
#ifdef RC_DMG
        CHECK_COLOR(rc_DebugPixel(0, 0), C3);
#else
        CHECK_COLOR(rc_DebugPixel(0, 7), C3);
        CHECK_COLOR(rc_DebugPixel(0, 0), C0);
#endif
        rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(2, RC_FLIP_X | RC_FLIP_Y));
        break;

    case 9:
#ifdef RC_DMG
        CHECK_COLOR(rc_DebugPixel(0, 0), C3);
#else
        CHECK_COLOR(rc_DebugPixel(7, 7), C3);
        CHECK_COLOR(rc_DebugPixel(0, 0), C0);

        GROUP("a cell's palette and slot");
        {
            static const rc_Color Pal1[RC_BG_PALETTE_COLORS] = { C0, YELLOW, YELLOW, YELLOW };
            rc_BgPalette(1, Pal1);
        }
        rc_MapSet(RC_LAYER_BG, 1, 0, rct_Cell(0, RC_MAP_PALETTE(1)));
        rc_BgBind(1, 0, 1);                                         /* slot 1 from bank tile 1 */
        rc_MapSet(RC_LAYER_BG, 2, 0, rct_Cell(0, RC_MAP_SLOT1));
#endif
        break;

    case 10:
#ifndef RC_DMG
        CHECK_COLOR(rc_DebugPixel(8, 0), YELLOW);
        CHECK_COLOR(rc_DebugPixel(16, 0), C2);  /* slot 1's tile 0 is bank tile 1 */
#endif
        GROUP("the window");
        rc_MapFill(RC_LAYER_BG, rct_Cell(0, 0));            /* value 1 */
        rc_MapFill(RC_LAYER_WINDOW, rct_Cell(1, 0));        /* value 2 */
        break;

    case 11:
        CHECK_COLOR(rc_DebugPixel(0, 0), C1);   /* power-on: hidden */
        rc_WindowShow(true);                    /* at (0,0), the power-on place */
        break;

    case 12:
        CHECK_COLOR(rc_DebugPixel(0, 0), C2);
        CHECK_COLOR(rc_DebugPixel(159, 143), C2);
        /* From its corner to the bottom-right; opaque; it does not scroll. */
        rc_MapFill(RC_LAYER_WINDOW, rct_Cell(4, 0));        /* value 0 */
        rc_MapSet(RC_LAYER_WINDOW, 0, 0, rct_Cell(2, 0));   /* a dot at its corner */
        rc_WindowPosition(80, 72);
        rc_BgScroll(13, 21);
        break;

    case 13:
        CHECK_COLOR(rc_DebugPixel(79, 71), C1);
        CHECK_COLOR(rc_DebugPixel(80, 71), C1);
        CHECK_COLOR(rc_DebugPixel(79, 72), C1);
        CHECK_COLOR(rc_DebugPixel(80, 72), C3);
        CHECK_COLOR(rc_DebugPixel(81, 72), C0); /* value 0 still covers the background */
        CHECK_COLOR(rc_DebugPixel(159, 143), C0);
        rc_MapSet(RC_LAYER_WINDOW, 0, 0, rct_Cell(3, 0));   /* a dot at x 7 */
        rc_WindowPosition(-100, 0);             /* counts as -7 */
        break;

    case 14:
        CHECK_COLOR(rc_DebugPixel(0, 0), C3);
        CHECK_COLOR(rc_DebugPixel(1, 0), C0);
        rc_MapSet(RC_LAYER_WINDOW, 0, 0, rct_Cell(2, 0));   /* a dot at its corner */
        rc_MapSet(RC_LAYER_WINDOW, 0, 1, rct_Cell(2, 0));
        rc_WindowPosition(0, -1);               /* content shifted up one row */
        break;

    case 15:
        CHECK_COLOR(rc_DebugPixel(0, 0), C0);
        CHECK_COLOR(rc_DebugPixel(0, 7), C3);   /* row 8 of the window */
        rc_WindowPosition(RC_SCREEN_WIDTH, 0);  /* entirely off screen */
        break;

    case 16:
        CHECK_COLOR(rc_DebugPixel(159, 0), C1);
        CHECK_COLOR(rc_DebugPixel(0, 0), C1);
        rc_WindowPosition(0, RC_SCREEN_HEIGHT);
        break;

    case 17:
        CHECK_COLOR(rc_DebugPixel(0, 143), C1);
        rc_WindowPosition(0, 0);
        rc_WindowShow(false);
        break;

    case 18:
        GROUP("the whole picture");
        Wrong = 0;
        for (y = 0; y < RC_SCREEN_HEIGHT; y++)
            for (x = 0; x < RC_SCREEN_WIDTH; x++)
                if (rc_DebugPixel(x, y) != C1) Wrong++;
        CHECK_EQ(Wrong, 0);
        break;

    default:
        return false;
    }
    return true;
}
