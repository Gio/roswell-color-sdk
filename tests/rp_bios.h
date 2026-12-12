/* bios.h - the Roswell Color firmware's header, and the game's cartridge header.
 *
 * Each of the game's own files includes this first, in place of rc_dev.h.
 * USAGE.md describes the cartridge header and the calls below; GUIDE.md has
 * examples.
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
#define BIOS_GAME_YEAR      "2026"                      /* up to 8 */

/* A DMG game: uncomment to hold the game to the older machine inside the
 * console. */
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
 * given its own. */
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

/* The game's entry point, which the game defines. */
void rc_GameStart(void);

int bios_Scheme(void);

void bios_Again(void);

#endif /* BIOS_H */
