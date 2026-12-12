/* bios.h - the Roswell Color firmware: power-on, the boot sequence, and the
 * hand-over to the game.
 *
 * The BIOS is the console's own program, built into the game rather than into
 * the library. It has main(). It starts the console as the cartridge header
 * below says, shows the console's logo, lets a DMG game's player pick a color
 * scheme, opens the game's save, and then hands over by calling the game's one
 * entry point:
 *
 *     void rc_GameStart(void)
 *     {
 *         ...set the console up for the game...
 *         rc_Run(Frame, NULL);        // the game's frame function, from the next frame
 *     }
 *
 * rc_GameStart() runs inside a frame, on a clean console at frame 0, with the
 * save open. From then on the game owns every frame; the BIOS does nothing more
 * unless the game calls bios_Again(). See rc_dev.h section 4.
 *
 * The BIOS is what a game reaches the library through, so this is the game's
 * header: each of the game's own files includes it first, in place of rc_dev.h,
 * which it includes after the cartridge header below. The data files the
 * editors write include rc_dev.h themselves; nothing in them differs between a
 * DMG game and a color one.
 */
#ifndef BIOS_H
#define BIOS_H

#ifdef RC_DEV_H
#error "Include bios.h before rc_dev.h (or in its place): the cartridge header decides what kind of game this is."
#endif

/* --- The cartridge header ------------------------------------------------ */

/* The test cartridge, DMG build. This file is a copy of the SDK's bios.h with
 * this block filled in; tests/GNUmakefile checks that everything outside the
 * block still matches the SDK's copy. */

/* The game, in printable ASCII. The console writes these four into the game's
 * save, where a catalog of saves reads them; longer text does not build. */
#define BIOS_GAME_TITLE     "Roswell Color DMG tests"   /* up to 63 characters */
#define BIOS_GAME_VERSION   "2.0.0"                     /* up to 15 */
#define BIOS_GAME_COMPANY   "Roswell Color SDK"         /* up to 31 */
#define BIOS_GAME_YEAR      "2026"                      /* up to 4 */

/* A DMG game: uncomment to hold the game to the older machine inside the
 * console. See rc_dev.h section 13. */
#define RC_DMG

/* A DMG game's color schemes, which the player picks from while the logo is up,
 * as tools/arted.py exports them to art.h. Leave them out and a DMG game is
 * shown on the DMG's own green screen. A color game names its own colors and
 * leaves these commented out. */
// #define BIOS_SCHEMES        ART_DMG_SCHEMES
// #define BIOS_SCHEME_COUNT   ART_DMG_SCHEME_COUNT

/* The game's save: its name and the key that writes it. Make the UUID once, when
 * the game is made (uuidgen, or Python's uuid.uuid4()), and never change it, or
 * the game loses its save. It is public: other games read the save's metadata by
 * it. The key is the game's own; pick any two bytes. The all-zero UUID here is a
 * placeholder that the console refuses, so a game saves nothing until it is
 * given its own. See rc_dev.h section 14. */
#define BIOS_GAME_UUID      "61f590fe-52f9-4584-90de-ae5514c940b6"
#define BIOS_GAME_KEY       0x7E57

/* The size of the game's save RAM, in bytes. Leave exactly one line
 * uncommented. A save of size 0 has no save RAM: it holds only what the console
 * writes into every save, so the game still shows up in a catalog. */
// #define BIOS_SAVE_SIZE      0        /*   none */
// #define BIOS_SAVE_SIZE   4096        /*   4 KB */
#define BIOS_SAVE_SIZE      8192        /*   8 KB */
// #define BIOS_SAVE_SIZE  16384        /*  16 KB */
// #define BIOS_SAVE_SIZE  32768        /*  32 KB */
// #define BIOS_SAVE_SIZE  65536        /*  64 KB */
// #define BIOS_SAVE_SIZE 131072        /* 128 KB */

/* ------------------------------------------------------------------------- */

#if defined(BIOS_SCHEMES) != defined(BIOS_SCHEME_COUNT)
#error "The cartridge header defines one of BIOS_SCHEMES and BIOS_SCHEME_COUNT: define both, or neither."
#endif

#include "rc_dev.h"

/* A DMG game's schemes live in its art. */
#if defined(RC_DMG) && defined(BIOS_SCHEMES)
#include "art.h"
#endif

/* The game's entry point, which the game defines. The BIOS calls it once the
 * boot sequence is over, and again after each bios_Again(). */
void rc_GameStart(void);

/* The scheme the player left a DMG game on: an index into BIOS_SCHEMES, 0 for a
 * game with none. */
int bios_Scheme(void);

/* A soft reset. From the next frame the BIOS takes the frames back, runs the
 * boot sequence from the top, opens the save again - which drops what the game
 * had not committed - and calls rc_GameStart() again. */
void bios_Again(void);

#endif /* BIOS_H */
