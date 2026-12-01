/* bios.c - the Roswell Color boot sequence: the logo, and a DMG game's scheme picker.
 *
 * This is the console, not the library: it is built into the game, so a game can be
 * handed a different one. See bios/README.md.
 */

#include "bios.h"

/* How long it is up, in frames. The hold waits while the player is picking. */
#define FADE    30
#define HOLD    90
#define TOTAL   (FADE + HOLD + FADE)

#define LOGO_X   7      /* the wordmark, in map cells */
#define LOGO_Y   8
#define SWATCH_X 8      /* the ramp under it, shades 0..3 */
#define SWATCH_Y 11
#define LETTERS  6

/* The wordmark: one 8x8 tile a letter, pixel value 3 on value 0, and three solid
 * tiles for the ramp. Placeholder art - draw the real one in tools/arted.py and
 * paste its tiles over these. */
static const uint8_t TILES[] = {
    /* 0: shade 0: the screen behind it */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    /* 1: shade 1 */
    0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00,
    /* 2: shade 2 */
    0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF,
    /* 3: shade 3 */
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    /* 4: Z
     * | ###### |
     * |     ## |
     * |    ##  |
     * |   ##   |
     * |  ##    |
     * | ##     |
     * | ###### |
     * |        |
     */
    0x7E, 0x7E, 0x06, 0x06, 0x0C, 0x0C, 0x18, 0x18, 0x30, 0x30, 0x60, 0x60, 0x7E, 0x7E, 0x00, 0x00,
    /* 5: E
     * | ###### |
     * | ##     |
     * | ##     |
     * | #####  |
     * | ##     |
     * | ##     |
     * | ###### |
     * |        |
     */
    0x7E, 0x7E, 0x60, 0x60, 0x60, 0x60, 0x7C, 0x7C, 0x60, 0x60, 0x60, 0x60, 0x7E, 0x7E, 0x00, 0x00,
    /* 6: N
     * | ##   ##|
     * | ###  ##|
     * | #### ##|
     * | ## ####|
     * | ##  ###|
     * | ##   ##|
     * | ##   ##|
     * |        |
     */
    0x63, 0x63, 0x73, 0x73, 0x7B, 0x7B, 0x6F, 0x6F, 0x67, 0x67, 0x63, 0x63, 0x63, 0x63, 0x00, 0x00,
    /* 7: T
     * | ###### |
     * |   ##   |
     * |   ##   |
     * |   ##   |
     * |   ##   |
     * |   ##   |
     * |   ##   |
     * |        |
     */
    0x7E, 0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00,
    /* 8: C
     * |  ####  |
     * | ##  ## |
     * | ##     |
     * | ##     |
     * | ##     |
     * | ##  ## |
     * |  ####  |
     * |        |
     */
    0x3C, 0x3C, 0x66, 0x66, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x66, 0x66, 0x3C, 0x3C, 0x00, 0x00,
};
#define TILE_COUNT ((int)(sizeof TILES / RC_TILE_BYTES))

static const uint8_t WORD[LETTERS] = { 4, 5, 6, 7, 5, 8 };      /* Z E N T E C */

/* What the logo is shown in on a color console. A DMG game is shown in the scheme
 * being picked instead, so it never reads these. */
static const rc_color COLORS[RC_BG_PALETTE_COLORS] = {
    RC_RGB(31, 31, 31), RC_RGB(12, 20, 26), RC_RGB(4, 9, 15), RC_RGB(0, 0, 0)
};

/* A DMG screen fades in four steps, because four shades is all it has. */
static const uint8_t STEPS[4][RC_DMG_SHADES] = {
    { 0, 0, 0, 0 }, { 0, 1, 1, 1 }, { 0, 1, 2, 2 }, { 0, 1, 2, 3 }
};

static int  g_t = -1;       /* the frame it is on, -1 before the first */
static int  g_scheme;
static bool g_done;

static rc_color mix(rc_color from, rc_color to, int level)
{
    int r = (RC_COLOR_R(from) * (255 - level) + RC_COLOR_R(to) * level) / 255;
    int g = (RC_COLOR_G(from) * (255 - level) + RC_COLOR_G(to) * level) / 255;
    int b = (RC_COLOR_B(from) * (255 - level) + RC_COLOR_B(to) * level) / 255;
    return RC_RGB(r, g, b);
}

/* level 0 is a blank screen, 255 the logo in full. A DMG game writes shade
 * selectors and a color game writes colors; the other call does nothing. */
static void paint(int level)
{
    rc_color c[RC_BG_PALETTE_COLORS];
    int i;

    if (rc_dmg()) {
        const uint8_t *s = STEPS[level * 4 / 256];
        rc_dmg_bg_shades(s[0], s[1], s[2], s[3]);
        return;
    }
    for (i = 0; i < RC_BG_PALETTE_COLORS; i++)
        c[i] = mix(COLORS[0], COLORS[i], level);
    rc_bg_palette(0, c);
}

/* The logo's own tiles and map. The console is reset when it hands over, so none
 * of this is left for the game to clear. */
static void setup(bool picker)
{
    const int bank[1] = { TILE_COUNT };
    rc_map_entry cell;
    int i;

    rc_banks_setup(bank, 1);
    rc_bank_load(0, 0, TILES, TILE_COUNT);
    rc_bg_bind(0, 0, 0);
    cell.tile = 0;
    cell.attr = 0;
    rc_map_fill(RC_LAYER_BG, cell);
    for (i = 0; i < LETTERS; i++) {
        cell.tile = WORD[i];
        rc_map_set(RC_LAYER_BG, LOGO_X + i, LOGO_Y, cell);
    }
    if (picker)
        for (i = 0; i < RC_DMG_SHADES; i++) {
            cell.tile = (uint8_t)i;     /* tiles 0..3 are the shades, so the whole ramp shows */
            rc_map_set(RC_LAYER_BG, SWATCH_X + i, SWATCH_Y, cell);
        }
}

bool bios_frame(int scheme_count, bios_scheme_fn apply)
{
    bool picking;
    int level;

    if (g_done) return false;
    if (g_t < 0) {
        setup(scheme_count > 1);
        g_t = 0;
        if (apply && scheme_count > 0) apply(g_scheme);
    }

    /* Hold A, B and C together and press Up or Down to cycle. Only a DMG game has
     * schemes to cycle: a color game names its own colors. */
    picking = rc_dmg() && scheme_count > 1 &&
              rc_held(RC_BTN_A) && rc_held(RC_BTN_B) && rc_held(RC_BTN_C);
    if (picking) {
        int d = rc_pressed(RC_BTN_DOWN) ? 1 : rc_pressed(RC_BTN_UP) ? -1 : 0;
        if (d) {
            g_scheme = (g_scheme + d + scheme_count) % scheme_count;
            if (apply) apply(g_scheme);
        }
    }

    if (rc_pressed(RC_BTN_START))
        g_t = TOTAL;                        /* skipped */
    if (g_t >= TOTAL) {
        g_done = true;
        rc_reset();     /* a clean console for the game; the colors pushed for it are kept */
        return false;
    }
    level = g_t < FADE ? g_t * 255 / FADE :
            g_t < FADE + HOLD ? 255 : (TOTAL - 1 - g_t) * 255 / FADE;
    paint(level);
    if (!(picking && g_t >= FADE && g_t < FADE + HOLD))
        g_t++;                              /* the hold waits while the player picks */
    return true;
}

int bios_scheme(void)
{
    return g_scheme;
}

void bios_again(void)
{
    g_t = -1;
    g_done = false;
}
