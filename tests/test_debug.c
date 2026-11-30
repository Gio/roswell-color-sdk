/* test_debug.c - the RC_DEBUG build: the checked calls, the warning count and
 * the debug API. This is the one test program compiled with RC_DEBUG, so the
 * warnings it prints below are the point, not a problem. */

#include "rctest.h"

#ifndef RC_DEBUG
#error "test_debug.c must be built with RC_DEBUG (the Makefile does this)."
#endif

int main(void)
{
    static const rc_color bg[RC_BG_PALETTE_COLORS] = {
        RC_RGB(1, 1, 1), RC_RGB(31, 0, 0), RC_RGB(0, 31, 0), RC_RGB(0, 0, 31) };
    static const rc_color with_bit15[RC_BG_PALETTE_COLORS] = { 0xFFFF, 0, 0, 0 };
    const int sizes[1] = { 4 };
    uint8_t tiles[4 * RC_TILE_BYTES];
    rc_usage u;
    rc_line_info li;
    rc_channel_info c;
    rc_input_info in;
    rc_voice v;
    rc_map_entry e;
    int list[RC_MAX_SPRITES], i;

    rc_init_headless();
    rc_debug_overlay(false);        /* there is no window to draw on anyway */

    GROUP("the debug API reports real data");
    rc_banks_setup(sizes, 1);
    rc_debug_usage(&u);
    CHECK_EQ(u.banks, 1);
    CHECK_EQ(u.tiles_reserved, 4);
    CHECK_EQ(u.warnings, 0);
    CHECK(rc_debug_audio() != NULL);

    for (i = 0; i < 4; i++) rct_solid_tile(tiles + i * RC_TILE_BYTES, 1);
    rc_bank_load(0, 0, tiles, 4);
    rc_bg_bind(0, 0, 0);
    rc_bg_palette(0, bg);
    e.tile = 0;
    e.attr = RC_MAP_PALETTE(0);
    rc_map_fill(RC_LAYER_BG, e);
    rc_step();
    CHECK_COLOR(rc_debug_pixel(0, 0), RC_RGB(31, 0, 0));

    /* NULL outputs are ignored rather than crashing. */
    rc_debug_usage(NULL);
    rc_debug_line(0, NULL);
    rc_debug_channel(RC_CH1, NULL);
    rc_debug_input(NULL);
    CHECK_EQ(rc_debug_dropped(NULL), 0);

    GROUP("a warning per occurrence, printed once per line");
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 0);
    rc_bg_palette(RC_BG_PALETTES, bg);              /* out of range */
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 1);
    rc_bg_palette(RC_BG_PALETTES, bg);              /* a new occurrence... */
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 2);                        /* ...counted, printed once */

    rc_bg_palette(0, with_bit15);                   /* one color uses bit 15 */
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 3);
    rc_bg_palette(0, NULL);                         /* colors are NULL */
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 4);
    rc_bg_palette(0, bg);                           /* a good call warns not */
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 4);

    GROUP("a checked call still does the work");
    rc_bank_load(0, 2, tiles, 4);                   /* warns, copies the 2 that fit */
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 5);
    CHECK_EQ(u.tiles_loaded, 4);                    /* 4 were already loaded */
    rc_bank_clear(0);
    rc_bank_load(0, 2, tiles, 4);
    rc_debug_usage(&u);
    CHECK_EQ(u.tiles_loaded, 2);                    /* exactly the part that fits */

    memset(&v, 0, sizeof v);
    v.period = 9999;                                /* clamped, and warned about */
    v.volume = RC_VOLUME_MAX;
    v.duty = RC_DUTY_50;
    rc_debug_usage(&u);
    i = (int)u.warnings;
    rc_audio_play(RC_CH1, &v);
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, i + 1);
    rc_debug_channel(RC_CH1, &c);
    CHECK_EQ(c.period, RC_PERIOD_MAX);
    CHECK(rc_audio_active(RC_CH1));

    GROUP("the generator is checked too");
    rc_debug_usage(&u);
    i = (int)u.warnings;
    CHECK_EQ(rc_random_below(0), 0);
    CHECK_EQ(rc_random_range(5, 4), 5);
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, i + 2);
    /* Good calls stay quiet. */
    CHECK(rc_random_below(6) < 6);
    CHECK(rc_random_range(1, 1) == 1);
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, i + 2);

    GROUP("other checked calls");
    rc_debug_usage(&u);
    i = (int)u.warnings;
    rc_sprite_set(RC_MAX_SPRITES, 0, 0, 0, 0);      /* no such sprite */
    rc_map_set(RC_LAYER_BG, RC_MAP_SIZE, 0, e);     /* no such cell */
    rc_held(0x100);                                 /* a bit outside the inputs */
    rc_audio_master(99, 99);                        /* two values out of range */
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, i + 5);

    GROUP("dropped sprites are reported");
    rc_sprites_hide_all();
    for (i = 0; i < 11; i++) rc_sprite_set(i, i * 8, 0, 0, 0);
    rc_step();
    rc_debug_line(0, &li);
    CHECK_EQ(li.covering, 11);
    CHECK_EQ(li.drawn_count, RC_MAX_SPRITES_PER_LINE);
    CHECK_EQ(li.dropped_count, 1);
    CHECK_EQ(rc_debug_dropped(list), 1);
    CHECK_EQ(list[0], 10);
    CHECK_EQ(rc_debug_sprite_dropped_lines(10), RC_TILE_PIXELS);
    rc_debug_input(&in);
    CHECK_EQ(in.held, 0);

    GROUP("rc_debug_print writes the report");
    rc_debug_print();               /* the block of text below is the report */

    GROUP("a reset clears the counters");
    rc_reset();
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 0);
    CHECK_EQ(u.banks, 0);
    CHECK_EQ(u.sprites_visible, 0);
    /* And debug is still on after it. */
    rc_bg_palette(RC_BG_PALETTES, bg);
    rc_debug_usage(&u);
    CHECK_EQ(u.warnings, 1);

    return rct_report("debug");
}
