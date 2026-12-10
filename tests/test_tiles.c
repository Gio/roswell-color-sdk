/* test_tiles.c - bank layout, tile loading, slot binding and palettes. */

#include "rctest.h"

int main(void)
{
    rc_Usage u;
    rc_MapEntry Entry;
    uint8_t Tile[RC_TILE_BYTES], Four[4 * RC_TILE_BYTES];
    const int Sizes2[2] = { 4, 8 };
    const int Big[2] = { RC_MAX_TILES - 24, 100 };
    const int Oversize[1] = { RC_MAX_TILES + 100 };
    const int WholePool[3] = { RC_MAX_TILES, 8, 8 };
    const int Negative[2] = { -5, 3 };
    const int OneBank[1] = { 300 };
    static const rc_Color Bg[RC_BG_PALETTE_COLORS] = {
        0xFFFF, RC_RGB(31, 0, 0), RC_RGB(0, 31, 0), RC_RGB(0, 0, 31) };
    int i;

    rc_InitHeadless();

    GROUP("bank layout");
    CHECK_EQ(rc_BanksSetup(Sizes2, 2), 2);
    CHECK_EQ(rc_BankCount(), 2);
    CHECK_EQ(rc_BankSize(0), 4);
    CHECK_EQ(rc_BankSize(1), 8);
    CHECK_EQ(rc_BankSize(-1), 0);
    CHECK_EQ(rc_BankSize(2), 0);
    USAGE(u);
    CHECK_EQ(u.Banks, 2);
    CHECK_EQ(u.TilesReserved, 12);

    CHECK_EQ(rc_BanksSetup(NULL, 4), 0);
    CHECK_EQ(rc_BankCount(), 0);
    CHECK_EQ(rc_BanksSetup(Sizes2, 0), 0);
    CHECK_EQ(rc_BanksSetup(Sizes2, -1), 0);

    CHECK_EQ(rc_BanksSetup(Negative, 2), 2);
    CHECK_EQ(rc_BankSize(0), 0);            /* a negative size counts as 0 */
    CHECK_EQ(rc_BankSize(1), 3);

    GROUP("the tile pool");
    CHECK_EQ(rc_BanksSetup(Big, 2), 2);
    CHECK_EQ(rc_BankSize(0), RC_MAX_TILES - 24);
    CHECK_EQ(rc_BankSize(1), 24);           /* cut to the tiles that were left */
    USAGE(u);
    CHECK_EQ(u.TilesReserved, RC_MAX_TILES);
    CHECK_EQ(rc_BanksSetup(Oversize, 1), 1);
    CHECK_EQ(rc_BankSize(0), RC_MAX_TILES);     /* one bank fills it at most */
    CHECK_EQ(rc_BanksSetup(WholePool, 3), 3);
    CHECK_EQ(rc_BankSize(0), RC_MAX_TILES);
    CHECK_EQ(rc_BankSize(1), 0);            /* and later banks get nothing */
    CHECK_EQ(rc_BankSize(2), 0);

    GROUP("loading tiles");
    CHECK_EQ(rc_BanksSetup(Sizes2, 2), 2);
    rct_SolidTile(Tile, 3);
    rc_BankLoad(0, 0, Tile, 1);
    USAGE(u);
    CHECK_EQ(u.TilesLoaded, 1);
    for (i = 0; i < 4; i++) rct_SolidTile(Four + i * RC_TILE_BYTES, 1);
    rc_BankLoad(0, 2, Four, 4);             /* only the 2 that fit are copied */
    USAGE(u);
    CHECK_EQ(u.TilesLoaded, 3);
    rc_BankLoad(0, 9, Four, 1);             /* first tile past the end */
    rc_BankLoad(0, -1, Four, 1);
    rc_BankLoad(5, 0, Four, 1);             /* no such bank */
    rc_BankLoad(0, 0, Four, 0);             /* no tiles */
    rc_BankLoad(0, 0, Four, -3);
    USAGE(u);
    CHECK_EQ(u.TilesLoaded, 3);
    rc_BankLoad(1, 0, Four, 4);             /* the other bank is independent */
    USAGE(u);
    CHECK_EQ(u.TilesLoaded, 7);
    rc_BankClear(0);
    USAGE(u);
    CHECK_EQ(u.TilesLoaded, 4);
    rc_BankClear(1);
    USAGE(u);
    CHECK_EQ(u.TilesLoaded, 0);

    GROUP("binding slots");
    CHECK_EQ(rc_BanksSetup(OneBank, 1), 1);
    rc_BgBind(0, 0, 0);
    USAGE(u);
    CHECK_EQ(u.BgTilesBound, RC_SLOT_TILES);        /* 256 of the bank's 300 */
    rc_BgBind(1, 0, 100);
    USAGE(u);
    CHECK_EQ(u.BgTilesBound, 300);                  /* 0..255 and 100..299 */
    rc_BgBind(1, RC_NO_BANK, 0);
    USAGE(u);
    CHECK_EQ(u.BgTilesBound, RC_SLOT_TILES);
    rc_BgBind(0, 0, 300);                           /* past the end: unbound */
    USAGE(u);
    CHECK_EQ(u.BgTilesBound, 0);
    rc_BgBind(0, 0, -1);
    rc_BgBind(RC_BIND_SLOTS, 0, 0);                 /* no such slot */
    rc_BgBind(0, 9, 0);                             /* no such bank */
    USAGE(u);
    CHECK_EQ(u.BgTilesBound, 0);

    rc_SpriteBind(0, 0, 44);
    USAGE(u);
    CHECK_EQ(u.SpriteTilesBound, RC_SLOT_TILES);    /* 44..299 */
    CHECK_EQ(u.BgTilesBound, 0);                    /* the two groups are apart */
    CHECK_EQ(rc_BanksSetup(OneBank, 1), 1);         /* a new layout unbinds all */
    USAGE(u);
    CHECK_EQ(u.SpriteTilesBound, 0);
    CHECK_EQ(u.BgTilesBound, 0);

    GROUP("a palette colors the pixel values");
    {
        const int Two[1] = { 2 };
        CHECK_EQ(rc_BanksSetup(Two, 1), 1);
        rct_SolidTile(Tile, 1);
        rc_BankLoad(0, 0, Tile, 1);         /* tile 0: every pixel value 1 */
        rc_BgBind(0, 0, 0);
        rc_BgPalette(0, Bg);
        Entry.Tile = 0;
        Entry.Attr = RC_MAP_PALETTE(0);
        rc_MapFill(RC_LAYER_BG, Entry);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(31, 0, 0));

        /* Tile 1 exists but was never loaded, so it draws as value 0. */
        Entry.Tile = 1;
        rc_MapSet(RC_LAYER_BG, 0, 0, Entry);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), 0x7FFF);   /* bit 15 of the color was dropped */

        /* A tile index past the end of the bank also draws as value 0. */
        Entry.Tile = 200;
        rc_MapSet(RC_LAYER_BG, 0, 0, Entry);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), 0x7FFF);

        /* An unbound slot draws as value 0 too. */
        Entry.Tile = 0;
        Entry.Attr = RC_MAP_PALETTE(0) | RC_MAP_SLOT1;
        rc_MapSet(RC_LAYER_BG, 0, 0, Entry);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), 0x7FFF);

        rc_BgPalette(RC_BG_PALETTES, Bg);   /* out of range: ignored */
        rc_BgPalette(-1, Bg);
        rc_Step();
        CHECK_COLOR(PIXEL(8, 0), RC_RGB(31, 0, 0));
    }

    GROUP("rc_PaletteLoad");
    {
        rc_Color Bgs[RC_BG_PALETTES * RC_BG_PALETTE_COLORS];
        rc_Color Sprs[RC_SPRITE_PALETTES * RC_SPRITE_PALETTE_COLORS];
        rc_PaletteData Data;

        for (i = 0; i < RC_BG_PALETTES * RC_BG_PALETTE_COLORS; i++) Bgs[i] = (rc_Color)RC_RGB(i, 0, 0);
        for (i = 0; i < RC_SPRITE_PALETTES * RC_SPRITE_PALETTE_COLORS; i++) Sprs[i] = (rc_Color)RC_RGB(0, i, 0);

        Data.Bg = Bgs;
        Data.Sprite = Sprs;
        Data.BgCount = RC_BG_PALETTES;
        Data.SpriteCount = RC_SPRITE_PALETTES;
        rc_PaletteLoad(&Data);

        Entry.Tile = 0;                     /* value 1 everywhere */
        Entry.Attr = RC_MAP_PALETTE(7);
        rc_MapFill(RC_LAYER_BG, Entry);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(7 * RC_BG_PALETTE_COLORS + 1, 0, 0));

        /* A count over the limit loads the 8 that exist and reads no further. */
        Data.BgCount = 99;
        Data.SpriteCount = 99;
        rc_PaletteLoad(&Data);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(7 * RC_BG_PALETTE_COLORS + 1, 0, 0));

        /* A NULL side is skipped, the other still loads. */
        for (i = 0; i < RC_BG_PALETTES * RC_BG_PALETTE_COLORS; i++) Bgs[i] = (rc_Color)RC_RGB(0, 0, 1);
        Data.Bg = NULL;
        rc_PaletteLoad(&Data);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(7 * RC_BG_PALETTE_COLORS + 1, 0, 0));
        Data.Bg = Bgs;
        rc_PaletteLoad(&Data);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(0, 0, 1));
    }

    return rct_Report("tiles");
}
