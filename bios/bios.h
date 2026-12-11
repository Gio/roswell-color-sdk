/* bios.h - the Roswell Color boot sequence.
 *
 * The console's logo, and the scheme picker a DMG game is shown through. It is
 * built into the game rather than into the library, because what a shade looks
 * like is the console's business and the schemes live in the art project:
 *
 *     static void Apply(int k)            // push the scheme the player is on
 *     {
 *         rc_DmgBgColors(ART_DMG_SCHEMES[k].Bg);
 *         rc_DmgSpriteColors(0, ART_DMG_SCHEMES[k].Obp0);
 *         rc_DmgSpriteColors(1, ART_DMG_SCHEMES[k].Obp1);
 *     }
 *
 *     static void Frame(void *User)
 *     {
 *         if (bios_Frame(ART_DMG_SCHEME_COUNT, Apply)) return;    // booting
 *         ...the game...
 *     }
 *
 * A color game has no scheme to pick, so it passes nothing: bios_Frame(0, NULL).
 * The boot sequence ends with rc_Reset(), so the game starts from a clean console
 * at frame 0 - and a reset keeps the colors, which are the player's.
 *
 * The BIOS is what a game reaches the library through, so this is the game's
 * header: each of the game's own files includes it first, in place of rc_dev.h,
 * which it includes after the cartridge header below. The data files the editors
 * write include rc_dev.h themselves; nothing in them differs between a DMG game
 * and a color one.
 */
#ifndef BIOS_H
#define BIOS_H

#ifdef RC_DEV_H
#error "Include bios.h before rc_dev.h (or in its place): it decides what kind of game this is."
#endif

/* --- The cartridge header ------------------------------------------------ */

/* A DMG game: uncomment to hold the game to the older machine inside the
 * console. See rc_dev.h section 13. */
// #define RC_DMG

/* The game's save: its name and the key that writes it. Make the UUID once, when
 * the game is made (uuidgen, or Python's uuid.uuid4()), and never change it, or
 * the game loses its save. It is public: other games read the save's metadata by
 * it. The key is the game's own; pick any two bytes. The all-zero UUID here is a
 * placeholder that rc_SaveOpen() refuses, so a game saves nothing until it is
 * given its own. See rc_dev.h section 14. */
#define BIOS_GAME_UUID      "00000000-0000-0000-0000-000000000000"
#define BIOS_GAME_KEY       0x0000

/* The size of the game's save RAM, in bytes. Leave exactly one line uncommented,
 * and pass it when opening the save:
 * rc_SaveOpen(BIOS_GAME_UUID, BIOS_GAME_KEY, BIOS_SAVE_SIZE). */
// #define BIOS_SAVE_SIZE   4096        /*   4 KB */
#define BIOS_SAVE_SIZE      8192        /*   8 KB */
// #define BIOS_SAVE_SIZE  16384        /*  16 KB */
// #define BIOS_SAVE_SIZE  32768        /*  32 KB */
// #define BIOS_SAVE_SIZE  65536        /*  64 KB */
// #define BIOS_SAVE_SIZE 131072        /* 128 KB */

/* ------------------------------------------------------------------------- */

#include "rc_dev.h"

/* Pushes the colors of scheme k, 0..SchemeCount-1. The boot sequence calls it
 * once at the start and again each time the player cycles, so the logo is shown
 * in the scheme being picked. */
typedef void (*bios_SchemeFn)(int Scheme);

/* One frame of the boot sequence: draws it and reads the picker. True while it
 * owns the frame, false once it has handed over. Call it first in your frame
 * function, with the same arguments every frame, and return while it is true.
 * SchemeCount 0 or 1, or Apply NULL, means no picker. */
bool bios_Frame(int SchemeCount, bios_SchemeFn Apply);

/* The scheme the player left it on. */
int bios_Scheme(void);

/* Runs it again from the top, for a test or a soft reset. */
void bios_Again(void);

#endif /* BIOS_H */
