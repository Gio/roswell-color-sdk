/* test_sprites.c - the sprite table: setting, moving, hiding, transparency,
 * flips, positions off screen, the overlap order, ten sprites per line, 8x16
 * sprites, priority against the background, palettes and slots, and the colors
 * on screen. See USAGE.md section 9. */

#include "rctest.h"

#define BG0     RC_RGB(1, 1, 1)         /* background pixel value 0 */
#define BG1     RC_RGB(10, 10, 10)      /* background pixel value 1 */
#define RED     RC_RGB(31, 0, 0)        /* sprite palette 0, value 1 */
#define GREEN   RC_RGB(0, 31, 0)        /* sprite palette 0, value 2 */
#define BLUE    RC_RGB(0, 0, 31)        /* sprite palette 0, value 3 */
#define YELLOW  RC_RGB(31, 31, 0)       /* every value of sprite palette 1 */

/* Tile 0: value 1   tile 1: value 2   tile 2: value 3   tile 3: value 1
 * tile 4: a value-1 dot at (0,0)   tile 5: a value-2 dot at (5,0)
 * tile 6: a value-3 dot at (0,5)   tiles 7..9: never loaded, so transparent */
static void SetUp(void)
{
    static const int Sizes[1] = { 10 };
    static const rc_Color Bg[RC_BG_PALETTE_COLORS] = { BG0, BG1, BG1, BG1 };
    static const rc_Color Pal0[RC_SPRITE_PALETTE_COLORS] = { RED, GREEN, BLUE };
    static const rc_Color Pal1[RC_SPRITE_PALETTE_COLORS] = { YELLOW, YELLOW, YELLOW };
    uint8_t Tiles[7 * RC_TILE_BYTES];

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
    rct_BgColors(Bg);
    rct_SpriteColors(0, Pal0);
    rct_SpriteColors(1, Pal1);
    rc_MapFill(RC_LAYER_BG, rct_Cell(7, 0));    /* a field of value 0 */
}

static rc_Usage Usage(void)
{
    rc_Usage u;
    rc_DebugUsage(&u);
    return u;
}

bool test_Sprites(int Step)
{
    rc_LineInfo Li;
    int List[RC_MAX_SPRITES], i;

    switch (Step) {
    case 0:
        SetUp();
        GROUP("setting, hiding and changing a sprite");
        rc_SpriteSet(0, 16, 24, 0, RC_SPRITE_PALETTE(0));
        break;

    case 1:
        CHECK_EQ(Usage().SpritesVisible, 1);
        CHECK_COLOR(rc_DebugPixel(16, 24), RED);
        CHECK_COLOR(rc_DebugPixel(23, 31), RED);
        CHECK_COLOR(rc_DebugPixel(24, 24), BG0);
        CHECK_COLOR(rc_DebugPixel(15, 24), BG0);
        CHECK_COLOR(rc_DebugPixel(16, 32), BG0);
        CHECK_COLOR(rc_DebugPixel(16, 23), BG0);
        rc_SpriteShow(0, false);
        break;

    case 2:
        CHECK_EQ(Usage().SpritesVisible, 0);
        CHECK_COLOR(rc_DebugPixel(16, 24), BG0);
        rc_SpriteMove(0, 0, 0);                 /* a hidden sprite stays hidden */
        rc_SpriteTile(0, 1);
        rc_SpriteAttr(0, RC_SPRITE_PALETTE(1));
        break;

    case 3:
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);
        rc_SpriteShow(0, true);                 /* shown with the fields it was given */
        break;

    case 4:
        CHECK_COLOR(rc_DebugPixel(0, 0), YELLOW);
        CHECK_COLOR(rc_DebugPixel(16, 24), BG0);
        rc_SpriteAttr(0, RC_SPRITE_PALETTE(0));
        break;

    case 5:
        CHECK_COLOR(rc_DebugPixel(0, 0), GREEN);    /* tile 1 is value 2 */
        rc_SpriteSet(RC_MAX_SPRITES, 0, 0, 0, 0);   /* no such sprite: nothing */
        rc_SpriteSet(-1, 0, 0, 0, 0);
        rc_SpriteShow(RC_MAX_SPRITES, true);
        rc_SpriteMove(-1, 5, 5);
        rc_SpriteTile(RC_MAX_SPRITES, 3);
        rc_SpriteAttr(-1, 0);
        break;

    case 6:
        CHECK_EQ(Usage().SpritesVisible, 1);
        CHECK_COLOR(rc_DebugPixel(0, 0), GREEN);
        rc_SpriteSet(39, 100, 100, 0, RC_SPRITE_PALETTE(0));    /* the last entry */
        break;

    case 7:
        CHECK_EQ(Usage().SpritesVisible, 2);
        CHECK_COLOR(rc_DebugPixel(100, 100), RED);
        rc_SpritesHideAll();
        break;

    case 8:
        CHECK_EQ(Usage().SpritesVisible, 0);
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);

        GROUP("pixel value 0 is transparent");
        rc_SpriteSet(0, 0, 0, 4, RC_SPRITE_PALETTE(0));     /* a dot at (0,0) */
        break;

    case 9:
        CHECK_COLOR(rc_DebugPixel(0, 0), RED);
        CHECK_COLOR(rc_DebugPixel(1, 0), BG0);
        CHECK_COLOR(rc_DebugPixel(0, 1), BG0);
        rc_SpriteTile(0, 7);                    /* never loaded */
        break;

    case 10:
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);

        GROUP("flipping a sprite");
        rc_SpriteSet(0, 0, 0, 4, RC_SPRITE_PALETTE(0) | RC_FLIP_X);
        break;

    case 11:
        CHECK_COLOR(rc_DebugPixel(7, 0), RED);
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);
        rc_SpriteAttr(0, RC_SPRITE_PALETTE(0) | RC_FLIP_Y);
        break;

    case 12:
        CHECK_COLOR(rc_DebugPixel(0, 7), RED);
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);
        rc_SpriteAttr(0, RC_SPRITE_PALETTE(0) | RC_FLIP_X | RC_FLIP_Y);
        break;

    case 13:
        CHECK_COLOR(rc_DebugPixel(7, 7), RED);
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);

        GROUP("partly and far off screen");
        rc_SpriteSet(0, -4, 0, 5, RC_SPRITE_PALETTE(0));    /* its dot at (1,0) */
        break;

    case 14:
        CHECK_COLOR(rc_DebugPixel(1, 0), GREEN);
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);
        rc_SpriteSet(0, 0, -4, 6, RC_SPRITE_PALETTE(0));    /* its dot at (0,1) */
        break;

    case 15:
        CHECK_COLOR(rc_DebugPixel(0, 1), BLUE);
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);
        /* Clamped to -32768..32767, so these stay far off screen rather than
         * wrapping round to the dot's place. */
        rc_SpriteMove(0, 0, 65536 - 4);
        break;

    case 16:
        CHECK_COLOR(rc_DebugPixel(0, 1), BG0);
        rc_SpriteMove(0, -65536, -4);
        break;

    case 17:
        CHECK_COLOR(rc_DebugPixel(0, 1), BG0);
        rc_SpritesHideAll();

        GROUP("the earlier sprite is on top");
        rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));     /* value 1 */
        rc_SpriteSet(5, 0, 0, 1, RC_SPRITE_PALETTE(0));     /* value 2 */
        break;

    case 18:
        CHECK_COLOR(rc_DebugPixel(0, 0), RED);
        rc_SpriteTile(0, 4);                    /* transparent but for (0,0) */
        break;

    case 19:
        CHECK_COLOR(rc_DebugPixel(0, 0), RED);
        CHECK_COLOR(rc_DebugPixel(1, 0), GREEN);    /* the later one shows through */
        rc_SpritesHideAll();

        GROUP("ten sprites per line");
        for (i = 0; i < 12; i++) rc_SpriteSet(i, i * 8, 0, 0, RC_SPRITE_PALETTE(0));
        break;

    case 20:
        CHECK_COLOR(rc_DebugPixel(72, 0), RED);     /* sprite 9 is drawn */
        CHECK_COLOR(rc_DebugPixel(80, 0), BG0);     /* sprites 10 and 11 are dropped */
        CHECK_COLOR(rc_DebugPixel(88, 7), BG0);
        rc_DebugLine(0, &Li);
        CHECK_EQ(Li.Covering, 12);
        CHECK_EQ(Li.DrawnCount, RC_MAX_SPRITES_PER_LINE);
        CHECK_EQ(Li.DroppedCount, 2);
        CHECK_EQ(Li.Drawn[0], 0);
        CHECK_EQ(Li.Drawn[9], 9);
        CHECK_EQ(Li.Dropped[0], 10);
        CHECK_EQ(Li.Dropped[1], 11);
        rc_DebugLine(8, &Li);                   /* below them */
        CHECK_EQ(Li.Covering, 0);
        CHECK_EQ(Usage().SpritesVisible, 12);
        CHECK_EQ(Usage().SpritesDropped, 2);
        CHECK(Usage().BusiestLine >= 0 && Usage().BusiestLine <= 7);   /* one of their 8 lines */
        CHECK_EQ(Usage().BusiestLineSprites, 12);
        CHECK_EQ(rc_DebugDropped(List), 2);
        CHECK_EQ(List[0], 10);
        CHECK_EQ(List[1], 11);
        CHECK_EQ(rc_DebugSpriteDroppedLines(10), RC_TILE_PIXELS);
        CHECK_EQ(rc_DebugSpriteDroppedLines(0), 0);

        /* Only the vertical position counts, so sprites off screen to the side
         * still take the line's places. */
        rc_SpritesHideAll();
        for (i = 0; i < 10; i++) rc_SpriteSet(i, -100, 0, 0, RC_SPRITE_PALETTE(0));
        rc_SpriteSet(10, 0, 0, 0, RC_SPRITE_PALETTE(0));
        break;

    case 21:
        CHECK_COLOR(rc_DebugPixel(0, 0), BG0);
        CHECK_EQ(rc_DebugSpriteDroppedLines(10), RC_TILE_PIXELS);
        rc_SpriteShow(0, false);                /* a hidden sprite never counts */
        break;

    case 22:
        CHECK_COLOR(rc_DebugPixel(0, 0), RED);
        CHECK_EQ(Usage().SpritesDropped, 0);
        CHECK_EQ(Usage().BusiestLineSprites, 10);
        /* Dropped on the lines it shares with ten others, drawn on the rest. */
        rc_SpriteShow(0, true);
        rc_SpriteMove(10, 0, 4);
        break;

    case 23:
        CHECK_COLOR(rc_DebugPixel(0, 4), BG0);
        CHECK_COLOR(rc_DebugPixel(0, 7), BG0);
        CHECK_COLOR(rc_DebugPixel(0, 8), RED);
        CHECK_COLOR(rc_DebugPixel(0, 11), RED);
        CHECK_EQ(rc_DebugSpriteDroppedLines(10), 4);
        rc_SpritesHideAll();

        GROUP("8x16 sprites");
        rc_SpriteSize(RC_SPRITE_8X16);
        rc_SpriteSet(0, 0, 0, 3, RC_SPRITE_PALETTE(0));     /* tiles 2 and 3 */
        break;

    case 24:
        CHECK_COLOR(rc_DebugPixel(0, 0), BLUE);     /* the top half: tile 2 */
        CHECK_COLOR(rc_DebugPixel(0, 8), RED);      /* the bottom half: tile 3 */
        CHECK_COLOR(rc_DebugPixel(0, 15), RED);
        CHECK_COLOR(rc_DebugPixel(0, 16), BG0);
        rc_DebugLine(15, &Li);
        CHECK_EQ(Li.Covering, 1);
        rc_DebugLine(16, &Li);
        CHECK_EQ(Li.Covering, 0);
        rc_SpriteTile(0, 2);                    /* bit 0 is ignored either way */
        break;

    case 25:
        CHECK_COLOR(rc_DebugPixel(0, 0), BLUE);
        CHECK_COLOR(rc_DebugPixel(0, 8), RED);
        rc_SpriteAttr(0, RC_SPRITE_PALETTE(0) | RC_FLIP_Y);
        break;

    case 26:
        CHECK_COLOR(rc_DebugPixel(0, 0), RED);      /* the halves swap */
        CHECK_COLOR(rc_DebugPixel(0, 8), BLUE);
        rc_SpriteSize(RC_SPRITE_8X8);
        rc_SpriteAttr(0, RC_SPRITE_PALETTE(0));
        break;

    case 27:
        CHECK_COLOR(rc_DebugPixel(0, 0), BLUE);
        CHECK_COLOR(rc_DebugPixel(0, 8), BG0);
        rc_SpritesHideAll();

        GROUP("priority against the background");
        rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(0, 0));      /* a value-1 cell */
        rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
        break;

    case 28:
        CHECK_COLOR(rc_DebugPixel(0, 0), RED);      /* a plain sprite wins */
        rc_SpriteAttr(0, RC_SPRITE_PALETTE(0) | RC_SPRITE_BEHIND);
        break;

    case 29:
        CHECK_COLOR(rc_DebugPixel(0, 0), BG1);      /* behind values 1..3 */
        rc_SpriteMove(0, 8, 0);                     /* over the value-0 field */
        break;

    case 30:
        CHECK_COLOR(rc_DebugPixel(8, 0), RED);      /* but never behind value 0 */
        rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
        rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(0, RC_MAP_PRIORITY));
        break;

    case 31:
#ifdef RC_DMG
        CHECK_COLOR(rc_DebugPixel(0, 0), RED);      /* a DMG map has no priority bit */
#else
        CHECK_COLOR(rc_DebugPixel(0, 0), BG1);      /* RC_MAP_PRIORITY beats any sprite */
#endif
        rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(7, RC_MAP_PRIORITY));
        break;

    case 32:
        CHECK_COLOR(rc_DebugPixel(0, 0), RED);      /* but not with its value 0 */
        /* Only the earliest sprite with a pixel there counts, even when it then
         * loses to the background. */
        rc_MapSet(RC_LAYER_BG, 0, 0, rct_Cell(0, 0));
        rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0) | RC_SPRITE_BEHIND);
        rc_SpriteSet(1, 0, 0, 1, RC_SPRITE_PALETTE(0));
        break;

    case 33:
        CHECK_COLOR(rc_DebugPixel(0, 0), BG1);
        rc_SpritesHideAll();
        rc_MapFill(RC_LAYER_BG, rct_Cell(7, 0));

        GROUP("a sprite's palette and slot");
        rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(1));
#ifndef RC_DMG
        rc_SpriteBind(1, 0, 1);                 /* slot 1 from bank tile 1 */
        rc_SpriteSet(1, 8, 0, 0, RC_SPRITE_PALETTE(0) | RC_SPRITE_SLOT1);
#endif
        break;

    case 34:
        CHECK_COLOR(rc_DebugPixel(0, 0), YELLOW);
#ifndef RC_DMG
        CHECK_COLOR(rc_DebugPixel(8, 0), GREEN);    /* slot 1's tile 0 is value 2 */
#endif
        rc_SpritesHideAll();

        GROUP("colors on screen");
        break;

    case 35:
        CHECK_EQ(Usage().PaletteColorsShown, 1);    /* background color 0 alone */
        CHECK_EQ(Usage().BusiestLine, -1);          /* no sprites */
        CHECK_EQ(Usage().BusiestLineSprites, 0);
        rc_SpriteSet(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
        break;

    case 36:
        CHECK_EQ(Usage().PaletteColorsShown, 2);
        rc_SpriteSet(1, 8, 0, 1, RC_SPRITE_PALETTE(1));
        rc_SpriteSet(2, 16, 0, 3, RC_SPRITE_PALETTE(0));    /* the same entry as sprite 0 */
        break;

    case 37:
        CHECK_EQ(Usage().PaletteColorsShown, 3);
        break;

    default:
        return false;
    }
    return true;
}
