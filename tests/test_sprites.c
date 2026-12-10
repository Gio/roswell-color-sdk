/* test_sprites.c - the sprite table, the 10-per-line limit, priority and 8x16. */

#include "rctest.h"

#define C_BG0     RC_RGB(1, 1, 1)       /* background pixel value 0 */
#define C_BG1     RC_RGB(10, 10, 10)    /* background pixel value 1 */
#define C_RED     RC_RGB(31, 0, 0)      /* sprite pixel value 1, palette 0 */
#define C_GREEN   RC_RGB(0, 31, 0)      /* sprite pixel value 2, palette 0 */
#define C_BLUE    RC_RGB(0, 0, 31)      /* sprite pixel value 3, palette 0 */
#define C_YELLOW  RC_RGB(31, 31, 0)     /* every value of palette 1 */

/* tile 0: value 1   tile 1: value 2   tile 2: value 3   tile 3: value 1
 * tile 4: a value-1 dot at (0,0)   tile 5: a value-2 dot at (5,0)
 * tile 6: a value-3 dot at (0,5)   tiles 7..9: never loaded, so transparent */
static void LoadTiles(void)
{
    uint8_t Tiles[7 * RC_TILE_BYTES];
    const int Sizes[1] = { 10 };

    rc_BanksSetup(Sizes, 1);
    rct_SolidTile(Tiles + 0 * RC_TILE_BYTES, 1);
    rct_SolidTile(Tiles + 1 * RC_TILE_BYTES, 2);
    rct_SolidTile(Tiles + 2 * RC_TILE_BYTES, 3);
    rct_SolidTile(Tiles + 3 * RC_TILE_BYTES, 1);
    rct_DotTile(Tiles + 4 * RC_TILE_BYTES, 0, 0, 1);
    rct_DotTile(Tiles + 5 * RC_TILE_BYTES, 5, 0, 2);
    rct_DotTile(Tiles + 6 * RC_TILE_BYTES, 0, 5, 3);
    rc_BankLoad(0, 0, Tiles, 7);
    rc_BgBind(0, 0, 0);
    rc_SpriteBind(0, 0, 0);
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
    static const rc_Color BgPal[RC_BG_PALETTE_COLORS] = {
        C_BG0, C_BG1, RC_RGB(20, 20, 20), RC_RGB(30, 30, 30) };
    static const rc_Color SprPal0[RC_SPRITE_PALETTE_COLORS] = { C_RED, C_GREEN, C_BLUE };
    static const rc_Color SprPal1[RC_SPRITE_PALETTE_COLORS] = { C_YELLOW, C_YELLOW, C_YELLOW };
    rc_Usage u;
    rc_LineInfo Li;
    int List[RC_MAX_SPRITES], n, i;

    rc_InitHeadless();
    LoadTiles();
    rc_BgPalette(0, BgPal);
    rc_SpritePalette(0, SprPal0);
    rc_SpritePalette(1, SprPal1);
    rc_MapFill(RC_LAYER_BG, Cell(7, RC_MAP_PALETTE(0)));    /* a value-0 field */

    GROUP("setting and hiding a sprite");
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.SpritesVisible, 0);
    CHECK_EQ(u.BusiestLine, -1);
    CHECK_EQ(u.BusiestLineSprites, 0);

    rc_SpriteSet(0, 16, 24, 0, RC_SPRITE_PALETTE(0));
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.SpritesVisible, 1);
    CHECK_COLOR(PIXEL(16, 24), C_RED);
    CHECK_COLOR(PIXEL(23, 31), C_RED);
    CHECK_COLOR(PIXEL(24, 24), C_BG0);
    CHECK_COLOR(PIXEL(15, 24), C_BG0);
    CHECK_COLOR(PIXEL(16, 32), C_BG0);

    rc_SpriteShow(0, false);
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.SpritesVisible, 0);
    CHECK_COLOR(PIXEL(16, 24), C_BG0);

    /* Changing a hidden sprite does not show it again. */
    rc_SpriteMove(0, 0, 0);
    rc_SpriteTile(0, 1);
    rc_SpriteAttr(0, RC_SPRITE_PALETTE(1));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BG0);
    rc_SpriteShow(0, true);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_YELLOW);     /* tile 1, palette 1 */
    rc_SpriteAttr(0, RC_SPRITE_PALETTE(0));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_GREEN);      /* tile 1 is pixel value 2 */

    /* Out-of-range indexes do nothing. */
    rc_SpriteSet(RC_MAX_SPRITES, 0, 0, 0, 0);
    rc_SpriteSet(-1, 0, 0, 0, 0);
    rc_SpriteShow(RC_MAX_SPRITES, true);
    rc_SpriteMove(-1, 5, 5);
    rc_SpriteTile(RC_MAX_SPRITES, 3);
    rc_SpriteAttr(-1, 0);
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.SpritesVisible, 1);

    rc_SpritesHideAll();
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.SpritesVisible, 0);

    GROUP("pixel value 0 is transparent");
    rc_SpriteSet(0, 0, 0, 4, RC_SPRITE_PALETTE(0));     /* one dot at (0,0) */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_RED);
    CHECK_COLOR(PIXEL(1, 0), C_BG0);
    CHECK_COLOR(PIXEL(0, 1), C_BG0);
    rc_SpriteTile(0, 7);                    /* a tile that was never loaded */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BG0);

    GROUP("flipping a sprite");
    rc_SpriteSet(0, 0, 0, 4, RC_SPRITE_PALETTE(0) | RC_FLIP_X);
    rc_Step();
    CHECK_COLOR(PIXEL(7, 0), C_RED);
    CHECK_COLOR(PIXEL(0, 0), C_BG0);
    rc_SpriteAttr(0, RC_SPRITE_PALETTE(0) | RC_FLIP_Y);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 7), C_RED);
    CHECK_COLOR(PIXEL(0, 0), C_BG0);
    rc_SpriteAttr(0, RC_SPRITE_PALETTE(0) | RC_FLIP_X | RC_FLIP_Y);
    rc_Step();
    CHECK_COLOR(PIXEL(7, 7), C_RED);

    GROUP("partly off screen");
    rc_SpriteSet(0, -4, 0, 5, RC_SPRITE_PALETTE(0));    /* dot at (5,0) */
    rc_Step();
    CHECK_COLOR(PIXEL(1, 0), C_GREEN);
    CHECK_COLOR(PIXEL(0, 0), C_BG0);
    rc_SpriteSet(0, 0, -4, 6, RC_SPRITE_PALETTE(0));    /* dot at (0,5) */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 1), C_BLUE);
    CHECK_COLOR(PIXEL(0, 0), C_BG0);
    /* Positions are clamped to 16 bits, which is far off screen either way. */
    rc_SpriteMove(0, 0, 100000);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BG0);
    rc_SpriteMove(0, -100000, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BG0);
    rc_SpritesHideAll();

    GROUP("the earlier sprite is on top");
    rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));     /* solid value 1 */
    rc_SpriteSet(5, 0, 0, 1, RC_SPRITE_PALETTE(0));     /* solid value 2 */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_RED);
    /* Where the earlier sprite is transparent, the later one shows through. */
    rc_SpriteTile(0, 4);                                /* only a dot at (0,0) */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_RED);
    CHECK_COLOR(PIXEL(1, 0), C_GREEN);
    rc_SpritesHideAll();

    GROUP("ten sprites per line");
    for (i = 0; i < 12; i++) rc_SpriteSet(i, i * 8, 0, 0, RC_SPRITE_PALETTE(0));
    rc_Step();
    LINE_INFO(0, Li);
    CHECK_EQ(Li.Covering, 12);
    CHECK_EQ(Li.DrawnCount, RC_MAX_SPRITES_PER_LINE);
    CHECK_EQ(Li.DroppedCount, 2);
    CHECK_EQ(Li.Drawn[0], 0);
    CHECK_EQ(Li.Drawn[9], 9);
    CHECK_EQ(Li.Dropped[0], 10);
    CHECK_EQ(Li.Dropped[1], 11);
    CHECK_COLOR(PIXEL(72, 0), C_RED);       /* sprite 9 is drawn */
    CHECK_COLOR(PIXEL(80, 0), C_BG0);       /* sprite 10 was dropped */
    CHECK_COLOR(PIXEL(88, 0), C_BG0);       /* and so was sprite 11 */

    USAGE(u);
    CHECK_EQ(u.SpritesVisible, 12);
    CHECK_EQ(u.SpritesDropped, 2);
    CHECK_EQ(u.BusiestLine, 0);
    CHECK_EQ(u.BusiestLineSprites, 12);

    n = DROPPED(List);
    CHECK_EQ(n, 2);
    CHECK_EQ(List[0], 10);
    CHECK_EQ(List[1], 11);
    CHECK_EQ(DROPPED_LINES(10), RC_TILE_PIXELS);        /* dropped on all 8 lines */
    CHECK_EQ(DROPPED_LINES(0), 0);
    CHECK_EQ(DROPPED_LINES(-1), 0);
    CHECK_EQ(DROPPED_LINES(RC_MAX_SPRITES), 0);

    /* The sprites are 8 tall, so line 8 is clear. */
    LINE_INFO(8, Li);
    CHECK_EQ(Li.Covering, 0);
    LINE_INFO(-1, Li);
    CHECK_EQ(Li.Covering, 0);
    LINE_INFO(RC_SCREEN_HEIGHT, Li);
    CHECK_EQ(Li.Covering, 0);

    /* Only Y is checked, so a sprite off screen horizontally still takes a place. */
    rc_SpritesHideAll();
    for (i = 0; i < 10; i++) rc_SpriteSet(i, -100, 0, 0, RC_SPRITE_PALETTE(0));
    rc_SpriteSet(10, 0, 0, 0, RC_SPRITE_PALETTE(0));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BG0);
    CHECK_EQ(DROPPED_LINES(10), RC_TILE_PIXELS);

    /* A hidden sprite never counts, so the eleventh gets a place. */
    rc_SpriteShow(0, false);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_RED);
    USAGE(u);
    CHECK_EQ(u.SpritesDropped, 0);
    CHECK_EQ(u.BusiestLineSprites, 10);
    rc_SpritesHideAll();

    GROUP("8x16 sprites");
    rc_SpriteSize(RC_SPRITE_8X16);
    rc_SpriteSet(0, 0, 0, 3, RC_SPRITE_PALETTE(0));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BLUE);       /* top half is tile 2 */
    CHECK_COLOR(PIXEL(0, 8), C_RED);        /* bottom half is tile 3 */
    CHECK_COLOR(PIXEL(0, 15), C_RED);
    CHECK_COLOR(PIXEL(0, 16), C_BG0);
    LINE_INFO(15, Li);
    CHECK_EQ(Li.Covering, 1);
    LINE_INFO(16, Li);
    CHECK_EQ(Li.Covering, 0);

    /* Bit 0 of the tile index is ignored. */
    rc_SpriteTile(0, 2);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BLUE);
    CHECK_COLOR(PIXEL(0, 8), C_RED);

    /* RC_FLIP_Y flips the whole sprite, swapping the halves. */
    rc_SpriteAttr(0, RC_SPRITE_PALETTE(0) | RC_FLIP_Y);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_RED);
    CHECK_COLOR(PIXEL(0, 8), C_BLUE);

    rc_SpriteSize(RC_SPRITE_8X8);
    rc_SpriteAttr(0, RC_SPRITE_PALETTE(0));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 8), C_BG0);
    rc_SpriteSize(99);                      /* out of range: the size is kept */
    rc_Step();
    CHECK_COLOR(PIXEL(0, 8), C_BG0);
    rc_SpritesHideAll();

    GROUP("priority against the background");
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(0, RC_MAP_PALETTE(0)));    /* value 1 */
    rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_RED);        /* the sprite wins by default */

    rc_SpriteAttr(0, RC_SPRITE_PALETTE(0) | RC_SPRITE_BEHIND);
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BG1);        /* behind a value 1..3 pixel */

    /* RC_SPRITE_BEHIND only loses to values 1..3, not to value 0: cell (1,0)
     * is still the value-0 field. */
    rc_SpriteMove(0, 8, 0);
    rc_Step();
    CHECK_COLOR(PIXEL(8, 0), C_RED);

    /* A map entry with RC_MAP_PRIORITY beats a plain sprite. */
    rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(0, RC_MAP_PALETTE(0) | RC_MAP_PRIORITY));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BG1);
    /* But not over its value-0 pixels. */
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(7, RC_MAP_PALETTE(0) | RC_MAP_PRIORITY));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_RED);

    /* The earliest sprite with an opaque pixel is the only one considered, even
     * when it then loses to the background. */
    rc_MapSet(RC_LAYER_BG, 0, 0, Cell(0, RC_MAP_PALETTE(0)));
    rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0) | RC_SPRITE_BEHIND);
    rc_SpriteSet(1, 0, 0, 1, RC_SPRITE_PALETTE(0));
    rc_Step();
    CHECK_COLOR(PIXEL(0, 0), C_BG1);
    rc_SpritesHideAll();
    rc_MapFill(RC_LAYER_BG, Cell(7, RC_MAP_PALETTE(0)));

    GROUP("colors on screen");
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.PaletteColorsShown, 1);      /* only background color 0 */
    rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.PaletteColorsShown, 2);
    rc_SpriteSet(1, 8, 0, 1, RC_SPRITE_PALETTE(1));
    rc_Step();
    USAGE(u);
    CHECK_EQ(u.PaletteColorsShown, 3);

    return rct_Report("sprites");
}
