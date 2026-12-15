/* bios.h - the firmware's header and the game's cartridge header.
 * Each of the game's files includes it first, in place of rc_dev.h.
 */
#ifndef BIOS_H
#define BIOS_H

#ifdef RC_DEV_H
#error "Include bios.h before rc_dev.h (or in its place): the cartridge header decides what kind of game this is."
#endif

/* --- The cartridge header ------------------------------------------------ */

/* Printable ASCII, written into the save. Longer text does not build. */
#define BIOS_GAME_TITLE     "My game"           /* up to 63 characters */
#define BIOS_GAME_VERSION   "1.0"               /* up to 15 */
#define BIOS_GAME_COMPANY   "My company"        /* up to 31 */
#define BIOS_GAME_YEAR      "2026"              /* up to 8 */

/* Uncomment for a DMG game. */
// #define RC_DMG

/* A DMG game's schemes, declared in art.h. Define both or neither. */
// #define BIOS_SCHEMES        ART_DMG_SCHEMES
// #define BIOS_SCHEME_COUNT   ART_DMG_SCHEME_COUNT

/* The save's name and key. The all-zero UUID is refused. */
#define BIOS_GAME_UUID      "00000000-0000-0000-0000-000000000000"
#define BIOS_GAME_KEY       0x0000

/* Save RAM, in bytes: uncomment one. */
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

#if defined(RC_DMG) && defined(BIOS_SCHEMES)
#include "art.h"
#endif

/* Defined by the game. */
void rc_GameStart(void);

int bios_Scheme(void);

void bios_Again(void);

#endif /* BIOS_H */
