/* bios.h - the Roswell Color boot sequence.
 *
 * The console's logo, and the scheme picker a DMG game is shown through. It is
 * built into the game rather than into the library, because what a shade looks
 * like is the console's business and the schemes live in the art project:
 *
 *     static void apply(int k)            // push the scheme the player is on
 *     {
 *         rc_dmg_bg_colors(ART_DMG_SCHEMES[k].bg);
 *         rc_dmg_sprite_colors(0, ART_DMG_SCHEMES[k].obp0);
 *         rc_dmg_sprite_colors(1, ART_DMG_SCHEMES[k].obp1);
 *     }
 *
 *     static void frame(void *user)
 *     {
 *         if (bios_frame(ART_DMG_SCHEME_COUNT, apply)) return;    // booting
 *         ...the game...
 *     }
 *
 * A color game has no scheme to pick, so it passes nothing: bios_frame(0, NULL).
 * The boot sequence ends with rc_reset(), so the game starts from a clean console
 * at frame 0 - and a reset keeps the colors, which are the player's.
 */
#ifndef BIOS_H
#define BIOS_H

#include "rc_dev.h"

/* Pushes the colors of scheme k, 0..scheme_count-1. The boot sequence calls it
 * once at the start and again each time the player cycles, so the logo is shown
 * in the scheme being picked. */
typedef void (*bios_scheme_fn)(int scheme);

/* One frame of the boot sequence: draws it and reads the picker. True while it
 * owns the frame, false once it has handed over. Call it first in your frame
 * function, with the same arguments every frame, and return while it is true.
 * scheme_count 0 or 1, or apply NULL, means no picker. */
bool bios_frame(int scheme_count, bios_scheme_fn apply);

/* The scheme the player left it on. */
int bios_scheme(void);

/* Runs it again from the top, for a test or a soft reset. */
void bios_again(void);

#endif /* BIOS_H */
