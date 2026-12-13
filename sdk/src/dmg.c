/* dmg.c - DMG mode: the shade selectors, and the colors they stand for. */

#include "internal.h"

/* The DMG's own screen: 9BBC0F 8BAC0F 306230 0F380F. A DMG game names no color, so
 * what a shade looks like comes from outside: the console pushes a ramp for the
 * background and one for each sprite palette, out of whatever schemes it offers.
 * Until it does, this is the picture, so a DMG game that is handed nothing still
 * looks like a DMG. */
#define GREENSCALE { RC_RGB(19, 23, 1), RC_RGB(17, 21, 1), RC_RGB(6, 12, 6), RC_RGB(1, 7, 1) }

static bool     Dmg;
static uint8_t  Bgp[RC_DMG_SHADES];
static uint8_t  Obp[RC_DMG_SPRITE_PALETTES][RC_SPRITE_PALETTE_COLORS];
static rc_Color Ramps[1 + RC_DMG_SPRITE_PALETTES][RC_DMG_SHADES] = {
    GREENSCALE,     /* the background's */
    GREENSCALE,     /* OBP0's */
    GREENSCALE      /* OBP1's */
};

static int Shade(int s) { return s < 0 ? 0 : s > RC_DMG_SHADES - 1 ? RC_DMG_SHADES - 1 : s; }

static void SetRamp(rc_Color *Dst, const rc_Color *Src)
{
    int i;
    for (i = 0; i < RC_DMG_SHADES; i++) Dst[i] = Src[i];
}

void rc__DmgModeSet(void) { Dmg = true; }

bool rc_Dmg(void) { return Dmg; }

/* The power-on selectors: the plain ramp, pixel value n taking shade n. The colors
 * a shade stands for are the player's, so they are left as they are. */
void rc__DmgReset(void)
{
    int i, p;
    for (i = 0; i < RC_DMG_SHADES; i++) Bgp[i] = (uint8_t)i;
    for (p = 0; p < RC_DMG_SPRITE_PALETTES; p++)
        for (i = 0; i < RC_SPRITE_PALETTE_COLORS; i++) Obp[p][i] = (uint8_t)(i + 1);
}

/* Resolves the selectors into the palettes the compositor reads. */
void rc__DmgApply(void)
{
    rc_Color c[RC_DMG_SHADES];
    int i, p;

    if (!Dmg) return;
    for (i = 0; i < RC_BG_PALETTE_COLORS; i++) c[i] = Ramps[0][Bgp[i]];
    rc__DisplayBgColors(0, c);
    for (p = 0; p < RC_DMG_SPRITE_PALETTES; p++) {
        for (i = 0; i < RC_SPRITE_PALETTE_COLORS; i++) c[i] = Ramps[1 + p][Obp[p][i]];
        rc__DisplaySpriteColors(p, c);
    }
}

void rc_DmgBgShades(int S0, int S1, int S2, int S3)
{
    if (!Dmg) return;
    Bgp[0] = (uint8_t)Shade(S0);
    Bgp[1] = (uint8_t)Shade(S1);
    Bgp[2] = (uint8_t)Shade(S2);
    Bgp[3] = (uint8_t)Shade(S3);
    rc__DmgApply();
}

void rc_DmgSpriteShades(int Palette, int S1, int S2, int S3)
{
    if (!Dmg || Palette < 0 || Palette >= RC_DMG_SPRITE_PALETTES) return;
    Obp[Palette][0] = (uint8_t)Shade(S1);
    Obp[Palette][1] = (uint8_t)Shade(S2);
    Obp[Palette][2] = (uint8_t)Shade(S3);
    rc__DmgApply();
}

void bios__DmgBgColors(const rc_Color Ramp[RC_DMG_SHADES])
{
    if (!Dmg || !Ramp) return;
    SetRamp(Ramps[0], Ramp);
    rc__DmgApply();
}

void bios__DmgSpriteColors(int Palette, const rc_Color Ramp[RC_DMG_SHADES])
{
    if (!Dmg || !Ramp || Palette < 0 || Palette >= RC_DMG_SPRITE_PALETTES) return;
    SetRamp(Ramps[1 + Palette], Ramp);
    rc__DmgApply();
}
