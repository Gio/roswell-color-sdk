/* test_dmg.c - DMG mode: the smaller machine, shades, and the color schemes.
 *
 * The Makefile builds this one with -DRC_DMG, so rc_init_headless() starts the
 * console as a DMG game and RC_MAX_TILES and its like are the DMG values.
 */

#include "rctest.h"

#ifndef RC_DMG
#error "test_dmg.c has to be built with -DRC_DMG"
#endif

/* The two schemes most of these checks read, lightest shade first. The checks
 * are what pins the values. GREY is the Game Boy Color's own Left + B. */
static const rc_color GREENSCALE[RC_DMG_SHADES] = {
    RC_RGB(19, 23, 1), RC_RGB(17, 21, 1), RC_RGB(6, 12, 6), RC_RGB(1, 7, 1) };
static const rc_color GREY[RC_DMG_SHADES] = { 0x7FFF, 0x5294, 0x294A, 0x0000 };

/* Rows 0, 1 and 2 hold pixel values 1, 2 and 3, so one sprite shows all three. */
static void stripe_tile(uint8_t out[RC_TILE_BYTES])
{
    memset(out, 0, RC_TILE_BYTES);
    out[0] = 0xFF;                  /* row 0: value 1 */
    out[3] = 0xFF;                  /* row 1: value 2 */
    out[4] = out[5] = 0xFF;         /* row 2: value 3 */
}

int main(void)
{
    rc_usage u;
    rc_map_entry entry;
    rc_color ramp[RC_DMG_SHADES];
    uint8_t tile[RC_TILE_BYTES], four[4 * RC_TILE_BYTES];
    const int two[1] = { 2 };
    const int five[1] = { 5 };
    const int bank300[1] = { 300 };
    const int big[2] = { RC_MAX_TILES - 24, 100 };
    const int oversize[1] = { 1000 };
    const int whole[1] = { RC_MAX_TILES };
    int i;

    rc_init_headless();

    GROUP("the mode and its limits");
    CHECK(rc_dmg());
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
    /* A DMG game boots green, and the power-on picture is already its shade 0. */
    CHECK_EQ(rc_dmg_scheme(), RC_DMG_GREENSCALE);
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);

    GROUP("384 tiles, and no more");
    CHECK_EQ(rc_banks_setup(big, 2), 2);
    CHECK_EQ(rc_bank_size(0), RC_MAX_TILES - 24);
    CHECK_EQ(rc_bank_size(1), 24);          /* cut to the tiles that were left */
    USAGE(u);
    CHECK_EQ(u.tiles_reserved, RC_MAX_TILES);
    CHECK_EQ(rc_banks_setup(oversize, 1), 1);
    CHECK_EQ(rc_bank_size(0), RC_MAX_TILES);    /* one bank fills it at most */
    CHECK_EQ(rc_banks_setup(whole, 1), 1);
    rct_solid_tile(tile, 3);
    rc_bank_load(0, RC_MAX_TILES - 1, tile, 1); /* the last tile that exists */
    USAGE(u);
    CHECK_EQ(u.tiles_loaded, 1);
    rc_bank_load(0, RC_MAX_TILES, tile, 1);     /* and one past it */
    USAGE(u);
    CHECK_EQ(u.tiles_loaded, 1);

    GROUP("one slot per group");
    CHECK_EQ(rc_banks_setup(bank300, 1), 1);
    rc_bg_bind(0, 0, 0);
    USAGE(u);
    CHECK_EQ(u.bg_tiles_bound, RC_SLOT_TILES);  /* 256 of the bank's 300 */
    rc_bg_bind(1, 0, 100);                      /* slot 1 is the bank it can't see */
    USAGE(u);
    CHECK_EQ(u.bg_tiles_bound, RC_SLOT_TILES);  /* so nothing was added */
    rc_sprite_bind(1, 0, 0);
    USAGE(u);
    CHECK_EQ(u.sprite_tiles_bound, 0);
    rc_sprite_bind(0, 0, 44);
    USAGE(u);
    CHECK_EQ(u.sprite_tiles_bound, RC_SLOT_TILES);

    GROUP("a map cell is the tile index alone");
    entry.tile = 9;
    entry.attr = (uint8_t)(RC_MAP_PALETTE(3) | RC_MAP_SLOT1 | RC_FLIP_X | RC_FLIP_Y | RC_MAP_PRIORITY);
    rc_map_set(RC_LAYER_BG, 3, 4, entry);
    CHECK_EQ(rc_map_get(RC_LAYER_BG, 3, 4).tile, 9);
    CHECK_EQ(rc_map_get(RC_LAYER_BG, 3, 4).attr, 0);
    rc_map_fill(RC_LAYER_WINDOW, entry);
    CHECK_EQ(rc_map_get(RC_LAYER_WINDOW, 0, 0).tile, 9);
    CHECK_EQ(rc_map_get(RC_LAYER_WINDOW, 0, 0).attr, 0);
    CHECK_EQ(rc_map_get(RC_LAYER_WINDOW, 31, 31).attr, 0);
    {
        static const rc_map_entry cells[2] = { { 5, RC_FLIP_X }, { 6, RC_MAP_PRIORITY } };
        rc_map_data md;
        md.entries = cells;
        md.width = 2;
        md.height = 1;
        rc_map_load(RC_LAYER_BG, 0, 0, &md);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 0).tile, 5);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 0).attr, 0);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 1, 0).tile, 6);
        CHECK_EQ(rc_map_get(RC_LAYER_BG, 1, 0).attr, 0);
    }

    GROUP("so the background has no flips and no priority");
    CHECK_EQ(rc_banks_setup(two, 1), 1);
    rct_dot_tile(tile, 0, 0, 3);        /* one pixel of value 3 at the top left */
    rc_bank_load(0, 0, tile, 1);
    rc_bg_bind(0, 0, 0);
    entry.tile = 0;
    entry.attr = RC_FLIP_X;
    rc_map_fill(RC_LAYER_BG, entry);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);     /* the dot stayed where it was */
    CHECK_COLOR(PIXEL(7, 0), GREENSCALE[0]);     /* and was not mirrored to x 7 */
    entry.attr = RC_FLIP_Y;
    rc_map_fill(RC_LAYER_BG, entry);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);
    CHECK_COLOR(PIXEL(0, 7), GREENSCALE[0]);

    GROUP("a sprite keeps its flips and one palette bit");
    CHECK_EQ(rc_banks_setup(two, 1), 1);
    rct_dot_tile(tile, 0, 0, 1);
    rc_bank_load(0, 0, tile, 1);
    rc_bg_bind(0, 0, 0);
    rc_sprite_bind(0, 0, 0);
    entry.tile = 1;                         /* tile 1 exists but is blank */
    entry.attr = 0;
    rc_map_fill(RC_LAYER_BG, entry);
    rc_dmg_sprite_shades(0, 1, 1, 1);       /* OBP0: every value shade 1 */
    rc_dmg_sprite_shades(1, 3, 3, 3);       /* OBP1: every value shade 3 */
    rc_sprite_set(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[1]);
    rc_sprite_attr(0, (uint8_t)(RC_SPRITE_PALETTE(5) | RC_SPRITE_SLOT1));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);     /* palette 5 keeps its low bit: OBP1 */
    rc_sprite_attr(0, (uint8_t)(RC_SPRITE_PALETTE(2)));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[1]);     /* and palette 2 becomes OBP0 */
    rc_sprite_attr(0, RC_FLIP_X);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);     /* the dot moved off x 0 */
    CHECK_COLOR(PIXEL(7, 0), GREENSCALE[1]);     /* over to x 7 */

    GROUP("shades, not colors");
    CHECK_EQ(rc_banks_setup(two, 1), 1);
    rct_solid_tile(tile, 2);
    rc_bank_load(0, 0, tile, 1);
    rc_bg_bind(0, 0, 0);
    rc_sprites_hide_all();
    entry.tile = 0;
    entry.attr = 0;
    rc_map_fill(RC_LAYER_BG, entry);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[2]);     /* the plain ramp is the power-on one */
    rc_dmg_bg_shades(3, 3, 3, 3);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);
    rc_dmg_bg_shades(0, 0, 0, 0);           /* how a DMG game fades to nothing */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);
    rc_dmg_bg_shades(0, 9, -5, 2);          /* selectors are clamped to 0..3 */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);     /* value 2 takes selector 2, now 0 */
    rct_solid_tile(tile, 1);
    rc_bank_load(0, 0, tile, 1);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[3]);     /* value 1 takes selector 1, now 3 */
    rc_dmg_bg_shades(0, 1, 2, 3);

    GROUP("the color calls do nothing");
    {
        static const rc_color red[RC_BG_PALETTE_COLORS] = {
            RC_RGB(31, 0, 0), RC_RGB(31, 0, 0), RC_RGB(31, 0, 0), RC_RGB(31, 0, 0) };
        static const rc_color red3[RC_SPRITE_PALETTE_COLORS] = {
            RC_RGB(31, 0, 0), RC_RGB(31, 0, 0), RC_RGB(31, 0, 0) };
        rc_palette_data data;

        rc_sprite_bind(0, 0, 0);
        rc_dmg_sprite_shades(0, 2, 2, 2);
        rc_sprite_set(0, 0, 0, 0, RC_SPRITE_PALETTE(0));    /* tile 0: value 1 */
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), GREENSCALE[2]);     /* the sprite */
        CHECK_COLOR(PIXEL(8, 0), GREENSCALE[1]);     /* the background beside it */

        data.bg = red;
        data.sprite = red3;
        data.bg_count = RC_BG_PALETTES;
        data.sprite_count = RC_SPRITE_PALETTES;
        rc_bg_palette(0, red);
        rc_sprite_palette(0, red3);
        rc_palette_load(&data);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), GREENSCALE[2]);     /* both are still the scheme's */
        CHECK_COLOR(PIXEL(8, 0), GREENSCALE[1]);
        rc_sprites_hide_all();
    }

    GROUP("the color scheme");
    for (i = 0; i < RC_DMG_SHADES; i++) ramp[i] = 0x1234;
    rc_dmg_scheme_colors(RC_DMG_GREENSCALE, 0, ramp);
    CHECK_COLOR(ramp[0], GREENSCALE[0]);
    CHECK_COLOR(ramp[3], GREENSCALE[3]);
    rc_dmg_scheme_colors(RC_DMG_GREY, 2, ramp);     /* the ramp OBP1 maps through */
    CHECK_COLOR(ramp[0], GREY[0]);
    CHECK_COLOR(ramp[1], GREY[1]);
    CHECK_COLOR(ramp[3], GREY[3]);
    rc_dmg_scheme_colors(RC_DMG_SCHEMES, 0, ramp);  /* no such scheme */
    CHECK_COLOR(ramp[0], GREY[0]);                  /* so nothing was written */
    rc_dmg_scheme_colors(-1, 0, ramp);
    CHECK_COLOR(ramp[0], GREY[0]);
    rc_dmg_scheme_colors(RC_DMG_GREENSCALE, 3, ramp);   /* no such ramp */
    CHECK_COLOR(ramp[0], GREY[0]);
    rc_dmg_scheme_colors(RC_DMG_GREENSCALE, 0, NULL);   /* nowhere to write */

    rc_dmg_scheme_set(RC_DMG_GREY);
    CHECK_EQ(rc_dmg_scheme(), RC_DMG_GREY);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREY[1]);              /* the same shade, new colors */
    rc_dmg_scheme_set(-1);
    rc_dmg_scheme_set(RC_DMG_SCHEMES);
    CHECK_EQ(rc_dmg_scheme(), RC_DMG_GREY);         /* out of range is ignored */

    GROUP("the twelve a Game Boy Color offered");
    CHECK_EQ(RC_DMG_SCHEMES, 13);                   /* greenscale, and the twelve */
    rc_dmg_scheme_colors(RC_DMG_BROWN, 0, ramp);    /* Up: one ramp for all three */
    CHECK_COLOR(ramp[0], 0x7FFF);
    CHECK_COLOR(ramp[1], 0x32BF);
    CHECK_COLOR(ramp[2], 0x00D0);
    CHECK_COLOR(ramp[3], 0x0000);
    rc_dmg_scheme_colors(RC_DMG_BROWN, 1, ramp);
    CHECK_COLOR(ramp[1], 0x32BF);                   /* the sprites share it */
    rc_dmg_scheme_colors(RC_DMG_GREEN, 0, ramp);    /* Right: the bright green */
    CHECK_COLOR(ramp[1], 0x03EA);
    CHECK(ramp[1] != GREENSCALE[1]);                     /* not the green screen */
    rc_dmg_scheme_colors(RC_DMG_INVERTED, 0, ramp); /* Right + B runs the other way */
    CHECK_COLOR(ramp[0], 0x0000);
    CHECK_COLOR(ramp[3], 0x7FFF);
    rc_dmg_scheme_colors(RC_DMG_RED, 0, ramp);      /* Up + A: three ramps */
    CHECK_COLOR(ramp[1], 0x421F);
    rc_dmg_scheme_colors(RC_DMG_RED, 1, ramp);
    CHECK_COLOR(ramp[1], 0x1BEF);
    rc_dmg_scheme_colors(RC_DMG_RED, 2, ramp);
    CHECK_COLOR(ramp[1], 0x7E8C);
    for (i = 0; i < RC_DMG_SCHEMES; i++) {          /* none of them is half filled */
        int w, filled = 0;
        for (w = 0; w < 3; w++) {
            ramp[0] = ramp[1] = ramp[2] = ramp[3] = 0xFFFF;
            rc_dmg_scheme_colors(i, w, ramp);
            if (ramp[0] != 0xFFFF && ramp[1] != 0xFFFF &&
                ramp[2] != 0xFFFF && ramp[3] != 0xFFFF) filled++;
        }
        CHECK_EQ(filled, 3);
    }

    GROUP("three ramps on screen at once");
    CHECK_EQ(rc_banks_setup(two, 1), 1);
    rct_solid_tile(tile, 1);
    rc_bank_load(0, 0, tile, 1);
    rc_bg_bind(0, 0, 0);
    rc_sprite_bind(0, 0, 0);
    entry.tile = 0;
    entry.attr = 0;
    rc_map_fill(RC_LAYER_BG, entry);
    rc_dmg_bg_shades(0, 1, 2, 3);
    rc_dmg_sprite_shades(0, 1, 2, 3);
    rc_dmg_sprite_shades(1, 1, 2, 3);
    rc_dmg_scheme_set(RC_DMG_RED);
    rc_sprite_set(0, 0, 0, 0, RC_SPRITE_PALETTE(0));
    rc_sprite_set(1, 8, 0, 0, RC_SPRITE_PALETTE(1));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), 0x1BEF);               /* sprite 0, from OBP0's ramp */
    CHECK_COLOR(PIXEL(8, 0), 0x7E8C);               /* sprite 1, from OBP1's */
    CHECK_COLOR(PIXEL(16, 0), 0x421F);              /* and the background's */
    rc_sprites_hide_all();

    GROUP("a reset keeps the player's scheme");
    rc_dmg_bg_shades(3, 3, 3, 3);
    rc_init_headless();
    CHECK(rc_dmg());
    CHECK_EQ(rc_dmg_scheme(), RC_DMG_RED);          /* the scheme is the player's */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), 0x7FFF);               /* the selectors are not: shade 0 */
    rc_dmg_scheme_set(RC_DMG_GREENSCALE);

    GROUP("10 colors on screen");
    CHECK_EQ(rc_banks_setup(five, 1), 1);
    for (i = 0; i < 4; i++) rct_solid_tile(four + i * RC_TILE_BYTES, i);
    rc_bank_load(0, 0, four, 4);                    /* tiles 0..3: values 0..3 */
    stripe_tile(tile);
    rc_bank_load(0, 4, tile, 1);                    /* tile 4: values 1, 2 and 3 */
    rc_bg_bind(0, 0, 0);
    rc_sprite_bind(0, 0, 0);
    entry.tile = 0;                                 /* value 0 over most of it */
    entry.attr = 0;
    rc_map_fill(RC_LAYER_BG, entry);
    for (i = 1; i < 4; i++) {                       /* then one cell of each value */
        entry.tile = (uint8_t)i;
        rc_map_set(RC_LAYER_BG, i, 0, entry);
    }
    rc_dmg_bg_shades(0, 1, 2, 3);
    rc_dmg_sprite_shades(0, 1, 2, 3);
    rc_dmg_sprite_shades(1, 3, 2, 1);
    rc_sprite_set(0, 16, 0, 4, RC_SPRITE_PALETTE(0));
    rc_sprite_set(1, 24, 0, 4, RC_SPRITE_PALETTE(1));
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), GREENSCALE[0]);             /* background, value 0 */
    CHECK_COLOR(PIXEL(8, 0), GREENSCALE[1]);             /* background, value 1 */
    CHECK_COLOR(PIXEL(16, 0), GREENSCALE[1]);            /* OBP0, value 1 */
    CHECK_COLOR(PIXEL(24, 0), GREENSCALE[3]);            /* OBP1, value 1 */
    CHECK_COLOR(PIXEL(16, 3), GREENSCALE[2]);            /* the sprite is clear here */
    USAGE(u);
    CHECK_EQ(u.palette_colors_shown, 10);           /* 4 background + 3 + 3 */
    CHECK_EQ(u.palette_colors_shown, RC_MAX_SCREEN_COLORS);

    return rct_report("dmg");
}
