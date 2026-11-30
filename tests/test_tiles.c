/* test_tiles.c - bank layout, tile loading, slot binding and palettes. */

#include "rctest.h"

int main(void)
{
    rc_usage u;
    rc_map_entry entry;
    uint8_t tile[RC_TILE_BYTES], four[4 * RC_TILE_BYTES];
    const int sizes2[2] = { 4, 8 };
    const int big[2] = { RC_MAX_TILES - 24, 100 };
    const int oversize[1] = { RC_MAX_TILES + 100 };
    const int whole_pool[3] = { RC_MAX_TILES, 8, 8 };
    const int negative[2] = { -5, 3 };
    const int one_bank[1] = { 300 };
    static const rc_color bg[RC_BG_PALETTE_COLORS] = {
        0xFFFF, RC_RGB(31, 0, 0), RC_RGB(0, 31, 0), RC_RGB(0, 0, 31) };
    int i;

    rc_init_headless();

    GROUP("bank layout");
    CHECK_EQ(rc_banks_setup(sizes2, 2), 2);
    CHECK_EQ(rc_bank_count(), 2);
    CHECK_EQ(rc_bank_size(0), 4);
    CHECK_EQ(rc_bank_size(1), 8);
    CHECK_EQ(rc_bank_size(-1), 0);
    CHECK_EQ(rc_bank_size(2), 0);
    USAGE(u);
    CHECK_EQ(u.banks, 2);
    CHECK_EQ(u.tiles_reserved, 12);

    CHECK_EQ(rc_banks_setup(NULL, 4), 0);
    CHECK_EQ(rc_bank_count(), 0);
    CHECK_EQ(rc_banks_setup(sizes2, 0), 0);
    CHECK_EQ(rc_banks_setup(sizes2, -1), 0);

    CHECK_EQ(rc_banks_setup(negative, 2), 2);
    CHECK_EQ(rc_bank_size(0), 0);           /* a negative size counts as 0 */
    CHECK_EQ(rc_bank_size(1), 3);

    GROUP("the tile pool");
    CHECK_EQ(rc_banks_setup(big, 2), 2);
    CHECK_EQ(rc_bank_size(0), RC_MAX_TILES - 24);
    CHECK_EQ(rc_bank_size(1), 24);          /* cut to the tiles that were left */
    USAGE(u);
    CHECK_EQ(u.tiles_reserved, RC_MAX_TILES);
    CHECK_EQ(rc_banks_setup(oversize, 1), 1);
    CHECK_EQ(rc_bank_size(0), RC_MAX_TILES);    /* one bank fills it at most */
    CHECK_EQ(rc_banks_setup(whole_pool, 3), 3);
    CHECK_EQ(rc_bank_size(0), RC_MAX_TILES);
    CHECK_EQ(rc_bank_size(1), 0);           /* and later banks get nothing */
    CHECK_EQ(rc_bank_size(2), 0);

    GROUP("loading tiles");
    CHECK_EQ(rc_banks_setup(sizes2, 2), 2);
    rct_solid_tile(tile, 3);
    rc_bank_load(0, 0, tile, 1);
    USAGE(u);
    CHECK_EQ(u.tiles_loaded, 1);
    for (i = 0; i < 4; i++) rct_solid_tile(four + i * RC_TILE_BYTES, 1);
    rc_bank_load(0, 2, four, 4);            /* only the 2 that fit are copied */
    USAGE(u);
    CHECK_EQ(u.tiles_loaded, 3);
    rc_bank_load(0, 9, four, 1);            /* first tile past the end */
    rc_bank_load(0, -1, four, 1);
    rc_bank_load(5, 0, four, 1);            /* no such bank */
    rc_bank_load(0, 0, four, 0);            /* no tiles */
    rc_bank_load(0, 0, four, -3);
    USAGE(u);
    CHECK_EQ(u.tiles_loaded, 3);
    rc_bank_load(1, 0, four, 4);            /* the other bank is independent */
    USAGE(u);
    CHECK_EQ(u.tiles_loaded, 7);
    rc_bank_clear(0);
    USAGE(u);
    CHECK_EQ(u.tiles_loaded, 4);
    rc_bank_clear(1);
    USAGE(u);
    CHECK_EQ(u.tiles_loaded, 0);

    GROUP("binding slots");
    CHECK_EQ(rc_banks_setup(one_bank, 1), 1);
    rc_bg_bind(0, 0, 0);
    USAGE(u);
    CHECK_EQ(u.bg_tiles_bound, RC_SLOT_TILES);      /* 256 of the bank's 300 */
    rc_bg_bind(1, 0, 100);
    USAGE(u);
    CHECK_EQ(u.bg_tiles_bound, 300);                /* 0..255 and 100..299 */
    rc_bg_bind(1, RC_NO_BANK, 0);
    USAGE(u);
    CHECK_EQ(u.bg_tiles_bound, RC_SLOT_TILES);
    rc_bg_bind(0, 0, 300);                          /* past the end: unbound */
    USAGE(u);
    CHECK_EQ(u.bg_tiles_bound, 0);
    rc_bg_bind(0, 0, -1);
    rc_bg_bind(RC_BIND_SLOTS, 0, 0);                /* no such slot */
    rc_bg_bind(0, 9, 0);                            /* no such bank */
    USAGE(u);
    CHECK_EQ(u.bg_tiles_bound, 0);

    rc_sprite_bind(0, 0, 44);
    USAGE(u);
    CHECK_EQ(u.sprite_tiles_bound, RC_SLOT_TILES);  /* 44..299 */
    CHECK_EQ(u.bg_tiles_bound, 0);                  /* the two groups are apart */
    CHECK_EQ(rc_banks_setup(one_bank, 1), 1);       /* a new layout unbinds all */
    USAGE(u);
    CHECK_EQ(u.sprite_tiles_bound, 0);
    CHECK_EQ(u.bg_tiles_bound, 0);

    GROUP("a palette colors the pixel values");
    {
        const int two[1] = { 2 };
        CHECK_EQ(rc_banks_setup(two, 1), 1);
        rct_solid_tile(tile, 1);
        rc_bank_load(0, 0, tile, 1);        /* tile 0: every pixel value 1 */
        rc_bg_bind(0, 0, 0);
        rc_bg_palette(0, bg);
        entry.tile = 0;
        entry.attr = RC_MAP_PALETTE(0);
        rc_map_fill(RC_LAYER_BG, entry);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(31, 0, 0));

        /* Tile 1 exists but was never loaded, so it draws as value 0. */
        entry.tile = 1;
        rc_map_set(RC_LAYER_BG, 0, 0, entry);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), 0x7FFF);   /* bit 15 of the color was dropped */

        /* A tile index past the end of the bank also draws as value 0. */
        entry.tile = 200;
        rc_map_set(RC_LAYER_BG, 0, 0, entry);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), 0x7FFF);

        /* An unbound slot draws as value 0 too. */
        entry.tile = 0;
        entry.attr = RC_MAP_PALETTE(0) | RC_MAP_SLOT1;
        rc_map_set(RC_LAYER_BG, 0, 0, entry);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), 0x7FFF);

        rc_bg_palette(RC_BG_PALETTES, bg);  /* out of range: ignored */
        rc_bg_palette(-1, bg);
        rc_step();
        CHECK_COLOR(PIXEL(8, 0), RC_RGB(31, 0, 0));
    }

    GROUP("rc_palette_load");
    {
        rc_color bgs[RC_BG_PALETTES * RC_BG_PALETTE_COLORS];
        rc_color sprs[RC_SPRITE_PALETTES * RC_SPRITE_PALETTE_COLORS];
        rc_palette_data data;

        for (i = 0; i < RC_BG_PALETTES * RC_BG_PALETTE_COLORS; i++) bgs[i] = (rc_color)RC_RGB(i, 0, 0);
        for (i = 0; i < RC_SPRITE_PALETTES * RC_SPRITE_PALETTE_COLORS; i++) sprs[i] = (rc_color)RC_RGB(0, i, 0);

        data.bg = bgs;
        data.sprite = sprs;
        data.bg_count = RC_BG_PALETTES;
        data.sprite_count = RC_SPRITE_PALETTES;
        rc_palette_load(&data);

        entry.tile = 0;                     /* value 1 everywhere */
        entry.attr = RC_MAP_PALETTE(7);
        rc_map_fill(RC_LAYER_BG, entry);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(7 * RC_BG_PALETTE_COLORS + 1, 0, 0));

        /* A count over the limit loads the 8 that exist and reads no further. */
        data.bg_count = 99;
        data.sprite_count = 99;
        rc_palette_load(&data);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(7 * RC_BG_PALETTE_COLORS + 1, 0, 0));

        /* A NULL side is skipped, the other still loads. */
        for (i = 0; i < RC_BG_PALETTES * RC_BG_PALETTE_COLORS; i++) bgs[i] = (rc_color)RC_RGB(0, 0, 1);
        data.bg = NULL;
        rc_palette_load(&data);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(7 * RC_BG_PALETTE_COLORS + 1, 0, 0));
        data.bg = bgs;
        rc_palette_load(&data);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(0, 0, 1));
    }

    return rct_report("tiles");
}
