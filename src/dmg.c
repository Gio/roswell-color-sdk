/* dmg.c - DMG mode: the shade selectors, and the schemes they resolve through. */

#include "internal.h"

/* The palettes a scheme draws its ramps from, lightest shade first, in the same
 * 15-bit format as rc_color. The numbered ones are the Game Boy Color's own, at
 * the index its boot ROM holds each of them. */
enum {
    P_GREENSCALE,
    P_0, P_1, P_2, P_3, P_4, P_5, P_6, P_12, P_18, P_24, P_27, P_28, P_29,
    P_COUNT
};

static const rc_color POOL[][RC_DMG_SHADES] = {
    /* The DMG's own screen: 9BBC0F 8BAC0F 306230 0F380F */
    { RC_RGB(19, 23, 1), RC_RGB(17, 21, 1), RC_RGB(6, 12, 6), RC_RGB(1, 7, 1) },
    { 0x7FFF, 0x32BF, 0x00D0, 0x0000 },     /*  0 */
    { 0x639F, 0x4279, 0x15B0, 0x04CB },     /*  1 */
    { 0x7FFF, 0x6E31, 0x454A, 0x0000 },     /*  2 */
    { 0x7FFF, 0x1BEF, 0x0200, 0x0000 },     /*  3 */
    { 0x7FFF, 0x421F, 0x1CF2, 0x0000 },     /*  4 */
    { 0x7FFF, 0x5294, 0x294A, 0x0000 },     /*  5 */
    { 0x7FFF, 0x03FF, 0x012F, 0x0000 },     /*  6 */
    { 0x53FF, 0x4A5F, 0x7E52, 0x0000 },     /* 12 */
    { 0x7FFF, 0x03EA, 0x011F, 0x0000 },     /* 18 */
    { 0x7FFF, 0x03FF, 0x001F, 0x0000 },     /* 24 */
    { 0x0000, 0x4200, 0x037F, 0x7FFF },     /* 27 */
    { 0x7FFF, 0x7E8C, 0x7C00, 0x0000 },     /* 28 */
    { 0x7FFF, 0x1BEF, 0x6180, 0x0000 }      /* 29 */
};

/* A scheme is three of those: the background and the two sprite palettes. The
 * twelve are what a Game Boy Color picked from the buttons held at boot. */
typedef struct { uint8_t bg, obp0, obp1; } scheme_t;

static const scheme_t SCHEMES[] = {
    { P_GREENSCALE, P_GREENSCALE, P_GREENSCALE },   /* GREENSCALE          */
    { P_0,  P_0,  P_0  },                           /* BROWN      Up       */
    { P_4,  P_3,  P_28 },                           /* RED        Up + A   */
    { P_1,  P_0,  P_0  },                           /* DARK_BROWN Up + B   */
    { P_12, P_12, P_12 },                           /* PASTEL     Down     */
    { P_24, P_24, P_24 },                           /* ORANGE     Down + A */
    { P_6,  P_28, P_3  },                           /* YELLOW     Down + B */
    { P_28, P_4,  P_3  },                           /* BLUE       Left     */
    { P_2,  P_4,  P_0  },                           /* DARK_BLUE  Left + A */
    { P_5,  P_5,  P_5  },                           /* GREY       Left + B */
    { P_18, P_18, P_18 },                           /* GREEN      Right    */
    { P_29, P_4,  P_4  },                           /* DARK_GREEN Right + A*/
    { P_27, P_27, P_27 }                            /* INVERTED   Right + B*/
};

/* Both tables have to match the names in rc_dev.h: a short one would leave a
 * scheme silently black. These fail the build instead. */
typedef char rc__pool_is_whole[sizeof POOL / sizeof POOL[0] == P_COUNT ? 1 : -1];
typedef char rc__schemes_are_whole[sizeof SCHEMES / sizeof SCHEMES[0] == RC_DMG_SCHEMES ? 1 : -1];

static bool    g_dmg;
static int     g_scheme;        /* RC_DMG_GREENSCALE is 0, so a program starts there */
static uint8_t g_bgp[RC_DMG_SHADES];
static uint8_t g_obp[RC_DMG_SPRITE_PALETTES][RC_SPRITE_PALETTE_COLORS];

static int shade(int s) { return s < 0 ? 0 : s > RC_DMG_SHADES - 1 ? RC_DMG_SHADES - 1 : s; }

/* One of a scheme's three ramps: 0 the background, 1 and 2 the sprite palettes. */
static const rc_color *ramp(int scheme, int which)
{
    const scheme_t *s = &SCHEMES[scheme];
    return POOL[which == 0 ? s->bg : which == 1 ? s->obp0 : s->obp1];
}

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
    const rc_color *r;
    rc_color c[RC_DMG_SHADES];
    int i, p;

    if (!g_dmg) return;
    r = ramp(g_scheme, 0);
    for (i = 0; i < RC_BG_PALETTE_COLORS; i++) c[i] = r[g_bgp[i]];
    rc__display_bg_colors(0, c);
    for (p = 0; p < RC_DMG_SPRITE_PALETTES; p++) {
        r = ramp(g_scheme, 1 + p);
        for (i = 0; i < RC_SPRITE_PALETTE_COLORS; i++) c[i] = r[g_obp[p][i]];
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
    const rc_color *r;
    int i;
    if (!out || scheme < 0 || scheme >= RC_DMG_SCHEMES || which < 0 || which > 2) return;
    r = ramp(scheme, which);
    for (i = 0; i < RC_DMG_SHADES; i++) out[i] = r[i];
}
