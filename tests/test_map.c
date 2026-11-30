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
static void load_tiles(void)
{
    uint8_t tiles[4 * RC_TILE_BYTES];
    const int sizes[1] = { 8 };

    rc_banks_setup(sizes, 1);
    rct_solid_tile(tiles + 0 * RC_TILE_BYTES, 1);
    rct_solid_tile(tiles + 1 * RC_TILE_BYTES, 2);
    rct_dot_tile(tiles + 2 * RC_TILE_BYTES, 0, 0, 3);
    rct_dot_tile(tiles + 3 * RC_TILE_BYTES, 7, 0, 3);
    rc_bank_load(0, 0, tiles, 4);
    rc_bg_bind(0, 0, 0);
}

static rc_map_entry cell(int tile, int attr)
{
    rc_map_entry e;
    e.tile = (uint8_t)tile;
    e.attr = (uint8_t)attr;
    return e;
}

int main(void)
{
    static const rc_color pal0[RC_BG_PALETTE_COLORS] = { C_VALUE0, C_VALUE1, C_VALUE2, C_VALUE3 };
    static const rc_color pal1[RC_BG_PALETTE_COLORS] = { C_PAL1, C_PAL1, C_PAL1, C_PAL1 };
    rc_map_entry e;
    int x, y;

    rc_init_headless();
    load_tiles();
    rc_bg_palette(0, pal0);
    rc_bg_palette(1, pal1);

    GROUP("reading and writing cells");
    rc_map_set(RC_LAYER_BG, 3, 4, cell(7, RC_MAP_PALETTE(2) | RC_FLIP_X));
    e = rc_map_get(RC_LAYER_BG, 3, 4);
    CHECK_EQ(e.tile, 7);
    CHECK_EQ(e.attr, RC_MAP_PALETTE(2) | RC_FLIP_X);
    /* The window layer is a separate map. */
    e = rc_map_get(RC_LAYER_WINDOW, 3, 4);
    CHECK_EQ(e.tile, 0);
    CHECK_EQ(e.attr, 0);

    /* Out of range: the write does nothing and the read is a zero entry. */
    rc_map_set(RC_LAYER_BG, RC_MAP_SIZE, 0, cell(9, 0));
    rc_map_set(RC_LAYER_BG, -1, 0, cell(9, 0));
    rc_map_set(RC_LAYER_BG, 0, -1, cell(9, 0));
    rc_map_set(9, 0, 0, cell(9, 0));
    e = rc_map_get(RC_LAYER_BG, RC_MAP_SIZE, 0);
    CHECK_EQ(e.tile, 0);
    e = rc_map_get(9, 0, 0);
    CHECK_EQ(e.tile, 0);
    e = rc_map_get(RC_LAYER_BG, 0, 0);
    CHECK_EQ(e.tile, 0);

    GROUP("rc_map_fill");
    rc_map_fill(RC_LAYER_BG, cell(1, RC_MAP_PALETTE(1)));
    CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 0).tile, 1);
    CHECK_EQ(rc_map_get(RC_LAYER_BG, 31, 31).tile, 1);
    CHECK_EQ(rc_map_get(RC_LAYER_BG, 3, 4).attr, RC_MAP_PALETTE(1));
    CHECK_EQ(rc_map_get(RC_LAYER_WINDOW, 0, 0).tile, 0);
    rc_map_fill(9, cell(5, 0));                 /* no such layer */
    CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 0).tile, 1);
    rc_map_fill(RC_LAYER_BG, cell(0, 0));

    GROUP("rc_map_load");
    {
        static const rc_map_entry block[6] = {
            { 1, 0 }, { 2, 0 }, { 3, 0 },
            { 4, 0 }, { 5, 0 }, { 6, 0 } };
        rc_map_data data;
        data.entries = block;
        data.width = 3;
        data.height = 2;

        rc_map_load(RC_LAYER_BG, 1, 1, &data);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 1, 1).tile, 1);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 3, 1).tile, 3);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 1, 2).tile, 4);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 3, 2).tile, 6);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 1).tile, 0);    /* untouched */
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 4, 1).tile, 0);

        /* Cells past the edge are not copied, and nothing wraps around. */
        rc_map_fill(RC_LAYER_BG, cell(0, 0));
        rc_map_load(RC_LAYER_BG, 30, 31, &data);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 30, 31).tile, 1);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 31, 31).tile, 2);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 31).tile, 0);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 0).tile, 0);

        /* A negative corner clips the same way. */
        rc_map_fill(RC_LAYER_BG, cell(0, 0));
        rc_map_load(RC_LAYER_BG, -1, -1, &data);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 0).tile, 5);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 1, 0).tile, 6);

        rc_map_load(9, 0, 0, &data);            /* no such layer */
        rc_map_load(RC_LAYER_BG, 0, 0, NULL);
        data.entries = NULL;
        rc_map_load(RC_LAYER_BG, 0, 0, &data);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 0).tile, 5);
    }

    GROUP("drawing the background");
    rc_map_fill(RC_LAYER_BG, cell(0, RC_MAP_PALETTE(0)));
    rc_map_set(RC_LAYER_BG, 1, 0, cell(1, RC_MAP_PALETTE(0)));
    rc_map_set(RC_LAYER_BG, 2, 0, cell(4, RC_MAP_PALETTE(0)));  /* unloaded tile */
    rc_map_set(RC_LAYER_BG, 3, 0, cell(0, RC_MAP_PALETTE(1)));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE1);
    CHECK_COLOR(PIXEL(7, 7), C_VALUE1);
    CHECK_COLOR(PIXEL(8, 0), C_VALUE2);
    CHECK_COLOR(PIXEL(16, 0), C_VALUE0);
    CHECK_COLOR(PIXEL(24, 0), C_PAL1);

    GROUP("scrolling wraps at 256");
    rc_bg_scroll(8, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);         /* cell (1,0) moved to the left */
    rc_bg_scroll(8 + 256, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    rc_bg_scroll(8 - 256, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    rc_map_set(RC_LAYER_BG, 31, 0, cell(1, RC_MAP_PALETTE(0)));
    rc_bg_scroll(-8, 0);                        /* wraps around to 248 */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    rc_map_set(RC_LAYER_BG, 0, 1, cell(1, RC_MAP_PALETTE(0)));
    rc_bg_scroll(0, 8);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    rc_bg_scroll(0, 0);

    GROUP("flipping a tile");
    rc_map_fill(RC_LAYER_BG, cell(4, RC_MAP_PALETTE(0)));       /* value 0 field */
    rc_map_set(RC_LAYER_BG, 0, 0, cell(2, RC_MAP_PALETTE(0)));  /* dot top-left */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE3);
    CHECK_COLOR(PIXEL(7, 0), C_VALUE0);
    rc_map_set(RC_LAYER_BG, 0, 0, cell(2, RC_MAP_PALETTE(0) | RC_FLIP_X));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);
    CHECK_COLOR(PIXEL(7, 0), C_VALUE3);
    rc_map_set(RC_LAYER_BG, 0, 0, cell(2, RC_MAP_PALETTE(0) | RC_FLIP_Y));
    rc_step();
    CHECK_COLOR(PIXEL(0, 7), C_VALUE3);
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);
    rc_map_set(RC_LAYER_BG, 0, 0, cell(2, RC_MAP_PALETTE(0) | RC_FLIP_X | RC_FLIP_Y));
    rc_step();
    CHECK_COLOR(PIXEL(7, 7), C_VALUE3);
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);

    GROUP("the second slot");
    rc_bg_bind(1, 0, 1);                        /* slot 1 starts at bank tile 1 */
    rc_map_set(RC_LAYER_BG, 0, 0, cell(0, RC_MAP_PALETTE(0) | RC_MAP_SLOT1));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);         /* slot 1 tile 0 is bank tile 1 */
    rc_map_set(RC_LAYER_BG, 0, 0, cell(0, RC_MAP_PALETTE(0)));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE1);

    GROUP("the window");
    rc_map_fill(RC_LAYER_BG, cell(0, RC_MAP_PALETTE(0)));       /* red field */
    rc_map_fill(RC_LAYER_WINDOW, cell(1, RC_MAP_PALETTE(0)));   /* green field */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE1);         /* the window starts hidden */

    rc_window_show(true);
    rc_window_position(0, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE2);
    CHECK_COLOR(PIXEL(RC_SCREEN_WIDTH - 1, RC_SCREEN_HEIGHT - 1), C_VALUE2);

    /* From its corner to the bottom-right only. */
    rc_window_position(80, 72);
    rc_step();
    CHECK_COLOR(PIXEL(79, 71), C_VALUE1);
    CHECK_COLOR(PIXEL(80, 71), C_VALUE1);
    CHECK_COLOR(PIXEL(79, 72), C_VALUE1);
    CHECK_COLOR(PIXEL(80, 72), C_VALUE2);

    /* The window is opaque: even its value-0 pixels cover the background. */
    rc_map_fill(RC_LAYER_WINDOW, cell(4, RC_MAP_PALETTE(0)));
    rc_window_position(0, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);

    /* An x below -7 counts as -7. */
    rc_map_fill(RC_LAYER_WINDOW, cell(3, RC_MAP_PALETTE(0)));   /* dot at top-right */
    rc_window_position(-7, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE3);
    rc_window_position(-100, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE3);

    /* A negative y shifts the window content up. */
    rc_map_fill(RC_LAYER_WINDOW, cell(4, RC_MAP_PALETTE(0)));
    rc_map_set(RC_LAYER_WINDOW, 0, 0, cell(2, RC_MAP_PALETTE(0)));  /* dot at (0,0) */
    rc_window_position(0, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE3);
    rc_window_position(0, -1);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE0);         /* row 1 of the window tile */

    /* Entirely off screen. */
    rc_window_position(RC_SCREEN_WIDTH, 0);
    rc_step();
    CHECK_COLOR(PIXEL(RC_SCREEN_WIDTH - 1, 0), C_VALUE1);
    rc_window_position(0, RC_SCREEN_HEIGHT);
    rc_step();
    CHECK_COLOR(PIXEL(0, RC_SCREEN_HEIGHT - 1), C_VALUE1);

    rc_window_show(false);
    rc_window_position(0, 0);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), C_VALUE1);

    GROUP("the whole screen is composed");
    rc_map_fill(RC_LAYER_BG, cell(0, RC_MAP_PALETTE(0)));
    rc_step();
    {
        int wrong = 0;
        for (y = 0; y < RC_SCREEN_HEIGHT; y++)
            for (x = 0; x < RC_SCREEN_WIDTH; x++)
                if (PIXEL(x, y) != C_VALUE1) wrong++;
        CHECK_EQ(wrong, 0);
    }

    return rct_report("map");
}
