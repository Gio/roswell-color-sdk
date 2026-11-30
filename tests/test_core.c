/* test_core.c - the console lifecycle, the frame, and what a reset clears. */

#include "rctest.h"

static int frame_calls;

static void count_frame(void *user)
{
    (void)user;
    frame_calls++;
}

int main(void)
{
    rc_usage u;
    rc_input_info in;
    rc_map_entry entry;
    rc_voice voice;
    const int sizes[2] = { 4, 8 };
    static const rc_color bg[RC_BG_PALETTE_COLORS] = {
        RC_RGB(31, 31, 31), RC_RGB(31, 0, 0), RC_RGB(0, 31, 0), RC_RGB(0, 0, 31) };
    uint8_t tile[RC_TILE_BYTES];
    int ch;

    rc_init_headless();

    GROUP("the frame counter");
    CHECK_EQ(rc_frame_count(), 0);
    rc_step();
    CHECK_EQ(rc_frame_count(), 1);
    rc_step();
    rc_step();
    CHECK_EQ(rc_frame_count(), 3);

    GROUP("rc_run in headless mode");
    rc_run(count_frame, NULL);
    CHECK_EQ(frame_calls, 0);           /* returns at once, without a frame */
    rc_run(NULL, NULL);                 /* a NULL frame function is ignored */
    CHECK_EQ(frame_calls, 0);

    GROUP("rc_step composes the picture");
    {
        const int one[1] = { 1 };
        rc_banks_setup(one, 1);
        rct_solid_tile(tile, 2);
        rc_bank_load(0, 0, tile, 1);
        rc_bg_bind(0, 0, 0);
        rc_bg_palette(0, bg);
        rc_step();
        CHECK_COLOR(PIXEL(0, 0), RC_RGB(0, 31, 0));
        CHECK_COLOR(PIXEL(RC_SCREEN_WIDTH - 1, RC_SCREEN_HEIGHT - 1), RC_RGB(0, 31, 0));
        /* Outside the screen reads as 0. */
        CHECK_COLOR(PIXEL(-1, 0), 0);
        CHECK_COLOR(PIXEL(0, RC_SCREEN_HEIGHT), 0);
    }

    GROUP("a reset returns the console to power-on");
    rc_banks_setup(sizes, 2);
    rct_solid_tile(tile, 3);
    rc_bank_load(0, 0, tile, 4);
    rc_bg_bind(0, 0, 0);
    rc_sprite_bind(0, 1, 0);
    entry.tile = 2;
    entry.attr = RC_MAP_PALETTE(3);
    rc_map_fill(RC_LAYER_BG, entry);
    rc_bg_scroll(40, 40);
    rc_window_show(true);
    rc_sprite_set(0, 10, 10, 0, 0);
    rc_sprite_size(RC_SPRITE_8X16);
    memset(&voice, 0, sizeof voice);
    voice.period = 1000;
    voice.volume = 10;
    rc_audio_play(RC_CH1, &voice);
    rc_audio_master(0, 0);
    rc_input_feed(RC_BTN_A);
    rc_seed(999u);
    rc_step();
    CHECK(rc_audio_active(RC_CH1));
    CHECK(rc_held(RC_BTN_A));

    rc_reset();

    CHECK_EQ(rc_frame_count(), 0);
    CHECK_EQ(rc_bank_count(), 0);
    CHECK_EQ(rc_bank_size(0), 0);
    USAGE(u);
    CHECK_EQ(u.banks, 0);
    CHECK_EQ(u.tiles_reserved, 0);
    CHECK_EQ(u.tiles_loaded, 0);
    CHECK_EQ(u.bg_tiles_bound, 0);
    CHECK_EQ(u.sprite_tiles_bound, 0);
    CHECK_EQ(u.sprites_visible, 0);
    CHECK_EQ(u.sprites_dropped, 0);
    entry = rc_map_get(RC_LAYER_BG, 0, 0);
    CHECK_EQ(entry.tile, 0);
    CHECK_EQ(entry.attr, 0);
    for (ch = RC_CH1; ch <= RC_CH4; ch++) CHECK(!rc_audio_active(ch));
    CHECK(!rc_music_playing());
    CHECK(!rc_held(RC_BTN_ALL));
    CHECK_EQ(rc_seed_current(), RC_SEED_DEFAULT);
    /* All palettes are black again, so the picture is black. */
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), 0);
    CHECK_COLOR(PIXEL(80, 72), 0);
    /* The input feed is off, so no device reports anything in headless mode. */
    INPUT_INFO(in);
    CHECK_EQ(in.physical, 0);
    CHECK_EQ(in.held, 0);

    GROUP("init after headless only resets");
    rc_step();
    rc_init("a title that opens no window");
    CHECK_EQ(rc_frame_count(), 0);
    rc_step();
    CHECK_EQ(rc_frame_count(), 1);
    rc_init_headless();                 /* may be called again for a clean start */
    CHECK_EQ(rc_frame_count(), 0);

    GROUP("NULL and out-of-range arguments are ignored");
    CHECK_EQ(rc_banks_setup(NULL, 4), 0);
    rc_bank_load(0, 0, NULL, 1);
    rc_bank_clear(-1);
    rc_bg_palette(0, NULL);
    rc_sprite_palette(0, NULL);
    rc_palette_load(NULL);
    rc_map_load(RC_LAYER_BG, 0, 0, NULL);
    rc_map_set(9, 0, 0, entry);
    rc_sprite_set(RC_MAX_SPRITES, 0, 0, 0, 0);
    rc_sprite_show(-1, true);
    rc_audio_play(RC_CH1, NULL);
    rc_audio_play(99, &voice);
    rc_audio_stop(99);
    rc_audio_wave(NULL);
    rc_music_play(NULL);
    CHECK(!rc_music_playing());
    rc_step();
    CHECK_EQ(rc_frame_count(), 1);      /* the console is still running */

    GROUP("a color game is not a DMG game");
    rc_reset();
    CHECK(!rc_dmg());                   /* this program was built without RC_DMG */
    CHECK_EQ(RC_MAX_TILES, 768);
    CHECK_EQ(RC_BIND_SLOTS, 2);
    CHECK_EQ(RC_BG_PALETTES, 8);
    CHECK_EQ(RC_SPRITE_PALETTES, 8);
    CHECK_EQ(RC_MAX_SCREEN_COLORS, 56);
    rc_bg_palette(0, bg);               /* the colors are this game's to set */
    rc_dmg_bg_shades(3, 3, 3, 3);       /* and shades do nothing for it */
    rc_dmg_sprite_shades(0, 1, 1, 1);
    rc_step();
    CHECK_COLOR(PIXEL(0, 0), bg[0]);    /* no tiles: pixel value 0, palette 0 */
    entry.tile = 0;                     /* and its map keeps its attributes */
    entry.attr = RC_FLIP_X | RC_MAP_PRIORITY;
    rc_map_set(RC_LAYER_BG, 0, 0, entry);
    CHECK_EQ(rc_map_get(RC_LAYER_BG, 0, 0).attr, RC_FLIP_X | RC_MAP_PRIORITY);
    entry.attr = 0;
    rc_map_fill(RC_LAYER_BG, entry);

    GROUP("without RC_DEBUG nothing is counted or warned");
    rc_bg_palette(99, bg);              /* out of range: silent in this build */
    USAGE(u);
    CHECK_EQ(u.warnings, 0);
    CHECK_EQ(rc_debug_pixel(0, 0), 0);  /* the public debug API reports zeros */
    CHECK(rc_debug_audio() == NULL);

    return rct_report("core");
}
