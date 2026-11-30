/* dmg.c - DMG mode: the shade selectors, and the schemes they resolve through. */

#include "internal.h"

/* A scheme gives the background and each of the two sprite palettes a ramp of
 * four colors, lightest first. A machine whose screen is one color, like the
 * DMG itself, uses the same ramp for all three. */
typedef struct { rc_color ramp[3][RC_DMG_SHADES]; } scheme_t;

#define RAMP(a, b, c, d)      { (a), (b), (c), (d) }
#define ONE_RAMP(a, b, c, d)  { { RAMP(a, b, c, d), RAMP(a, b, c, d), RAMP(a, b, c, d) } }

static const scheme_t SCHEMES[RC_DMG_SCHEMES] = {
    /* RC_DMG_GREEN - the green LCD: 9BBC0F 8BAC0F 306230 0F380F */
    ONE_RAMP(RC_RGB(19, 23, 1), RC_RGB(17, 21, 1), RC_RGB(6, 12, 6), RC_RGB(1, 7, 1)),
    /* RC_DMG_GREY - white down to black */
    ONE_RAMP(RC_RGB(31, 31, 31), RC_RGB(21, 21, 21), RC_RGB(10, 10, 10), RC_RGB(0, 0, 0))
};

static bool    g_dmg;
static int     g_scheme;        /* RC_DMG_GREEN is 0, so a program starts there */
static uint8_t g_bgp[RC_DMG_SHADES];
static uint8_t g_obp[RC_DMG_SPRITE_PALETTES][RC_SPRITE_PALETTE_COLORS];

static int shade(int s) { return s < 0 ? 0 : s > RC_DMG_SHADES - 1 ? RC_DMG_SHADES - 1 : s; }

void rc__dmg_mode_set(void) { g_dmg = true; }

bool rc_dmg(void) { return g_dmg; }

/* The power-on selectors: the plain ramp, pixel value n taking shade n. The
 * scheme is the player's choice and is left alone. */
void rc__dmg_reset(void)
{
    int i, p;
    for (i = 0; i < RC_DMG_SHADES; i++) g_bgp[i] = (uint8_t)i;
    for (p = 0; p < RC_DMG_SPRITE_PALETTES; p++)
        for (i = 0; i < RC_SPRITE_PALETTE_COLORS; i++) g_obp[p][i] = (uint8_t)(i + 1);
}

/* Resolves the selectors into the palettes the compositor reads. */
void rc__dmg_apply(void)
{
    const scheme_t *s = &SCHEMES[g_scheme];
    rc_color c[RC_DMG_SHADES];
    int i, p;

    if (!g_dmg) return;
    for (i = 0; i < RC_BG_PALETTE_COLORS; i++) c[i] = s->ramp[0][g_bgp[i]];
    rc__display_bg_colors(0, c);
    for (p = 0; p < RC_DMG_SPRITE_PALETTES; p++) {
        for (i = 0; i < RC_SPRITE_PALETTE_COLORS; i++) c[i] = s->ramp[1 + p][g_obp[p][i]];
        rc__display_sprite_colors(p, c);
    }
}

void rc_dmg_bg_shades(int s0, int s1, int s2, int s3)
{
    if (!g_dmg) return;
    g_bgp[0] = (uint8_t)shade(s0);
    g_bgp[1] = (uint8_t)shade(s1);
    g_bgp[2] = (uint8_t)shade(s2);
    g_bgp[3] = (uint8_t)shade(s3);
    rc__dmg_apply();
}

void rc_dmg_sprite_shades(int palette, int s1, int s2, int s3)
{
    if (!g_dmg || palette < 0 || palette >= RC_DMG_SPRITE_PALETTES) return;
    g_obp[palette][0] = (uint8_t)shade(s1);
    g_obp[palette][1] = (uint8_t)shade(s2);
    g_obp[palette][2] = (uint8_t)shade(s3);
    rc__dmg_apply();
}

int rc_dmg_scheme(void) { return g_scheme; }

void rc_dmg_scheme_set(int scheme)
{
    if (scheme < 0 || scheme >= RC_DMG_SCHEMES) return;
    g_scheme = scheme;
    rc__dmg_apply();
}

void rc_dmg_scheme_colors(int scheme, int which, rc_color out[RC_DMG_SHADES])
{
    int i;
    if (!out || scheme < 0 || scheme >= RC_DMG_SCHEMES || which < 0 || which > 2) return;
    for (i = 0; i < RC_DMG_SHADES; i++) out[i] = SCHEMES[scheme].ramp[which][i];
}
