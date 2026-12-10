/* test_map.c - the background and window maps, scrolling, flips and the window. */

#include "rctest.h"

#define C_VALUE0  RC_RGB(1, 1, 1)
#define C_VALUE1  RC_RGB(31, 0, 0)
#define C_VALUE2  RC_RGB(0, 31, 0)
#define C_VALUE3  RC_RGB(0, 0, 31)
#define C_PAL1    RC_RGB(15, 15, 0)

/* tile 0: value 1 everywhere   tile 1: value 2 everywhere
 * tile 2: one value-3 pixel at its top-left
 * tile 3: one value-3 pixel at its top-right
 * tile 4: never loaded, so it draws as value 0 */
static void LoadTiles(void)
{
    uint8_t Tiles[4 * RC_TILE_BYTES];
    const int Sizes[1] = { 8 };

    rc_BanksSetup(Sizes, 1);
    rct_SolidTile(Tiles + 0 * RC_TILE_BYTES, 1);
    rct_SolidTile(Tiles + 1 * RC_TILE_BYTES, 2);
    rct_DotTile(Tiles + 2 * RC_TILE_BYTES, 0, 0, 3);
    rct_DotTile(Tiles + 3 * RC_TILE_BYTES, 7, 0, 3);
    rc_BankLoad(0, 0, Tiles, 4);
    rc_BgBind(0, 0, 0);
}

static rc_MapEntry Cell(int Tile, int Attr)
{
    rc_MapEntry e;
    e.Tile = (uint8_t)Tile;
    e.Attr = (uint8_t)Attr;
    return e;
}

int main(void)
{
    static const rc_Color Pal0[RC_BG_PALETTE_COLORS] = { C_VALUE0, C_VALUE1, C_VALUE2, C_VALUE3 };
    static const rc_Color Pal1[RC_BG_PALETTE_COLORS] = { C_PAL1, C_PAL1, C_PAL1, C_PAL1 };
    rc_MapEntry e;
    int x, y;

    rc_InitHeadless();
    LoadTiles();
    rc_BgPalette(0, Pal0);
    rc_BgPalette(1, Pal1);

    GROUP("reading and writing cells");
    rc_MapSet(RC_LAYER_BG, 3, 4, Cell(7, RC_MAP_PALETTE(2) | RC_FLIP_X));
    e = rc_MapGet(RC_LAYER_BG, 3, 4);
    CHECK_EQ(e.Tile, 7);
    CHECK_EQ(e.Attr, RC_MAP_PALETTE(2) | RC_FLIP_X);
    /* The window layer is a separate map. */
    e = rc_MapGet(RC_LAYER_WINDOW, 3, 4);
    CHECK_EQ(e.Tile, 0);
    CHECK_EQ(e.Attr, 0);

    /* Out of range: the write does nothing and the read is a zero entry. */
    rc_MapSet(RC_LAYER_BG, RC_MAP_SIZE, 0, Cell(9, 0));
    rc_MapSet(RC_LAYER_BG, -1, 0, Cell(9, 0));
    rc_MapSet(RC_LAYER_BG, 0, -1, Cell(9, 0));
    rc_MapSet(9, 0, 0, Cell(9, 0));
    e = rc_MapGet(RC_LAYER_BG, RC_MAP_SIZE, 0);
    CHECK_EQ(e.Tile, 0);
    e = rc_MapGet(9, 0, 0);
    CHECK_EQ(e.Tile, 0);
    e = rc_MapGet(RC_LAYER_BG, 0, 0);
    CHECK_EQ(e.Tile, 0);

    GROUP("rc_MapFill");
    rc_MapFill(RC_LAYER_BG, Cell(1, RC_MAP_PALETTE(1)));
    CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 1);
    CHECK_EQ(rc_MapGet(RC_LAYER_BG, 31, 31).Tile, 1);
    CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, 4).Attr, RC_MAP_PALETTE(1));
    CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 0, 0).Tile, 0);
    rc_MapFill(9, Cell(5, 0));                  /* no such layer */
    CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 1);
    rc_MapFill(RC_LAYER_BG, Cell(0, 0));

    GROUP("rc_MapLoad");
    {
        static const rc_MapEntry Block[6] = {
            { 1, 0 }, { 2, 0 }, { 3, 0 },
            { 4, 0 }, { 5, 0 }, { 6, 0 } };
        rc_MapData Data;
        Data.Entries = Block;
        Data.Width = 3;
        Data.Height = 2;

        rc_MapLoad(RC_LAYER_BG, 1, 1, &Data);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 1).Tile, 1);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, 1).Tile, 3);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 2).Tile, 4);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, 2).Tile, 6);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 1).Tile, 0);     /* untouched */
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 4, 1).Tile, 0);

        /* Cells past the edge are not copied, and nothing wraps around. */
        rc_MapFill(RC_LAYER_BG, Cell(0, 0));
        rc_MapLoad(RC_LAYER_BG, 30, 31, &Data);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 30, 31).Tile, 1);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 31, 31).Tile, 2);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 31).Tile, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 0);

        /* A negative corner clips the same way. */
        rc_MapFill(RC_LAYER_BG, Cell(0, 0));
        rc_MapLoad(RC_LAYER_BG, -1, -1, &Data);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 5);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 0).Tile, 6);

        rc_MapLoad(9, 0, 0, &Data);             /* no such layer */
        rc_MapLoad(RC_LAYER_BG, 0, 0, NULL);
        Data.Entries = NULL;
        rc_MapLoad(RC_LAYER_BG, 0, 0, &Data);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 5);
    }

    GROUP("drawing the background");
    rc_MapFill(RC_LAYER_BG, Cell(0, RC_MAP_PALETTE(0)));
    rc_MapSet(RC_LAYER_BG, 1, 0, Cell(1, RC_MAP_PALETTE(0)));
    rc_MapSet(RC_LAYER_BG, 2, 0, Cell(4, RC_MAP_PALETTE(0)));   /* unloaded tile */
    rc_MapSet(RC_LAYER_BG, 3, 0, Cell(0, RC_MAP_PALETTE(1)));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE1);
    CHECK_COLOR(PIXEL(7, 7), C_VALUE1);
    CHECK_COLOR(PIXEL(8, 0), C_VALUE2);
    CHECK_COLOR(PIXEL(16, 0), C_VALUE0);
    CHECK_COLOR(PIXEL(24, 0), C_PAL1);

    GROUP("scrolling wraps at 256");
    rc_BgScroll(8, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);         /* cell (1,0) moved to the left */
    rc_BgScroll(8 + 256, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    rc_BgScroll(8 - 256, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    rc_MapSet(RC_LAYER_BG, 31, 0, Cell(1, RC_MAP_PALETTE(0)));
    rc_BgScroll(-8, 0);                         /* wraps around to 248 */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    rc_MapSet(RC_LAYER_BG, 0, 1, Cell(1, RC_MAP_PALETTE(0)));
    rc_BgScroll(0, 8);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    rc_BgScroll(0, 0);

    GROUP("flipping a tile");
    rc_MapFill(RC_LAYER_BG, Cell(4, RC_MAP_PALETTE(0)));        /* value 0 field */
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(2, RC_MAP_PALETTE(0)));   /* dot top-left */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE3);
    CHECK_COLOR(PIXEL(7, 0), C_VALUE0);
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(2, RC_MAP_PALETTE(0) | RC_FLIP_X));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);
    CHECK_COLOR(PIXEL(7, 0), C_VALUE3);
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(2, RC_MAP_PALETTE(0) | RC_FLIP_Y));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 7), C_VALUE3);
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(2, RC_MAP_PALETTE(0) | RC_FLIP_X | RC_FLIP_Y));
    rc_Step();
    CHECK_COLOR(PIXEL(7, 7), C_VALUE3);
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);

    GROUP("the second slot");
    rc_BgBind(1, 0, 1);                         /* slot 1 starts at bank tile 1 */
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(0, RC_MAP_PALETTE(0) | RC_MAP_SLOT1));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);         /* slot 1 tile 0 is bank tile 1 */
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(0, RC_MAP_PALETTE(0)));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE1);

    GROUP("the window");
    rc_MapFill(RC_LAYER_BG, Cell(0, RC_MAP_PALETTE(0)));        /* red field */
    rc_MapFill(RC_LAYER_WINDOW, Cell(1, RC_MAP_PALETTE(0)));    /* green field */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE1);         /* the window starts hidden */

    rc_WindowShow(true);
    rc_WindowPosition(0, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    CHECK_COLOR(PIXEL(RC_SCREEN_WIDTH - 1, RC_SCREEN_HEIGHT - 1), C_VALUE2);

    /* From its corner to the bottom-right only. */
    rc_WindowPosition(80, 72);
    rc_Step();
    CHECK_COLOR(PIXEL(79, 71), C_VALUE1);
    CHECK_COLOR(PIXEL(80, 71), C_VALUE1);
    CHECK_COLOR(PIXEL(79, 72), C_VALUE1);
    CHECK_COLOR(PIXEL(80, 72), C_VALUE2);

    /* The window is opaque: even its value-0 pixels cover the background. */
    rc_MapFill(RC_LAYER_WINDOW, Cell(4, RC_MAP_PALETTE(0)));
    rc_WindowPosition(0, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);

    /* An x below -7 counts as -7. */
    rc_MapFill(RC_LAYER_WINDOW, Cell(3, RC_MAP_PALETTE(0)));    /* dot at top-right */
    rc_WindowPosition(-7, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE3);
    rc_WindowPosition(-100, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE3);

    /* A negative y shifts the window content up. */
    rc_MapFill(RC_LAYER_WINDOW, Cell(4, RC_MAP_PALETTE(0)));
    rc_MapSet(RC_LAYER_WINDOW, 0, 0, Cell(2, RC_MAP_PALETTE(0)));   /* dot at (0,0) */
    rc_WindowPosition(0, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE3);
    rc_WindowPosition(0, -1);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);         /* row 1 of the window tile */

    /* Entirely off screen. */
    rc_WindowPosition(RC_SCREEN_WIDTH, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(RC_SCREEN_WIDTH - 1, 0), C_VALUE1);
    rc_WindowPosition(0, RC_SCREEN_HEIGHT);
    rc_Step();
    CHECK_COLOR(PIXEL(0, RC_SCREEN_HEIGHT - 1), C_VALUE1);

    rc_WindowShow(false);
    rc_WindowPosition(0, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE1);

    GROUP("the whole screen is composed");
    rc_MapFill(RC_LAYER_BG, Cell(0, RC_MAP_PALETTE(0)));
    rc_Step();
    {
        int Wrong = 0;
        for (y = 0; y < RC_SCREEN_HEIGHT; y++)
            for (x = 0; x < RC_SCREEN_WIDTH; x++)
                if (PIXEL(x, y) != C_VALUE1) Wrong++;
        CHECK_EQ(Wrong, 0);
    }

    return rct_Report("map");
}
