/* rctest.h - the test framework: a cartridge that checks every library
 * function against the result rc_dev.h documents.
 *
 * The test program is a cartridge without the BIOS's boot. rctest.c has main():
 * it starts the console as the cartridge header says (rpc_bios.h for the color
 * build, rp_bios.h with -DRCT_DMG for the DMG build), and then runs every suite,
 * one after the other, from its own frame function. At the end it prints a
 * report, turns the screen green (all passed) or red, and exits with 0 or 1.
 *
 * A SUITE is a function that the framework calls once per frame with Step 0, 1,
 * 2 and so on, until it returns false, meaning it has no such step:
 *
 *     bool test_Thing(int Step)
 *     {
 *         switch (Step) {
 *         case 0:
 *             GROUP("what this part checks");
 *             rc_SpriteSet(0, 0, 0, 0, 0);        // set something up...
 *             break;
 *         case 1:
 *             CHECK_COLOR(rc_DebugPixel(0, 0), RED);  // ...see it a frame later
 *             break;
 *         default:
 *             return false;
 *         }
 *         return true;
 *     }
 *
 * Each step runs inside a frame of the console, so the library behaves as it
 * does for a game. Before a suite's step 0 the framework resets the console, so
 * every suite starts from power-on at frame 0. A frame's picture and audio are
 * made after its frame function, and input is polled before it, so what one step
 * sets up, the next step sees:
 *   - rc_DebugPixel() and rc_DebugAudio() read the frame before this one.
 *   - rc_InputFeed() counts from the next frame's poll.
 *   - rc_FrameCount() is the number of frames completed, so 0 at step 0.
 *
 * The program is built with RC_DEBUG, so the rc_Debug* functions return real
 * data, and calls the suites make out of range on purpose print warnings.
 */
#ifndef RCTEST_H
#define RCTEST_H

#ifdef RCT_DMG
#include "rp_bios.h"
#else
#include "rpc_bios.h"
#endif

#ifndef RC_DEBUG
#error "The tests read the console through the rc_Debug* functions: build with -DRC_DEBUG."
#endif

#include <stdio.h>
#include <string.h>

/* --- Suites -------------------------------------------------------------- */

/* One step of a suite; false when there is no such step. */
typedef bool (*rct_SuiteFn)(int Step);

bool test_Dmg(int Step);            /* test_dmg.c */
bool test_Core(int Step);           /* test_core.c */
bool test_Rng(int Step);            /* test_rng.c */
bool test_Tiles(int Step);          /* test_tiles.c */
bool test_Map(int Step);            /* test_map.c */
bool test_Sprites(int Step);        /* test_sprites.c */
bool test_Audio(int Step);          /* test_audio.c */
bool test_Music(int Step);          /* test_music.c */
bool test_Input(int Step);          /* test_input.c */
bool test_Save(int Step);           /* test_save.c */
bool test_Debug(int Step);          /* test_debug.c */

/* The framework's frame function. A suite that installs a frame function of its
 * own with rc_Run() hands the frames back with rc_Run(rct_Frame, NULL); its
 * next step runs on the frame after that. */
void rct_Frame(void *User);

/* Runs the suite's next step Frames frames after this one, rather than on the
 * next frame, for whatever takes time: a note's length, an envelope, a song. */
void rct_NextIn(int Frames);

/* --- Checks -------------------------------------------------------------- */

/* GROUP names the part of a suite that follows. Each CHECK counts one result
 * and prints the file, line and values when it fails. */
#define GROUP(Name)             rct_Group(Name)
#define CHECK(Cond)             rct_Check((Cond) ? true : false, __FILE__, __LINE__, #Cond)
#define CHECK_EQ(Got, Want) \
    rct_CheckEq((long long)(Got), (long long)(Want), __FILE__, __LINE__, #Got " == " #Want)
#define CHECK_COLOR(Got, Want) \
    rct_CheckColor((rc_Color)(Got), (rc_Color)(Want), __FILE__, __LINE__, #Got " == " #Want)

void rct_Group(const char *Name);
void rct_Check(bool Ok, const char *File, int Line, const char *Text);
void rct_CheckEq(long long Got, long long Want, const char *File, int Line, const char *Text);
void rct_CheckColor(rc_Color Got, rc_Color Want, const char *File, int Line, const char *Text);

/* --- Helpers ------------------------------------------------------------- */

/* Fills a tile's 16 bytes: every pixel Value, or every pixel 0 but one at
 * (x, y). A single dot is what tells a flip or an off-by-one apart. */
void rct_SolidTile(uint8_t Out[RC_TILE_BYTES], int Value);
void rct_DotTile(uint8_t Out[RC_TILE_BYTES], int x, int y, int Value);

/* A map cell. */
rc_MapEntry rct_Cell(int Tile, int Attr);

/* Makes the background's pixel values 0..3 show Colors[0..3], in either build:
 * background palette 0 in a color game, the background ramp in a DMG game. */
void rct_BgColors(const rc_Color Colors[RC_BG_PALETTE_COLORS]);

/* Makes sprite pixel values 1..3 of palette 0 or 1 show Colors[0..2], in either
 * build: a sprite palette in a color game, that palette's ramp in a DMG game. */
void rct_SpriteColors(int Palette, const rc_Color Colors[RC_SPRITE_PALETTE_COLORS]);

/* The loudest sample, as a magnitude, and the mean of one side (0 left, 1 right)
 * of the last frame's audio. */
int rct_Peak(int Side);
int rct_Mean(int Side);

/* The browser's storage, reached from outside the console the way a catalog
 * or another program on the site could. Saves are kept as rc.save.<uuid>. */
void rct_StorageRemove(const char *Uuid);
void rct_StorageWrite(const char *Uuid, const char *Text);
int  rct_StorageRead(const char *Uuid, char *Out, int Size);   /* length, or -1 */
void rct_StorageRefuse(bool Refuse);    /* true: every write fails, as when full */

#endif /* RCTEST_H */
