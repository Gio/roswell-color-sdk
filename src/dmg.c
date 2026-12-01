/* dmg.c - DMG mode: the shade selectors, and the colors they stand for. */

#include "internal.h"

/* The DMG's own screen: 9BBC0F 8BAC0F 306230 0F380F. A DMG game names no color, so
 * what a shade looks like comes from outside: the console pushes a ramp for the
 * background and one for each sprite palette, out of whatever schemes it offers.
 * Until it does, this is the picture, so a DMG game that is handed nothing still
 * looks like a DMG. */
#define GREENSCALE { RC_RGB(19, 23, 1), RC_RGB(17, 21, 1), RC_RGB(6, 12, 6), RC_RGB(1, 7, 1) }

static bool     g_dmg;
static uint8_t  g_bgp[RC_DMG_SHADES];
static uint8_t  g_obp[RC_DMG_SPRITE_PALETTES][RC_SPRITE_PALETTE_COLORS];
static rc_color g_ramp[1 + RC_DMG_SPRITE_PALETTES][RC_DMG_SHADES] = {
    GREENSCALE,     /* the background's */
    GREENSCALE,     /* OBP0's */
    GREENSCALE      /* OBP1's */
};

static int shade(int s) { return s < 0 ? 0 : s > RC_DMG_SHADES - 1 ? RC_DMG_SHADES - 1 : s; }

static void set_ramp(rc_color *dst, const rc_color *src)
{
    int i;
    for (i = 0; i < RC_DMG_SHADES; i++) dst[i] = src[i];
}

void rc__dmg_mode_set(void) { g_dmg = true; }

bool rc_dmg(void) { return g_dmg; }

/* The power-on selectors: the plain ramp, pixel value n taking shade n. The colors
 * a shade stands for are the player's, so they are left as they are. */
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
    rc_color c[RC_DMG_SHADES];
    int i, p;

    if (!g_dmg) return;
    for (i = 0; i < RC_BG_PALETTE_COLORS; i++) c[i] = g_ramp[0][g_bgp[i]];
    rc__display_bg_colors(0, c);
    for (p = 0; p < RC_DMG_SPRITE_PALETTES; p++) {
        for (i = 0; i < RC_SPRITE_PALETTE_COLORS; i++) c[i] = g_ramp[1 + p][g_obp[p][i]];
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

void rc_dmg_bg_colors(const rc_color ramp[RC_DMG_SHADES])
{
    if (!g_dmg || !ramp) return;
    set_ramp(g_ramp[0], ramp);
    rc__dmg_apply();
}

void rc_dmg_sprite_colors(int palette, const rc_color ramp[RC_DMG_SHADES])
{
    if (!g_dmg || !ramp || palette < 0 || palette >= RC_DMG_SPRITE_PALETTES) return;
    set_ramp(g_ramp[1 + palette], ramp);
    rc__dmg_apply();
}
