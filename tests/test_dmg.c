/* test_dmg.c - DMG mode: the smaller machine, shades, and the color schemes.
 *
 * The Makefile builds this one with -DRC_DMG, so rc_InitHeadless() starts the
 * console as a DMG game and RC_MAX_TILES and its like are the DMG values.
 */

#include "rctest.h"

#ifndef RC_DMG
#error "test_dmg.c has to be built with -DRC_DMG"
#endif

/* Ramps to push, shade 0 first. GREENSCALE is the DMG's own screen, which the
 * library holds as the picture until a console pushes something, so these checks
 * pin those four values; the other two are ramps like any other, and are the ones
 * tools/arted.py exports as the DMG schemes a console can offer. */
static const rc_Color GREENSCALE[RC_DMG_SHADES] = {
    RC_RGB(19, 23, 1), RC_RGB(17, 21, 1), RC_RGB(6, 12, 6), RC_RGB(1, 7, 1) };
static const rc_Color GREYSCALE[RC_DMG_SHADES] = { 0x7FFF, 0x5294, 0x294A, 0x0000 };
static const rc_Color INVERTED[RC_DMG_SHADES]  = { 0x0000, 0x4200, 0x037F, 0x7FFF };

/* Rows 0, 1 and 2 hold pixel values 1, 2 and 3, so one sprite shows all three. */
static void StripeTile(uint8_t Out[RC_TILE_BYTES])
{
    memset(Out, 0, RC_TILE_BYTES);
    Out[0] = 0xFF;                                  /* row 0: value 1 */
    Out[3] = 0xFF;                                  /* row 1: value 2 */
    Out[4] = Out[5] = 0xFF;                         /* row 2: value 3 */
}

int main(void)
{
    rc_Usage u;
    rc_MapEntry Entry;
    rc_Color Ramp[RC_DMG_SHADES];
    uint8_t Tile[RC_TILE_BYTES], Four[4 * RC_TILE_BYTES];
    const int Two[1] = { 2 };
    const int Five[1] = { 5 };
    const int Bank300[1] = { 300 };
    const int Big[2] = { RC_MAX_TILES - 24, 100 };
    const int Oversize[1] = { 1000 };
    const int Whole[1] = { RC_MAX_TILES };
    int i;

    rc_InitHeadless();

    GROUP("the mode and its limits");
    CHECK(rc_Dmg());
    CHECK_EQ(RC_MAX_TILES, 384);
    CHECK_EQ(RC_MAX_BANKS, 384);
    CHECK_EQ(RC_BIND_SLOTS, 1);
    CHECK_EQ(RC_BG_PALETTES, 1);
    CHECK_EQ(RC_SPRITE_PALETTES, 2);
    CHECK_EQ(RC_MAX_BG_TILES, 256);
    CHECK_EQ(RC_MAX_SPRITE_TILES, 256);
    CHECK_EQ(RC_MAX_SCREEN_COLORS, 10);
    /* 6 KB of tile data and two maps of tile indexes alone: one VRAM bank. */
    CHECK_EQ(RC_MAX_TILES * RC_TILE_BYTES + 2 * RC_MAP_SIZE * RC_MAP_SIZE, 8 * 1024);
    /* What the two kinds of game share. */
    CHECK_EQ(RC_SLOT_TILES, 256);
    CHECK_EQ(RC_MAX_SPRITES, 40);
    CHECK_EQ(RC_MAX_SPRITES_PER_LINE, 10);
    CHECK_EQ(RC_BG_PALETTE_COLORS, 4);
    CHECK_EQ(RC_SPRITE_PALETTE_COLORS, 3);
    /* Handed no colors, a DMG game is the DMG's own screen, and the power-on
     * picture is already its shade 0. */
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);

    GROUP("384 tiles, and no more");
    CHECK_EQ(rc_BanksSetup(Big, 2), 2);
    CHECK_EQ(rc_BankSize(0), RC_MAX_TILES - 24);
    CHECK_EQ(rc_BankSize(1), 24);                   /* cut to the tiles that were left */
    USAGE(u);
    CHECK_EQ(u.TilesReserved, RC_MAX_TILES);
    CHECK_EQ(rc_BanksSetup(Oversize, 1), 1);
    CHECK_EQ(rc_BankSize(0), RC_MAX_TILES);         /* one bank fills it at most */
    CHECK_EQ(rc_BanksSetup(Whole, 1), 1);
    rct_SolidTile(Tile, 3);
    rc_BankLoad(0, RC_MAX_TILES - 1, Tile, 1); /* the last tile that exists */
    USAGE(u);
    CHECK_EQ(u.TilesLoaded, 1);
    rc_BankLoad(0, RC_MAX_TILES, Tile, 1);          /* and one past it */
    USAGE(u);
    CHECK_EQ(u.TilesLoaded, 1);

    GROUP("one slot per group");
    CHECK_EQ(rc_BanksSetup(Bank300, 1), 1);
    rc_BgBind(0, 0, 0);
    USAGE(u);
    CHECK_EQ(u.BgTilesBound, RC_SLOT_TILES);        /* 256 of the bank's 300 */
    rc_BgBind(1, 0, 100);                           /* slot 1 is the bank it can't see */
    USAGE(u);
    CHECK_EQ(u.BgTilesBound, RC_SLOT_TILES);        /* so nothing was added */
    rc_SpriteBind(1, 0, 0);
    USAGE(u);
    CHECK_EQ(u.SpriteTilesBound, 0);
    rc_SpriteBind(0, 0, 44);
    USAGE(u);
    CHECK_EQ(u.SpriteTilesBound, RC_SLOT_TILES);

    GROUP("a map cell is the tile index alone");
    Entry.Tile = 9;
    Entry.Attr = (uint8_t)(RC_MAP_PALETTE(3) | RC_MAP_SLOT1 | RC_FLIP_X | RC_FLIP_Y | RC_MAP_PRIORITY);
    rc_MapSet(RC_LAYER_BG, 3, 4, Entry);
    CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, 4).Tile, 9);
    CHECK_EQ(rc_MapGet(RC_LAYER_BG, 3, 4).Attr, 0);
    rc_MapFill(RC_LAYER_WINDOW, Entry);
    CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 0, 0).Tile, 9);
    CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 0, 0).Attr, 0);
    CHECK_EQ(rc_MapGet(RC_LAYER_WINDOW, 31, 31).Attr, 0);
    {
        static const rc_MapEntry Cells[2] = { { 5, RC_FLIP_X }, { 6, RC_MAP_PRIORITY } };
        rc_MapData Md;
        Md.Entries = Cells;
        Md.Width = 2;
        Md.Height = 1;
        rc_MapLoad(RC_LAYER_BG, 0, 0, &Md);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Tile, 5);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 0, 0).Attr, 0);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 0).Tile, 6);
        CHECK_EQ(rc_MapGet(RC_LAYER_BG, 1, 0).Attr, 0);
    }

    GROUP("so the background has no flips and no priority");
    CHECK_EQ(rc_BanksSetup(Two, 1), 1);
    rct_DotTile(Tile, 0, 0, 3);                     /* one pixel of value 3 at the top left */
    rc_BankLoad(0, 0, Tile, 1);
    rc_BgBind(0, 0, 0);
    Entry.Tile = 0;
    Entry.Attr = RC_FLIP_X;
    rc_MapFill(RC_LAYER_BG, Entry);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);        /* the dot stayed where it was */
    CHECK_COLOR(PIXEL(7, 0), GREENSCALE[0]);        /* and was not mirrored to x 7 */
    Entry.Attr = RC_FLIP_Y;
    rc_MapFill(RC_LAYER_BG, Entry);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);
    CHECK_COLOR(PIXEL(0, 7), GREENSCALE[0]);

    GROUP("a sprite keeps its flips and one palette bit");
    CHECK_EQ(rc_BanksSetup(Two, 1), 1);
    rct_DotTile(Tile, 0, 0, 1);
    rc_BankLoad(0, 0, Tile, 1);
    rc_BgBind(0, 0, 0);
    rc_SpriteBind(0, 0, 0);
    Entry.Tile = 1;                                 /* tile 1 exists but is blank */
    Entry.Attr = 0;
    rc_MapFill(RC_LAYER_BG, Entry);
    rc_DmgSpriteShades(0, 1, 1, 1);                 /* OBP0: every value shade 1 */
    rc_DmgSpriteShades(1, 3, 3, 3);                 /* OBP1: every value shade 3 */
    rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[1]);
    rc_SpriteAttr(0, (uint8_t)(RC_SPRITE_PALETTE(5) | RC_SPRITE_SLOT1));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);        /* palette 5 keeps its low bit: OBP1 */
    rc_SpriteAttr(0, (uint8_t)(RC_SPRITE_PALETTE(2)));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[1]);        /* and palette 2 becomes OBP0 */
    rc_SpriteAttr(0, RC_FLIP_X);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);        /* the dot moved off x 0 */
    CHECK_COLOR(PIXEL(7, 0), GREENSCALE[1]);        /* over to x 7 */

    GROUP("shades, not colors");
    CHECK_EQ(rc_BanksSetup(Two, 1), 1);
    rct_SolidTile(Tile, 2);
    rc_BankLoad(0, 0, Tile, 1);
    rc_BgBind(0, 0, 0);
    rc_SpritesHideAll();
    Entry.Tile = 0;
    Entry.Attr = 0;
    rc_MapFill(RC_LAYER_BG, Entry);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[2]);        /* the plain ramp is the power-on one */
    rc_DmgBgShades(3, 3, 3, 3);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);
    rc_DmgBgShades(0, 0, 0, 0);                     /* how a DMG game fades to nothing */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);
    rc_DmgBgShades(0, 9, -5, 2);                    /* selectors are clamped to 0..3 */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);        /* value 2 takes selector 2, now 0 */
    rct_SolidTile(Tile, 1);
    rc_BankLoad(0, 0, Tile, 1);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);        /* value 1 takes selector 1, now 3 */
    rc_DmgBgShades(0, 1, 2, 3);

    GROUP("the color calls do nothing");
    {
        static const rc_Color Red[RC_BG_PALETTE_COLORS] = {
            RC_RGB(31, 0, 0), RC_RGB(31, 0, 0), RC_RGB(31, 0, 0), RC_RGB(31, 0, 0) };
        static const rc_Color Red3[RC_SPRITE_PALETTE_COLORS] = {
            RC_RGB(31, 0, 0), RC_RGB(31, 0, 0), RC_RGB(31, 0, 0) };
        rc_PaletteData Data;

        rc_SpriteBind(0, 0, 0);
        rc_DmgSpriteShades(0, 2, 2, 2);
        rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));   /* tile 0: value 1 */
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), GREENSCALE[2]);    /* the sprite */
        CHECK_COLOR(PIXEL(8, 0), GREENSCALE[1]);    /* the background beside it */

        Data.Bg = Red;
        Data.Sprite = Red3;
        Data.BgCount = RC_BG_PALETTES;
        Data.SpriteCount = RC_SPRITE_PALETTES;
        rc_BgPalette(0, Red);
        rc_SpritePalette(0, Red3);
        rc_PaletteLoad(&Data);
        rc_Step();
        CHECK_COLOR(PIXEL(0, 0), GREENSCALE[2]);    /* both are still the scheme's */
        CHECK_COLOR(PIXEL(8, 0), GREENSCALE[1]);
        rc_SpritesHideAll();
    }

    GROUP("the colors a shade stands for");
    CHECK_EQ(rc_BanksSetup(Two, 1), 1);
    rct_SolidTile(Tile, 1);
    rc_BankLoad(0, 0, Tile, 1);
    rc_BgBind(0, 0, 0);
    Entry.Tile = 0;
    Entry.Attr = 0;
    rc_MapFill(RC_LAYER_BG, Entry);
    rc_DmgBgShades(0, 1, 2, 3);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[1]);        /* value 1, selector 1, no ramp pushed */
    rc_DmgBgColors(GREYSCALE);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREYSCALE[1]);         /* the same shade, new colors */
    rc_DmgBgShades(2, 2, 2, 2);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREYSCALE[2]);         /* and the selectors still move */
    rc_DmgBgColors(NULL);                           /* no ramp */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREYSCALE[2]);         /* so nothing changed */
    rc_DmgSpriteColors(-1, INVERTED);               /* no such sprite palette */
    rc_DmgSpriteColors(RC_DMG_SPRITE_PALETTES, INVERTED);
    rc_DmgBgShades(0, 1, 2, 3);

    GROUP("a ramp for each palette");
    rc_SpriteBind(0, 0, 0);
    rc_DmgBgColors(GREENSCALE);
    rc_DmgSpriteColors(0, GREYSCALE);
    rc_DmgSpriteColors(1, INVERTED);
    rc_DmgSpriteShades(0, 1, 2, 3);
    rc_DmgSpriteShades(1, 1, 2, 3);
    rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
    rc_SpriteSet(1, 8, 0, 0, RC_SPRITE_PALETTE(1));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREYSCALE[1]);         /* sprite 0, from OBP0's ramp */
    CHECK_COLOR(PIXEL(8, 0), INVERTED[1]);          /* sprite 1, from OBP1's */
    CHECK_COLOR(PIXEL(16, 0), GREENSCALE[1]);       /* and the background's */
    rc_SpritesHideAll();

    GROUP("a reset keeps the colors, not the selectors");
    rc_DmgBgColors(INVERTED);
    rc_DmgBgShades(3, 3, 3, 3);
    rc_InitHeadless();
    CHECK(rc_Dmg());
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), INVERTED[0]);          /* the colors are the player's: kept */
    rc_DmgBgColors(GREENSCALE);                     /* and the selectors are back to 0..3 */
    rc_DmgSpriteColors(0, GREENSCALE);
    rc_DmgSpriteColors(1, GREENSCALE);

    GROUP("10 colors on screen");
    CHECK_EQ(rc_BanksSetup(Five, 1), 1);
    for (i = 0; i < 4; i++) rct_SolidTile(Four + i * RC_TILE_BYTES, i);
    rc_BankLoad(0, 0, Four, 4);                     /* tiles 0..3: values 0..3 */
    StripeTile(Tile);
    rc_BankLoad(0, 4, Tile, 1);                     /* tile 4: values 1, 2 and 3 */
    rc_BgBind(0, 0, 0);
    rc_SpriteBind(0, 0, 0);
    Entry.Tile = 0;                                 /* value 0 over most of it */
    Entry.Attr = 0;
    rc_MapFill(RC_LAYER_BG, Entry);
    for (i = 1; i < 4; i++) {                       /* then one cell of each value */
        Entry.Tile = (uint8_t)i;
        rc_MapSet(RC_LAYER_BG, i, 0, Entry);
    }
    rc_DmgBgShades(0, 1, 2, 3);
    rc_DmgSpriteShades(0, 1, 2, 3);
    rc_DmgSpriteShades(1, 3, 2, 1);
    rc_SpriteSet(0, 16, 0, 4, RC_SPRITE_PALETTE(0));
    rc_SpriteSet(1, 24, 0, 4, RC_SPRITE_PALETTE(1));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);        /* background, value 0 */
    CHECK_COLOR(PIXEL(8, 0), GREENSCALE[1]);        /* background, value 1 */
    CHECK_COLOR(PIXEL(16, 0), GREENSCALE[1]);       /* OBP0, value 1 */
    CHECK_COLOR(PIXEL(24, 0), GREENSCALE[3]);       /* OBP1, value 1 */
    CHECK_COLOR(PIXEL(16, 3), GREENSCALE[2]);       /* the sprite is clear here */
    USAGE(u);
    CHECK_EQ(u.PaletteColorsShown, 10);             /* 4 background + 3 + 3 */
    CHECK_EQ(u.PaletteColorsShown, RC_MAX_SCREEN_COLORS);

    return rct_Report("dmg");
}
