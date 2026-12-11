/*
 * rc_dev.h - Roswell Color SDK public API (v1.1.0)
 *
 * Roswell Color is a browser-based fantasy console inspired by the GameBoy Color.
 * It does not emulate hardware: games call the functions below.
 *
 * This header is the complete reference. You should not need to read the SDK's
 * source to use it.
 *
 * CONTENTS
 *    1. Quick start
 *    2. Rules that apply everywhere
 *    3. Limits
 *    4. Console lifecycle and the frame
 *    5. Colors and palettes
 *    6. Tiles and tile banks
 *    7. Background and window
 *    8. Sprites
 *    9. Audio
 *   10. Controls
 *   11. Asset data formats
 *   12. Random numbers
 *   13. DMG mode
 *   14. Saves
 *   15. Debug
 *
 * ---------------------------------------------------------------------------
 * 1. QUICK START
 * ---------------------------------------------------------------------------
 *
 *     #include "bios.h"            // the game's header; it includes this one
 *
 *     static const uint8_t Art[16] = { 0xFF,0x00, 0x81,0x7E, 0x81,0x7E, 0x81,0x7E,
 *                                      0x81,0x7E, 0x81,0x7E, 0x81,0x7E, 0xFF,0x00 };
 *     static int Px;
 *
 *     static void Frame(void *User) {
 *         (void)User;
 *         if (rc_Held(RC_BTN_LEFT))  Px--;
 *         if (rc_Held(RC_BTN_RIGHT)) Px++;
 *         rc_SpriteMove(0, Px, 68);
 *     }
 *
 *     void rc_GameStart(void) {       // the BIOS calls this once it has booted
 *         static const int BankSizes[1] = { 16 };
 *         static const rc_Color Colors[3] = {
 *             RC_RGB(31,31,31), RC_RGB(31,0,0), RC_RGB(0,0,0) };
 *
 *         Px = 76;
 *         rc_BanksSetup(BankSizes, 1);
 *         rc_BankLoad(0, 0, Art, 1);
 *         rc_SpriteBind(0, 0, 0);
 *         rc_SpritePalette(0, Colors);
 *         rc_SpriteSet(0, Px, 68, 0, RC_SPRITE_PALETTE(0));
 *         rc_Run(Frame, NULL);        // the game takes the frames from here
 *     }
 *
 * A game has no main(): the BIOS, in bios/, has it. It starts the console as
 * the game's cartridge header says, runs the boot sequence, opens the game's
 * save, and hands over by calling rc_GameStart() (section 4).
 *
 * A game includes bios/bios.h in place of this header: its cartridge header
 * says whether the game is a DMG game (section 13), gives its title, and names
 * its save, the save's key and how much save RAM it has (section 14). See
 * bios/README.md.
 *
 * To build, run make at the project root. The project's Makefile lists its
 * targets. It compiles src/ with Emscripten (emcc) and writes the page, its
 * .js and its .wasm to build/. Open the page through a local web server
 * (`make host`). Programs are compiled as strict C99 (-std=c99), where
 * Emscripten's EM_ASM macro is unavailable. Use EM_JS instead if you need it.
 *
 * ---------------------------------------------------------------------------
 * 2. RULES THAT APPLY EVERYWHERE
 * ---------------------------------------------------------------------------
 *
 * Retained mode. A game sets up tiles, palettes, maps and sprites, then changes
 * only what moves. Everything stays in place until changed. There is no
 * per-frame draw call.
 *
 * No error codes. Like the hardware, the SDK never fails a call:
 *   - An out-of-range INDEX (a sprite, palette, bank, channel, map cell...)
 *     makes the call do nothing.
 *   - An out-of-range VALUE (a volume, period, length...) is clamped to the
 *     nearest legal value.
 *   - A block that only partly fits (tiles into a bank, a map onto a layer)
 *     copies the part that fits.
 * With RC_DEBUG defined, each of these also prints a warning naming your source
 * file and line. See section 15.
 *
 * Coordinates. The screen origin (0,0) is the top-left pixel. X grows right and
 * Y grows down.
 *
 * Threads. The SDK is single-threaded. Call it only from the main thread.
 */

#ifndef RC_DEV_H
#define RC_DEV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---------------------------------------------------------------------------
 * 3. LIMITS
 * ------------------------------------------------------------------------- */

/* Display */
#define RC_SCREEN_WIDTH            160  /* pixels */
#define RC_SCREEN_HEIGHT           144  /* pixels, also the number of scanlines */
#define RC_FRAME_RATE               60  /* frames per second, exactly */

/* Color */
#define RC_CHANNEL_MAX              31  /* 5 bits (32 levels) per R, G, B */
#define RC_TOTAL_COLORS          32768  /* 15-bit RGB */
#define RC_BG_PALETTES               8
#define RC_BG_PALETTE_COLORS         4
#define RC_SPRITE_PALETTES           8
#define RC_SPRITE_PALETTE_COLORS     3  /* plus color 0, always transparent */
#define RC_MAX_SCREEN_COLORS        56  /* 8*4 background + 8*3 sprite */

/* Tiles */
#define RC_TILE_PIXELS               8  /* tiles are 8x8 */
#define RC_TILE_BYTES               16  /* 2 bits per pixel */
#define RC_MAX_TILES               768  /* tiles held by all banks together (12 KB) */
#define RC_MAX_BANKS               768  /* a bank holds at least one tile */
#define RC_BIND_SLOTS                2  /* banks selectable per layer group */
#define RC_SLOT_TILES              256  /* tile indexes per slot */
#define RC_MAX_BG_TILES            512  /* background + window, at once */
#define RC_MAX_SPRITE_TILES        512  /* sprites, at once */

/* Background and window */
#define RC_MAP_SIZE                 32  /* maps are 32x32 tiles (256x256 px) */

/* Sprites */
#define RC_MAX_SPRITES              40  /* entries in the sprite table */
#define RC_MAX_SPRITES_PER_LINE     10

/* Audio */
#define RC_AUDIO_CHANNELS            4
#define RC_AUDIO_RATE            44100  /* Hz, fixed */
#define RC_AUDIO_FRAME_SAMPLES     735  /* stereo samples per frame (44100/60) */
#define RC_PERIOD_MAX             2047  /* 11 bits */
#define RC_VOLUME_MAX               15  /* 4 bits (16 levels) */
#define RC_ENV_PACE_MAX              7
#define RC_PULSE_LENGTH_MAX         64  /* also used by noise */
#define RC_NOISE_LENGTH_MAX         64
#define RC_WAVE_LENGTH_MAX         256
#define RC_SWEEP_PACE_MAX            7
#define RC_SWEEP_SHIFT_MAX           7
#define RC_NOISE_SHIFT_MAX          15
#define RC_NOISE_DIVISOR_MAX         7
#define RC_WAVE_SAMPLES             32  /* 4 bits each */
#define RC_WAVE_BYTES               16
#define RC_MASTER_MAX                7  /* 8 levels, level 0 is still audible */

/* Controls */
#define RC_BUTTON_COUNT              8

/* Saves (section 14) */
#define RC_SAVE_SIZE_MIN          4096  /* bytes of save RAM: 0, or a power of two */
#define RC_SAVE_SIZE_MAX        131072
#define RC_SAVE_META_ENTRIES        32  /* metadata entries in a save */
#define RC_SAVE_META_BYTES        1024  /* their values, all together */
#define RC_SAVE_NAME_MAX            31  /* characters in an entry's name */
#define RC_SAVE_RESERVED_ENTRIES     6  /* of those entries, the console's own */
#define RC_SAVE_RESERVED_BYTES     152  /* of those bytes, kept for the console's */
#define RC_SAVE_TITLE_MAX           63  /* characters in the console's entries */
#define RC_SAVE_VERSION_MAX         15
#define RC_SAVE_COMPANY_MAX         31
#define RC_SAVE_YEAR_CHARS           4

/* DMG mode (section 13): what a DMG game reaches of the same machine.
 * 384 tiles of data (6 KB) plus two 32x32 maps of tile indexes alone (2 KB)
 * is 8 KB, which is one of the console's two VRAM banks. */
#define RC_DMG_MAX_TILES           384
#define RC_DMG_MAX_BANKS           384
#define RC_DMG_BIND_SLOTS            1  /* slot 1 is the second VRAM bank */
#define RC_DMG_MAX_BG_TILES        256
#define RC_DMG_MAX_SPRITE_TILES    256
#define RC_DMG_BG_PALETTES           1  /* BGP */
#define RC_DMG_SPRITE_PALETTES       2  /* OBP0 and OBP1 */
#define RC_DMG_MAX_SCREEN_COLORS    10  /* 4 background + 3 + 3 sprite */
#define RC_DMG_SHADES                4  /* shade selectors 0..3 */

/* In a DMG build the shared names take the DMG values, so game code that
 * sizes its own arrays from RC_MAX_TILES and its like ports between the two
 * kinds of game unchanged. */
#ifdef RC_DMG
#undef  RC_MAX_TILES
#undef  RC_MAX_BANKS
#undef  RC_BIND_SLOTS
#undef  RC_MAX_BG_TILES
#undef  RC_MAX_SPRITE_TILES
#undef  RC_BG_PALETTES
#undef  RC_SPRITE_PALETTES
#undef  RC_MAX_SCREEN_COLORS
#define RC_MAX_TILES         RC_DMG_MAX_TILES
#define RC_MAX_BANKS         RC_DMG_MAX_BANKS
#define RC_BIND_SLOTS        RC_DMG_BIND_SLOTS
#define RC_MAX_BG_TILES      RC_DMG_MAX_BG_TILES
#define RC_MAX_SPRITE_TILES  RC_DMG_MAX_SPRITE_TILES
#define RC_BG_PALETTES       RC_DMG_BG_PALETTES
#define RC_SPRITE_PALETTES   RC_DMG_SPRITE_PALETTES
#define RC_MAX_SCREEN_COLORS RC_DMG_MAX_SCREEN_COLORS
#endif


/* ---------------------------------------------------------------------------
 * 4. CONSOLE LIFECYCLE AND THE FRAME
 * ---------------------------------------------------------------------------
 *
 * Power-on is the BIOS's, not the game's. The BIOS's main() starts the console
 * with bios__Init() or bios__DmgInit(), as the cartridge header says, and runs
 * the boot sequence in a frame function of its own. When the boot ends it resets
 * the console, opens the save (section 14), and hands over by calling the game's
 * one entry point:
 *
 *     void rc_GameStart(void);        // defined by the game, declared in bios.h
 *
 * rc_GameStart() is called once, from inside a frame, on a clean console at
 * frame 0. It sets the console up for the game - tiles, palettes, maps,
 * sprites, its own variables - and installs the game's frame function with
 * rc_Run(). From the next frame on the library calls that function, and the
 * BIOS has no part in the game. A soft reset (bios_Again() in bios.h) runs the
 * boot sequence again and calls rc_GameStart() again, so give the game's
 * variables their starting values there rather than where they are declared.
 *
 * One frame, in rc_Run():
 *   1. The 8 inputs are polled, once.
 *   2. Your frame function runs.
 *   3. The picture is composed from the retained state.
 *   4. Music advances one frame and 735 stereo audio samples are mixed.
 *   5. The picture is shown.
 *
 * rc_Run() runs game frames at exactly 60 per second on any monitor refresh
 * rate. If the browser falls behind it runs at most 4 frames to catch up, then
 * drops the remaining time. While the tab is hidden the browser stops calling
 * it, so the game and its audio pause.
 *
 * Display: the 160x144 picture is scaled by the largest whole number that fits
 * the window (never a fraction), centered, with black borders. The scale is
 * recalculated when the window is resized. If the window is smaller than
 * 160x144 the scale stays 1 and the picture is cropped.
 * ------------------------------------------------------------------------- */

/* A function called once per frame by rc_Run(). */
typedef void (*rc_FrameFn)(void *User);

/* FIRMWARE. Opens the display and audio output, then resets the console (see
 * rc_Reset). The BIOS calls it once, before anything else; a game never does.
 * Calling it again only resets the console. Title: browser tab title. NULL
 * means "Roswell Color". */
void bios__Init(const char *Title);

/* Returns every setting to its power-on state:
 *   no banks or tiles; all slots unbound; all palettes black; both maps filled
 *   with zero entries; scroll (0,0); window hidden at (0,0); all sprites hidden;
 *   sprite size 8x8; all channels stopped and panned to both sides; master
 *   volume 7 on both sides; Wave RAM zeroed; no music; no inputs held; input
 *   feed off; frame counter 0; the generator seeded with RC_SEED_DEFAULT;
 *   the DMG shade selectors back to 0,1,2,3; debug counters cleared.
 * The colors a DMG game's shades stand for are the player's, not the game's, and
 * are kept. So is the save: the open save and its working copy are untouched
 * (section 14). */
void rc_Reset(void);

/* Calls Frame(User) 60 times per second. Called from inside a frame - from
 * rc_GameStart() or from a frame function - it switches to Frame from the next
 * frame on and returns: that is how a game takes over the frames, and how it
 * changes frame functions later, say from a title screen to play. Called
 * outside a frame, which only the BIOS does, it starts the loop, and in the
 * browser never returns. Does nothing before the console is started, or given
 * NULL. */
void rc_Run(rc_FrameFn Frame, void *User);

/* Number of frames completed since the last reset. */
uint32_t rc_FrameCount(void);


/* ---------------------------------------------------------------------------
 * 5. COLORS AND PALETTES
 * ---------------------------------------------------------------------------
 *
 * A color is 15-bit RGB, stored as 0bbbbbgggggrrrrr. Build one with RC_RGB().
 * Bit 15 is ignored. On screen each 5-bit channel v becomes the 8-bit value
 * (v << 3) | (v >> 2), with no LCD color correction.
 * ------------------------------------------------------------------------- */

typedef uint16_t rc_Color;

/* Builds a color from channels 0..31. Higher bits of each channel are dropped. */
#define RC_RGB(r, g, b) \
    ((rc_Color)(((r) & 31) | (((g) & 31) << 5) | (((b) & 31) << 10)))

#define RC_COLOR_R(c) ((c) & 31)
#define RC_COLOR_G(c) (((c) >> 5) & 31)
#define RC_COLOR_B(c) (((c) >> 10) & 31)

/* Sets background palette 0..RC_BG_PALETTES-1 from 4 colors. Pixel values 0..3
 * use Colors[0..3]. A DMG game names no colors of its own, so this does
 * nothing in a DMG build: set shades instead (section 13). */
void rc_BgPalette(int Palette, const rc_Color Colors[RC_BG_PALETTE_COLORS]);

/* Sets sprite palette 0..RC_SPRITE_PALETTES-1 from 3 colors. Sprite pixel
 * values 1..3 use Colors[0..2]. Pixel value 0 is always transparent and has no
 * color. Does nothing in a DMG build (section 13). */
void rc_SpritePalette(int Palette, const rc_Color Colors[RC_SPRITE_PALETTE_COLORS]);


/* ---------------------------------------------------------------------------
 * 6. TILES AND TILE BANKS
 * ---------------------------------------------------------------------------
 *
 * A tile is 8x8 pixels with 4 possible values, stored in 16 bytes (see section
 * 11). Tiles live in BANKS. You choose how many banks there are and how big
 * each one is, up to RC_MAX_TILES (768) tiles in total.
 *
 * Banks are not drawn directly. The background/window group and the sprite
 * group each have 2 SLOTS. Binding a slot points it at up to 256 consecutive
 * tiles of a bank. A map entry or sprite then picks slot 0 or 1 plus a tile
 * index 0..255. So each group can reach at most 2 * 256 = 512 tiles at once,
 * and it cannot exceed that limit. Both groups may bind the same bank, which is
 * also the only way for both to reach 512 at once: 512 + 512 is more than the
 * 768 tiles that exist, so past 768 the two groups must share tiles.
 *
 * A tile index that lands past the end of its bank, or in an unbound slot,
 * draws as pixel value 0 (background color 0, or transparent for a sprite).
 *
 * Rebinding a slot takes effect on the next composed frame and is how a game
 * swaps art. It copies nothing.
 * ------------------------------------------------------------------------- */

/* Passing this as a bank to rc_BgBind/rc_SpriteBind unbinds the slot. */
#define RC_NO_BANK (-1)

/* Replaces the whole bank layout. Bank i gets Sizes[i] tiles. All tile data is
 * cleared to zero and all slots are unbound.
 * - More than RC_MAX_BANKS banks: the extra banks are not created.
 * - A negative size counts as 0.
 * - When the 768-tile pool runs out, that bank is cut to the tiles left and
 *   later banks get size 0.
 * Returns the number of banks created. Use rc_BankSize() to read actual sizes. */
int rc_BanksSetup(const int *Sizes, int Count);

/* Number of banks in the current layout. */
int rc_BankCount(void);

/* Actual size of a bank in tiles, or 0 if it doesn't exist. */
int rc_BankSize(int Bank);

/* Copies Count tiles (16 bytes each) into a bank, starting at tile First.
 * The data is copied, so it need not stay valid. Tiles past the end of the
 * bank are not copied. */
void rc_BankLoad(int Bank, int First, const uint8_t *Tiles, int Count);

/* Zeroes all tiles of a bank and marks them as not loaded. */
void rc_BankClear(int Bank);

/* Points background/window slot 0..1 at tiles First..First+255 of a bank. */
void rc_BgBind(int Slot, int Bank, int First);

/* Points sprite slot 0..1 at tiles First..First+255 of a bank. */
void rc_SpriteBind(int Slot, int Bank, int First);


/* ---------------------------------------------------------------------------
 * 7. BACKGROUND AND WINDOW
 * ---------------------------------------------------------------------------
 *
 * There are two layers, each a 32x32 map of tiles:
 *   RC_LAYER_BG      scrolls and wraps around at 256 pixels.
 *   RC_LAYER_WINDOW  does not scroll. It is drawn opaque over the background,
 *                    from its top-left position to the screen's bottom-right.
 *
 * Map entry attributes (combine with |):
 *   RC_MAP_PALETTE(n)  background palette 0..7
 *   RC_MAP_SLOT1       use slot 1 (default slot 0)
 *   RC_FLIP_X          mirror horizontally
 *   RC_FLIP_Y          mirror vertically
 *   RC_MAP_PRIORITY    this tile's pixel values 1..3 draw over all sprites
 *
 * In a DMG build the attribute byte does not exist. It is cleared as the cell
 * is written, so none of the bits above have any effect and rc_MapGet() reads
 * back attr 0. See section 13.
 * ------------------------------------------------------------------------- */

enum { RC_LAYER_BG = 0, RC_LAYER_WINDOW = 1 };

#define RC_MAP_PALETTE(n)  ((uint8_t)((n) & 7))
#define RC_MAP_SLOT1       0x08
#define RC_FLIP_X          0x20
#define RC_FLIP_Y          0x40
#define RC_MAP_PRIORITY    0x80

/* One map cell. */
typedef struct rc_MapEntry {
    uint8_t Tile;   /* tile index 0..255 within the chosen slot */
    uint8_t Attr;   /* attribute bits above */
} rc_MapEntry;

/* A rectangular map stored as Width*Height entries, row by row. See section 11. */
typedef struct rc_MapData {
    const rc_MapEntry *Entries;
    uint8_t Width;   /* 1..32 */
    uint8_t Height;  /* 1..32 */
} rc_MapData;

/* Sets one cell. x and y are 0..31. */
void rc_MapSet(int Layer, int x, int y, rc_MapEntry Entry);

/* Reads one cell. Out-of-range arguments return a zero entry. */
rc_MapEntry rc_MapGet(int Layer, int x, int y);

/* Sets every cell of a layer. */
void rc_MapFill(int Layer, rc_MapEntry Entry);

/* Copies a rectangular map onto a layer with its top-left at (x, y). Cells
 * outside the 32x32 map are not copied. */
void rc_MapLoad(int Layer, int x, int y, const rc_MapData *Map);

/* Sets the background scroll: the map pixel shown at the screen's top-left.
 * Values wrap around at 256, so any integer is valid. */
void rc_BgScroll(int x, int y);

/* Places the window's top-left corner on screen. x below -7 counts as -7, the
 * furthest left the hardware allows. A negative y shifts the window's content
 * up. A window with x >= 160 or y >= 144 is entirely off screen. */
void rc_WindowPosition(int x, int y);

/* Shows or hides the window. It starts hidden. */
void rc_WindowShow(bool Show);


/* ---------------------------------------------------------------------------
 * 8. SPRITES
 * ---------------------------------------------------------------------------
 *
 * The sprite table has 40 entries, indexes 0..39. A sprite's (x, y) is the
 * screen position of its top-left pixel and may be off screen.
 *
 * Going over a limit behaves like the hardware:
 *   - For each scanline the table is checked in order, and only the first 10
 *     visible sprites that cover that line are drawn. The rest are dropped on
 *     that line only.
 *   - Only the vertical position is checked, so a sprite that is off screen
 *     horizontally still uses one of the line's 10 places.
 *   - Hidden sprites never count.
 *   - Where sprites overlap, the one earlier in the table is on top.
 *
 * Priority against the background, per pixel:
 *   1. Find the earliest-in-table drawn sprite with a non-transparent pixel.
 *      Later sprites are ignored at this pixel, even if this one ends up behind
 *      the background.
 *   2. If the background/window pixel value is 0, the sprite is drawn.
 *   3. Otherwise, if the map entry has RC_MAP_PRIORITY or the sprite has
 *      RC_SPRITE_BEHIND, the background is drawn.
 *   4. Otherwise the sprite is drawn.
 *
 * Sprite attributes (combine with |):
 *   RC_SPRITE_PALETTE(n)  sprite palette 0..7
 *   RC_SPRITE_SLOT1       use slot 1 (default slot 0)
 *   RC_FLIP_X, RC_FLIP_Y  mirror the sprite
 *   RC_SPRITE_BEHIND      background pixel values 1..3 draw over this sprite
 *
 * In a DMG build a sprite keeps its flips and RC_SPRITE_BEHIND, but there is no
 * second bank and only two palettes, so RC_SPRITE_SLOT1 is dropped as the
 * sprite is written and the palette keeps its low bit alone: palette 5 becomes
 * palette 1. See section 13.
 *
 * In 8x16 mode a sprite uses two consecutive tiles. Bit 0 of its tile index is
 * ignored: the top half uses (tile & 0xFE) and the bottom half (tile | 0x01).
 * RC_FLIP_Y flips the whole 8x16 sprite, swapping the halves.
 * ------------------------------------------------------------------------- */

#define RC_SPRITE_PALETTE(n)  ((uint8_t)((n) & 7))
#define RC_SPRITE_SLOT1       0x08
#define RC_SPRITE_BEHIND      0x80

enum { RC_SPRITE_8X8 = 0, RC_SPRITE_8X16 = 1 };

/* Sets the size of ALL sprites: RC_SPRITE_8X8 or RC_SPRITE_8X16. */
void rc_SpriteSize(int Size);

/* Sets every field of a sprite and makes it visible. x and y are clamped to
 * -32768..32767. */
void rc_SpriteSet(int Sprite, int x, int y, uint8_t Tile, uint8_t Attr);

/* Changes one part of a sprite. These don't change whether it is visible. */
void rc_SpriteMove(int Sprite, int x, int y);
void rc_SpriteTile(int Sprite, uint8_t Tile);
void rc_SpriteAttr(int Sprite, uint8_t Attr);

/* Makes a sprite visible or hidden, keeping its other fields. */
void rc_SpriteShow(int Sprite, bool Show);

/* Hides all 40 sprites. */
void rc_SpritesHideAll(void);


/* ---------------------------------------------------------------------------
 * 9. AUDIO
 * ---------------------------------------------------------------------------
 *
 *   RC_CH1  Pulse with frequency sweep
 *   RC_CH2  Pulse
 *   RC_CH3  Wave (32 samples of 4 bits)
 *   RC_CH4  Noise (15-bit or 7-bit LFSR)
 *
 * Start a sound by filling an rc_Voice and calling rc_AudioPlay(). Unset fields
 * of a C99 designated initializer are zero. Each channel reads only its fields:
 *
 *   field         CH1 CH2 CH3 CH4  range and meaning
 *   Period         x   x   x       0..2047, higher is higher pitch
 *   Length         x   x   x   x   0 = play until stopped.
 *                                  1..64 (CH1,2,4) or 1..256 (CH3): plays for
 *                                  length/256 seconds, then stops
 *   Volume         x   x       x   0..15, starting volume
 *   EnvDir         x   x       x   RC_ENV_DOWN or RC_ENV_UP
 *   EnvPace        x   x       x   0 = no envelope. 1..7: volume changes by 1
 *                                  every pace/64 s, stopping at 0 or 15
 *   Duty           x   x           RC_DUTY_12, _25, _50, _75
 *   SweepPace      x               0 = no sweep. 1..7: a step every pace/128 s
 *   SweepDir       x               RC_SWEEP_UP or RC_SWEEP_DOWN
 *   SweepShift     x               0..7. Each step changes the period by
 *                                  period >> shift. 0 = no sweep
 *   WaveLevel              x       RC_WAVE_MUTE, _100, _50, _25
 *   NoiseWidth                 x   RC_NOISE_15BIT or RC_NOISE_7BIT
 *   NoiseShift                 x   0..15. 14 and 15 freeze the LFSR
 *   NoiseDivisor               x   0..7
 *
 * Pitch (the same as the hardware, in real Hz):
 *   CH1, CH2:  131072 / (2048 - period) Hz
 *   CH3:        65536 / (2048 - period) Hz
 *   CH4 LFSR clock: 262144 / (d * 2^NoiseShift) Hz, where d = NoiseDivisor,
 *   or d = 0.5 when NoiseDivisor is 0.
 *
 * Timing. Sound time is counted in 44.1 kHz samples, so durations are exact in
 * seconds and don't depend on the frame rate.
 *
 * A pulse or noise voice with volume 0 and RC_ENV_DOWN can never make sound, so
 * like the hardware it doesn't start, and any sound on that channel stops.
 *
 * A sweep step up that would pass period 2047 stops the channel. The check also
 * runs when the note starts and after each step.
 *
 * Mixing: each channel contributes equally. The panned sum is scaled by
 * (master + 1) / 8, so master level 0 is 1/8 volume, never silent. A DC-blocking
 * filter then removes the constant offset, as the hardware's output capacitor
 * does. Output is 16-bit stereo at 44.1 kHz; other device rates are resampled by
 * the browser.
 *
 * Browsers keep audio silent until the player interacts with the page. The SDK
 * starts it on the first key press, click, touch or gamepad button.
 * ------------------------------------------------------------------------- */

enum { RC_CH1 = 0, RC_CH2 = 1, RC_CH3 = 2, RC_CH4 = 3 };
enum { RC_DUTY_12 = 0, RC_DUTY_25 = 1, RC_DUTY_50 = 2, RC_DUTY_75 = 3 };
enum { RC_ENV_DOWN = 0, RC_ENV_UP = 1 };
enum { RC_SWEEP_UP = 0, RC_SWEEP_DOWN = 1 };
enum { RC_WAVE_MUTE = 0, RC_WAVE_100 = 1, RC_WAVE_50 = 2, RC_WAVE_25 = 3 };
enum { RC_NOISE_15BIT = 0, RC_NOISE_7BIT = 1 };
enum { RC_PAN_OFF = 0, RC_PAN_LEFT = 1, RC_PAN_RIGHT = 2, RC_PAN_BOTH = 3 };

/* A sound to play on a channel. See the table above. */
typedef struct rc_Voice {
    uint16_t Period;
    uint16_t Length;
    uint8_t  Volume;
    uint8_t  EnvDir;
    uint8_t  EnvPace;
    uint8_t  Duty;
    uint8_t  SweepPace;
    uint8_t  SweepDir;
    uint8_t  SweepShift;
    uint8_t  WaveLevel;
    uint8_t  NoiseWidth;
    uint8_t  NoiseShift;
    uint8_t  NoiseDivisor;
} rc_Voice;

/* Starts (or restarts from its beginning) a sound on a channel. */
void rc_AudioPlay(int Channel, const rc_Voice *Voice);

/* Stops a channel immediately. */
void rc_AudioStop(int Channel);

/* Changes the pitch of CH1, CH2 or CH3 without restarting the note. On CH1 this
 * also becomes the sweep's current period. Ignored for CH4. */
void rc_AudioPeriod(int Channel, int Period);

/* Sends a channel to RC_PAN_OFF, _LEFT, _RIGHT or _BOTH. Default is both. */
void rc_AudioPan(int Channel, int Pan);

/* Sets master volume per side, 0..7. Level 0 is 1/8 volume. Default is 7. */
void rc_AudioMaster(int Left, int Right);

/* Loads the 16 bytes of Wave RAM (32 samples). The high nibble of each byte is
 * played first. Takes effect immediately, even during a note. */
void rc_AudioWave(const uint8_t Wave[RC_WAVE_BYTES]);

/* True while the channel is producing sound. */
bool rc_AudioActive(int Channel);

/* --- Music (data format in section 11) ----------------------------------- */

typedef struct rc_Music rc_Music;

/* Starts a song from its first frame, replacing any current song. The data must
 * stay valid while it plays. Music and sound effects share the 4 channels: a
 * later music event on a channel replaces whatever is playing there. */
void rc_MusicPlay(const rc_Music *Music);

/* Stops the song and silences the channels it has used. */
void rc_MusicStop(void);

/* True while a song is playing. */
bool rc_MusicPlaying(void);


/* ---------------------------------------------------------------------------
 * 10. CONTROLS
 * ---------------------------------------------------------------------------
 *
 *   Input                  keyboard1    keyboard2  Gamepad (by position)
 *   Up, Down, Left, Right  Arrow keys   W S A D    D-pad or left stick
 *   A                      Z            ,          Left face (Square / Xbox X)
 *   B                      X            .          Bottom face (Cross / Xbox A)
 *   C                      C            /          Right face (Circle / Xbox B)
 *   Start                  Space        Enter      Right center (Options / Menu)
 *
 * Mappings are fixed. Both keyboard sets and all connected gamepads work
 * together. A stick direction counts as pressed past half of its travel.
 *
 * Input is polled once per frame, so these values don't change during a frame.
 * Each function takes one RC_BTN_ value, or several joined with |, and returns
 * true if ANY of them matches.
 *
 * Opposite directions (Left/Right, Up/Down) are never active together:
 *   - The one pressed most recently is active and the other reads as not held.
 *   - If that one is released while the first is still down, the first becomes
 *     active again. It reads as held, NOT as just pressed.
 *   - A direction that loses to its opposite does NOT read as just released,
 *     because the player hasn't let go. It reads as just released on the frame
 *     the player really lets go.
 *   - If both are pressed on the very same frame, Right beats Left and Down
 *     beats Up.
 * ------------------------------------------------------------------------- */

#define RC_BTN_UP      0x01
#define RC_BTN_DOWN    0x02
#define RC_BTN_LEFT    0x04
#define RC_BTN_RIGHT   0x08
#define RC_BTN_A       0x10
#define RC_BTN_B       0x20
#define RC_BTN_START   0x40
#define RC_BTN_C       0x80
#define RC_BTN_ALL     0xFF

/* True while the input is active. */
bool rc_Held(int Buttons);

/* True only on the frame the input was pressed. */
bool rc_Pressed(int Buttons);

/* True only on the frame the player let go of the input. */
bool rc_Released(int Buttons);

/* Feeds input from code. From the next poll on, exactly these inputs count as
 * physically down and real devices are ignored. The state stays until changed,
 * so call it only when the inputs change. Opposite directions follow the same
 * rules as a real player. */
void rc_InputFeed(int Buttons);

/* Stops feeding input and returns to real devices. */
void rc_InputFeedStop(void);


/* ---------------------------------------------------------------------------
 * 11. ASSET DATA FORMATS
 * ---------------------------------------------------------------------------
 *
 * Art and music are converted ahead of time into C data and compiled in. The
 * project's tools/ export its art and audio as C (see tools/README.md). These
 * are the formats the SDK reads.
 *
 * TILES: a const uint8_t array of 16 bytes per tile. Each of the 8 rows is two
 * bytes: first the low bits, then the high bits of its 8 pixels. Bit 7 is the
 * leftmost pixel. Pixel value = (high bit << 1) | low bit.
 *
 *     // Row of pixels 0,1,2,3,0,1,2,3 -> low 0x55, high 0x33
 *     static const uint8_t Tiles[] = { 0x55,0x33, ... };   // 16 bytes per tile
 *
 * PALETTES: const rc_Color arrays. See rc_PaletteData below.
 *
 * MAPS: a const rc_MapEntry array of Width*Height entries, row by row, wrapped
 * in an rc_MapData (section 7).
 *
 * WAVES: a const uint8_t array of 16 bytes, high nibble played first.
 *
 * MUSIC: a table of timed events, sorted by frame, wrapped in an rc_Music.
 *
 *     static const uint8_t LeadWave[16] = { 0x01,0x23, ... };
 *     static const rc_MusicEvent Events[] = {
 *         { .Frame = 0,  .Channel = RC_CH3, .Op = RC_MUSIC_WAVE, .Wave = LeadWave },
 *         { .Frame = 0,  .Channel = RC_CH1, .Op = RC_MUSIC_PLAY,
 *           .Voice = { .Period = 1750, .Volume = 12, .Duty = RC_DUTY_50 } },
 *         { .Frame = 30, .Channel = RC_CH1, .Op = RC_MUSIC_STOP },
 *     };
 *     static const rc_Music Song = { Events, 3, 60, 0 };   // loops to frame 0
 * ------------------------------------------------------------------------- */

/* A set of palettes. Bg points to BgCount*4 colors and Sprite points to
 * SpriteCount*3 colors. Counts are 0..8. */
typedef struct rc_PaletteData {
    const rc_Color *Bg;
    const rc_Color *Sprite;
    uint8_t BgCount;
    uint8_t SpriteCount;
} rc_PaletteData;

/* Loads palettes 0..count-1 of each kind. */
void rc_PaletteLoad(const rc_PaletteData *Data);

/* What a music event does. */
enum {
    RC_MUSIC_PLAY = 0,   /* rc_AudioPlay(Channel, &Voice) */
    RC_MUSIC_STOP,       /* rc_AudioStop(Channel) */
    RC_MUSIC_PERIOD,     /* rc_AudioPeriod(Channel, Value) */
    RC_MUSIC_PAN,        /* rc_AudioPan(Channel, Value) */
    RC_MUSIC_WAVE        /* rc_AudioWave(Wave); Channel is ignored */
};

typedef struct rc_MusicEvent {
    uint32_t Frame;        /* frames since song start; must not decrease */
    uint8_t  Channel;      /* RC_CH1..RC_CH4 */
    uint8_t  Op;           /* RC_MUSIC_... */
    uint16_t Value;        /* for RC_MUSIC_PERIOD and RC_MUSIC_PAN */
    const uint8_t *Wave;   /* for RC_MUSIC_WAVE: 16 bytes */
    rc_Voice Voice;        /* for RC_MUSIC_PLAY */
} rc_MusicEvent;

/* RC_MUSIC_NO_LOOP as LoopFrame makes a song end instead of looping. */
#define RC_MUSIC_NO_LOOP (-1)

struct rc_Music {
    const rc_MusicEvent *Events;
    uint32_t EventCount;
    uint32_t FrameCount;    /* song length in frames (60 = one second) */
    int32_t  LoopFrame;     /* frame to return to at the end, or RC_MUSIC_NO_LOOP */
};


/* ---------------------------------------------------------------------------
 * 12. RANDOM NUMBERS
 * ---------------------------------------------------------------------------
 *
 * One generator, shared by the whole program. It is a 32-bit PCG: a 64-bit
 * multiply-and-add step whose output is permuted down to 32 bits. The sequence
 * depends only on the seed, so a seed replays the same run on every machine,
 * browser and build.
 *
 * rc_Reset(), and so the console's start, seeds it with RC_SEED_DEFAULT. A test
 * that resets the console gets the same numbers every time it runs.
 *
 * For a different game each time, take a seed from the computer clock, once,
 * in rc_GameStart(). Report it and a player can hand that run back to you:
 *
 *     printf("seed %u\n", (unsigned)rc_SeedFromClock());     // in rc_GameStart()
 *     ...
 *     rc_Seed(ReportedSeed);      // replays that run exactly
 *
 * The clock seed mixes the local time in whole seconds (time()), the program's
 * own clock (clock()) and a count of calls, so two runs started in the same
 * second still begin apart. Such a seed is easy to guess from when the game was
 * started: it is the right thing for shuffling a deck and the wrong thing for
 * anything that has to be unpredictable, such as a key.
 *
 * The numbers come out without modulo bias: rc_RandomBelow(6) rolls each of
 * its six values equally often, which rc_Random() % 6 does not.
 * ------------------------------------------------------------------------- */

/* The seed the console powers on with, and returns to on rc_Reset(). */
#define RC_SEED_DEFAULT 1u

/* Starts the sequence over from Seed. Every 32-bit value is a valid seed. */
void rc_Seed(uint32_t Seed);

/* Builds a seed from the local computer time, seeds the generator with it and
 * returns it, so a run can be recorded and replayed later with rc_Seed(). */
uint32_t rc_SeedFromClock(void);

/* The seed the current sequence started from, whichever call set it. */
uint32_t rc_SeedCurrent(void);

/* The next number in the sequence, 0..4294967295. */
uint32_t rc_Random(void);

/* A number 0..n-1, each as likely as the others. n below 2 returns 0. */
int rc_RandomBelow(int n);

/* A number Lo..Hi, both included, each as likely as the others. A Hi below Lo
 * returns Lo. */
int rc_RandomRange(int Lo, int Hi);


/* ---------------------------------------------------------------------------
 * 13. DMG MODE
 * ---------------------------------------------------------------------------
 *
 * The console runs two kinds of game. A color game uses everything above. A DMG
 * game is held to the older machine inside this one: half the video memory, one
 * background palette, two sprite palettes, and no color of its own.
 *
 * Turn it on in the game's cartridge header, bios/bios.h, by uncommenting one
 * line:
 *
 *     #define RC_DMG
 *
 * bios.h includes this header after it, and each of the game's files includes
 * bios.h first, so every file agrees; files built the two ways would size their
 * arrays differently. (-DRC_DMG in the compiler flags does the same, which is how
 * the SDK's own tests build both kinds of game.) The library is built once and
 * serves both kinds of game, so there is no second archive to link.
 *
 * What a DMG game gets:
 *   - RC_MAX_TILES and RC_MAX_BANKS 384. Tiles past the 384th do not exist.
 *   - RC_BIND_SLOTS 1. Slot 1 is the console's second VRAM bank, which a DMG
 *     game cannot see, so rc_BgBind(1, ...) and rc_SpriteBind(1, ...) do
 *     nothing and RC_MAP_SLOT1 and RC_SPRITE_SLOT1 have no effect.
 *   - One background palette and two sprite palettes.
 *   - No map attributes. rc_MapSet(), rc_MapFill() and rc_MapLoad() store the
 *     tile index and clear the attribute byte, so a cell is one byte as it is on
 *     the hardware and rc_MapGet() reads back attr 0. The background and the
 *     window have no per-tile palette, flip or priority. Sprites keep their
 *     flips, RC_SPRITE_BEHIND and one palette bit.
 *   - Everything else is unchanged: both layers, the window, 40 sprites, 10 per
 *     scanline, the same drawing and priority rules, and all four audio
 *     channels.
 *
 * Shades, not colors. A DMG game never names a color. It writes four shade
 * selectors, 0..3, for the background and three for each sprite palette, and the
 * console decides what a shade looks like:
 *
 *     rc_DmgBgShades(0, 1, 2, 3);     // the plain ramp, and the power-on value
 *     rc_DmgBgShades(0, 0, 0, 0);     // every background pixel shade 0
 *
 * That second line is how a DMG game fades: it rewrites the selectors, never the
 * colors. rc_BgPalette(), rc_SpritePalette() and rc_PaletteLoad() do nothing
 * in a DMG build, and a debug build says so.
 *
 * Colors. A DMG game never names one. What a shade looks like is the console's
 * to decide: it pushes a ramp of four colors, shade 0 first, for the background
 * and one for each sprite palette.
 *
 *     bios__DmgBgColors(s->Bg);           // s: a scheme the console offers
 *     bios__DmgSpriteColors(0, s->Obp0);  // OBP0
 *     bios__DmgSpriteColors(1, s->Obp1);  // OBP1
 *
 * A reset keeps them, since they are the player's choice and not the game's.
 * Until something pushes a ramp, a DMG game is shown on the DMG's own green
 * screen, which is where it boots.
 *
 * The schemes to choose between are art, not library: an art project holds them
 * and tools/arted.py exports them as ART_DMG_SCHEMES, and the cartridge header
 * names the table the BIOS offers (BIOS_SCHEMES), so a console can offer
 * whatever set it likes and this header never names one. A scheme that puts
 * black at shade 0 turns a game that clears to shade 0 dark; that is the scheme,
 * not something for the game to work around.
 *
 * What pushes a ramp is the boot sequence, which is source in bios/ that a game
 * builds in rather than part of this library: it shows the console's logo and
 * lets the player hold A + B + C and press Up or Down to pick. The two calls that
 * push a ramp are firmware (bios__): a game never makes them. See
 * bios/README.md.
 *
 * The three palettes hold 10 entries between them (4 + 3 + 3), which is what
 * RC_MAX_SCREEN_COLORS counts. Three different ramps put up to 10 colors on the
 * screen at once; one ramp through all three keeps it to four.
 * ------------------------------------------------------------------------- */

/* FIRMWARE. Starts the console as a DMG game, otherwise exactly as bios__Init()
 * does. The BIOS calls it in a DMG build; a game never does. */
void bios__DmgInit(const char *Title);

/* True once a DMG game has started the console. */
bool rc_Dmg(void);

/* Sets the four background shade selectors. Pixel value 0 takes S0, 1 takes S1,
 * and so on. Each selector is clamped to 0..3. Does nothing outside DMG mode. */
void rc_DmgBgShades(int S0, int S1, int S2, int S3);

/* Sets the three shade selectors of sprite palette 0 or 1. Sprite pixel values
 * 1..3 take S1..S3; value 0 stays transparent. Each selector is clamped to
 * 0..3. Does nothing outside DMG mode. */
void rc_DmgSpriteShades(int Palette, int S1, int S2, int S3);

/* FIRMWARE. Sets the colors the shades stand for: a ramp of 4, shade 0 first,
 * for the background and one for each sprite palette (0 is OBP0, 1 is OBP1).
 * This is the console's to set and the player's to choose, so a reset keeps it,
 * and only the BIOS calls these. An art project holds the schemes to pick from.
 * Does nothing outside DMG mode, or given no ramp. */
void bios__DmgBgColors(const rc_Color Ramp[RC_DMG_SHADES]);
void bios__DmgSpriteColors(int Palette, const rc_Color Ramp[RC_DMG_SHADES]);


/* ---------------------------------------------------------------------------
 * 14. SAVES
 * ---------------------------------------------------------------------------
 *
 * A game keeps one save, as a cartridge keeps its battery-backed RAM. It holds:
 *   - SAVE RAM: a block of bytes the game lays out as it likes, slots and all.
 *     Only the game that owns the save can read it.
 *   - METADATA: named entries that any game can read, for one game to see what
 *     another has done. Six are the console's own (below); the rest are the
 *     game's, names and values both.
 *
 * The game declares its save in its cartridge header, bios/bios.h:
 *   - BIOS_GAME_UUID, which names the save. Make one when the game is made
 *     (uuidgen, or Python's uuid.uuid4()) and never change it, or the game loses
 *     its save. It is public: another game reads the metadata by it. bios.h
 *     ships with the all-zero UUID, which the console refuses, so a game saves
 *     nothing until it has its own.
 *   - BIOS_GAME_KEY, two bytes that writing the save requires. The first commit
 *     stores it, and from then on only the same key may write the save.
 *   - BIOS_SAVE_SIZE, the size of save RAM: one of seven lines uncommented, 0 or
 *     a power of two from 4 KB to 128 KB.
 *   - BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY and BIOS_GAME_YEAR,
 *     which the console writes into the save for catalogs to read.
 *
 * The BIOS opens the save before it hands over, so by rc_GameStart() it is
 * there, as cartridge RAM is:
 *
 *     typedef struct { uint32_t HiScore; uint8_t Level; } Progress;
 *     Progress *Save = rc_SaveData();     // zeros in a new save
 *     ...
 *     Save->HiScore = Score;
 *     rc_SaveMetaSet("hiscore", &Save->HiScore, sizeof Save->HiScore);
 *     if (!rc_SaveCommit()) { ... }       // tell the player it wasn't saved
 *
 *     // another game
 *     uint32_t Theirs;
 *     if (rc_SaveMetaGet(THEIRUUID, "hiscore", &Theirs, sizeof Theirs) == 4) ...
 *
 * The working copy. The open reads the save into a working copy, and the game
 * changes only that. rc_SaveCommit() writes all of it at once, so a save is
 * never left half-written. rc_SaveRevert() drops what was not committed, and so
 * do a soft reset and closing the page. A reset keeps the working copy.
 *
 * The console's entries. At every hand-over the BIOS stamps six entries into
 * the save, as printable ASCII text, and commits if the save is new or any of
 * them changed, so every game that has run shows up in a catalog:
 *   title          BIOS_GAME_TITLE, up to RC_SAVE_TITLE_MAX characters
 *   game_id        the save's UUID, 36 characters
 *   game_version   BIOS_GAME_VERSION, up to RC_SAVE_VERSION_MAX characters
 *   company        BIOS_GAME_COMPANY, up to RC_SAVE_COMPANY_MAX characters
 *   platform_code  "RP" for a DMG game, "RPC" for a color game
 *   year           BIOS_GAME_YEAR, RC_SAVE_YEAR_CHARS characters
 * Longer text is cut short, and any character outside space..'~' becomes '?'. A
 * game reads these like any other entry but cannot set or clear them, and they
 * keep RC_SAVE_RESERVED_ENTRIES entries and RC_SAVE_RESERVED_BYTES bytes of
 * their own. A save of size 0 holds these six and nothing else: no save RAM and
 * no entries of the game's.
 *
 * Errors. Unlike the rest of the SDK, rc_SaveCommit() and rc_SaveMetaSet()
 * report failure, because storage can really refuse: a browser can turn it off,
 * or run out of room for it. rc_SaveState() says what the open found.
 *
 * Where saves are kept. In the browser's local storage, one item named
 * rc.save.<uuid> per game, shared by every game served from the same site. Each
 * is text, one field to a line, which a catalog outside the console can read:
 *
 *     RCSAVE 1
 *     id <the UUID, lowercase>
 *     key <the key, 4 hex digits>
 *     data <save RAM, base64>
 *     meta <name> <the value, base64>     (one line per entry)
 *
 * What the key does not do. It stops one game writing over another's save
 * through these calls, by mistake or with a copied UUID. It is not security:
 * 65,536 keys take no time to try, and any script on the same site can change
 * local storage directly.
 *
 * Metadata names are 1..RC_SAVE_NAME_MAX characters of a-z, 0-9, '_' and '-'. A
 * save holds up to RC_SAVE_META_ENTRIES entries, whose values add up to at most
 * RC_SAVE_META_BYTES, the console's included.
 * ------------------------------------------------------------------------- */

/* What the open found. */
enum {
    RC_SAVE_NEW = 0,    /* no save yet: save RAM is zeros, there is no metadata */
    RC_SAVE_LOADED,     /* the save was read into the working copy */
    RC_SAVE_LOCKED,     /* the save has another key: nothing was read, commits fail */
    RC_SAVE_DAMAGED,    /* the save can't be read: nothing was read, commits fail */
    RC_SAVE_BAD_ID,     /* the UUID is not one: commits fail */
    RC_SAVE_NOT_OPEN    /* nothing is open yet */
};

/* FIRMWARE. Opens the game's save and reads it into the working copy, dropping
 * whatever was open before. The BIOS calls it at every hand-over with the
 * cartridge header's values; a game never does. Uuid is the 36-character form,
 * in any case; the all-zero UUID is not one. Size is the size of save RAM: 0, or
 * a power of two from RC_SAVE_SIZE_MIN to RC_SAVE_SIZE_MAX, and any other size
 * counts as the next one up, or as the largest. A save kept at another size
 * keeps what fits of its save RAM, and the rest starts as zeros. Returns an
 * RC_SAVE_ value. */
int bios__SaveOpen(const char *Uuid, uint16_t Key, int Size);

/* FIRMWARE. Writes the console's six entries into the working copy (see above).
 * True if the save is new or any entry changed, and so needs a commit. Does
 * nothing, and returns false, unless the save could be written. The BIOS calls
 * it at every hand-over; a game never does. */
bool bios__SaveStamp(const char *Title, const char *Version, const char *Company,
                     const char *Year);

/* What the open found: an RC_SAVE_ value. It stays as it was after a commit,
 * so a game can tell its first run from the rest. */
int rc_SaveState(void);

/* The working copy's save RAM: rc_SaveSize() bytes, zeros until something is
 * read or written. Never NULL. */
void *rc_SaveData(void);

/* The size of save RAM: BIOS_SAVE_SIZE, which may be 0. */
int rc_SaveSize(void);

/* Throws away the working copy's changes since the last commit, reading the
 * save back as it is stored. */
void rc_SaveRevert(void);

/* Sets one of the game's metadata entries in the working copy to Size bytes of
 * Data, replacing an entry of the same name. Size 0 is an entry with no bytes.
 * False, changing nothing, in a save of size 0, for a name that is not legal or
 * is one of the console's, or when it does not fit in what the console's
 * entries leave. */
bool rc_SaveMetaSet(const char *Name, const void *Data, int Size);

/* Removes one of the game's metadata entries from the working copy, if there is
 * one. The console's entries stay. */
void rc_SaveMetaClear(const char *Name);

/* Writes the working copy as the save, all at once. False, writing nothing, if
 * the open did not find RC_SAVE_NEW or RC_SAVE_LOADED, if the save has since
 * been written with another key, or if storage refused. */
bool rc_SaveCommit(void);

/* True if a save is stored under Uuid, whatever its key. */
bool rc_SaveExists(const char *Uuid);

/* Reads a metadata entry of any game's save, as last committed, copying at most
 * Size bytes of it to Out. Returns the entry's full length, or -1 if there is no
 * such save or entry. With Out NULL it only returns the length. */
int rc_SaveMetaGet(const char *Uuid, const char *Name, void *Out, int Size);


/* ---------------------------------------------------------------------------
 * 15. DEBUG
 * ---------------------------------------------------------------------------
 *
 * Turn debug on from the command line, for the whole build: pass -DRC_DEBUG to
 * the compiler for every file, the BIOS's included, as a game's own Makefile
 * might when asked for a debug build. It is not set in a source file, because
 * every file of a game, and the BIOS built in with it, has to agree. It is checked with #ifdef, so any definition
 * counts, even -DRC_DEBUG=0. Rebuild from clean when switching, so no object
 * file is left built the other way.
 *
 * With RC_DEBUG:
 *   - Every SDK call with a limit is replaced by a checked version that prints a
 *     warning with your file and line when it goes over that limit, then does
 *     exactly what the normal function does. Each different warning prints once
 *     per source line, and rc_Usage.Warnings counts every occurrence.
 *   - The console log reports the sprites dropped, whenever that set changes.
 *   - An on-screen panel shows usage against each limit, each audio channel, and
 *     the 8 inputs. It draws over the window, never into the 160x144 picture, so
 *     rc_DebugPixel() is unaffected. Turn it off with rc_DebugOverlay(false).
 *   - The rc_Debug* functions below return real data.
 *
 * Without RC_DEBUG, the rc_Debug* functions still compile but do nothing and
 * report zeros, so debug calls can be left in a release build.
 *
 * Per-frame values describe the most recently completed frame.
 * ------------------------------------------------------------------------- */

/* Usage against each limit. */
typedef struct rc_Usage {
    int Banks;                  /* banks in the layout, of RC_MAX_BANKS */
    int TilesReserved;          /* tiles in all banks, of RC_MAX_TILES */
    int TilesLoaded;            /* tiles written and not cleared, of RC_MAX_TILES */
    int BgTilesBound;           /* distinct tiles reachable, of RC_MAX_BG_TILES */
    int SpriteTilesBound;       /* distinct tiles reachable, of RC_MAX_SPRITE_TILES */
    int SpritesVisible;         /* visible table entries, of RC_MAX_SPRITES */
    int BusiestLine;            /* scanline with the most sprites covering it, or -1 */
    int BusiestLineSprites;     /* how many cover it (may exceed 10) */
    int SpritesDropped;         /* sprites dropped on at least one line */
    int PaletteColorsShown;     /* palette entries on screen, of RC_MAX_SCREEN_COLORS */
    uint32_t Warnings;          /* limit warnings since the last reset */
} rc_Usage;

/* Which sprites cover one scanline. */
typedef struct rc_LineInfo {
    int Covering;                               /* visible sprites covering the line */
    int DrawnCount;                             /* 0..10 */
    int DroppedCount;                           /* Covering - DrawnCount */
    uint8_t Drawn[RC_MAX_SPRITES_PER_LINE];     /* sprite indexes, in table order */
    uint8_t Dropped[RC_MAX_SPRITES];            /* sprite indexes, in table order */
} rc_LineInfo;

/* What an audio channel is playing right now. */
typedef struct rc_ChannelInfo {
    bool  Active;
    int   Period;        /* current period, after any sweep */
    float FrequencyHz;   /* tone frequency, or LFSR clock on CH4 */
    int   Volume;        /* current envelope volume (CH1, CH2, CH4) */
    int   Duty;          /* CH1, CH2 */
    int   EnvDir;
    int   EnvPace;
    int   LengthLeft;    /* 1/256 s ticks left, 0 = no length limit */
    int   Pan;           /* RC_PAN_... */
    int   SweepPace;     /* CH1 */
    int   SweepDir;      /* CH1 */
    int   SweepShift;    /* CH1 */
    int   WaveLevel;     /* CH3 */
    int   NoiseWidth;    /* CH4 */
    int   NoiseShift;    /* CH4 */
    int   NoiseDivisor;  /* CH4 */
} rc_ChannelInfo;

/* The 8 inputs this frame, as RC_BTN_ bitmasks. */
typedef struct rc_InputInfo {
    uint8_t Held;       /* active inputs, after opposite-direction rules */
    uint8_t Pressed;
    uint8_t Released;
    uint8_t Physical;   /* physically down, before opposite-direction rules */
} rc_InputInfo;

/* Library side of the debug API. Use the rc_Debug* functions instead. */
void rc__DbgEnable(void);
void rc__DbgWarn(const char *File, int Line, const char *Fmt, ...);
void rc__DbgUsage(rc_Usage *Out);
void rc__DbgLine(int Line, rc_LineInfo *Out);
int  rc__DbgDropped(int Out[RC_MAX_SPRITES]);
int  rc__DbgSpriteDroppedLines(int Sprite);
void rc__DbgChannel(int Channel, rc_ChannelInfo *Out);
void rc__DbgInput(rc_InputInfo *Out);
rc_Color rc__DbgPixel(int x, int y);
const int16_t *rc__DbgAudio(void);
void rc__DbgOverlay(bool Show);
void rc__DbgPrint(void);

#ifdef RC_DEBUG

/* Fills out with usage against each limit. */
static inline void rc_DebugUsage(rc_Usage *Out) { rc__DbgUsage(Out); }

/* Fills out with the sprites drawn and dropped on scanline 0..143. */
static inline void rc_DebugLine(int Line, rc_LineInfo *Out) { rc__DbgLine(Line, Out); }

/* Writes the indexes of sprites dropped on at least one line, ascending, and
 * returns how many. out must hold RC_MAX_SPRITES ints. */
static inline int rc_DebugDropped(int Out[RC_MAX_SPRITES]) { return rc__DbgDropped(Out); }

/* Number of scanlines on which this sprite was dropped. */
static inline int rc_DebugSpriteDroppedLines(int Sprite) { return rc__DbgSpriteDroppedLines(Sprite); }

/* Fills out with what a channel is playing. */
static inline void rc_DebugChannel(int Channel, rc_ChannelInfo *Out) { rc__DbgChannel(Channel, Out); }

/* Fills out with this frame's input state. */
static inline void rc_DebugInput(rc_InputInfo *Out) { rc__DbgInput(Out); }

/* Returns the 15-bit color of a composed pixel, or 0 if off screen. */
static inline rc_Color rc_DebugPixel(int x, int y) { return rc__DbgPixel(x, y); }

/* Returns the last frame's audio: RC_AUDIO_FRAME_SAMPLES stereo pairs (1,470
 * int16_t values, left first). Valid until the next frame. */
static inline const int16_t *rc_DebugAudio(void) { return rc__DbgAudio(); }

/* Shows or hides the on-screen debug panel. It starts shown. */
static inline void rc_DebugOverlay(bool Show) { rc__DbgOverlay(Show); }

/* Prints usage, dropped sprites, channels and inputs to the console. */
static inline void rc_DebugPrint(void) { rc__DbgPrint(); }

/* --- Checked versions of the SDK functions -------------------------------- */

#define RC__WARN_IF(Cond, ...) \
    do { if (Cond) rc__DbgWarn(File, Line, __VA_ARGS__); } while (0)
#define RC__RANGE(Name, v, Lo, Hi) \
    RC__WARN_IF((v) < (Lo) || (v) > (Hi), "%s %d is outside %d..%d", Name, (int)(v), (int)(Lo), (int)(Hi))
#define RC__BANK(b) \
    RC__WARN_IF((b) < 0 || (b) >= (rc_BankCount)(), "bank %d doesn't exist (%d banks set up)", (b), (rc_BankCount)())

/* What one build has and the other does not (section 13). */
#ifdef RC_DMG
#define RC__DMG_ONLY(Name)      ((void)0)
#define RC__DMG_NO_COLOR(Name) \
    RC__WARN_IF(1, "%s does nothing in a DMG build; set shades instead", Name)
#define RC__DMG_ATTR(a) \
    RC__WARN_IF((a) != 0, "map attribute 0x%02X is ignored in a DMG build", (unsigned)(a))
#define RC__DMG_SPRITE_ATTR(a) \
    RC__WARN_IF((a) & 0x0E, "sprite attribute bits 0x%02X don't exist in a DMG build", (unsigned)((a) & 0x0E))
#define RC__DMG_MAP_ATTRS(m) do { \
        int rc__I, rc__N = (m)->Width * (m)->Height, rc__Any = 0; \
        if ((m)->Entries) for (rc__I = 0; rc__I < rc__N; rc__I++) \
            if ((m)->Entries[rc__I].Attr) { rc__Any = 1; break; } \
        RC__WARN_IF(rc__Any, "map data carries attributes, which a DMG build ignores"); \
    } while (0)
#else
#define RC__DMG_ONLY(Name) \
    RC__WARN_IF(1, "%s does nothing outside a DMG build", Name)
#define RC__DMG_NO_COLOR(Name)  ((void)0)
#define RC__DMG_ATTR(a)         ((void)0)
#define RC__DMG_SPRITE_ATTR(a)  ((void)0)
#define RC__DMG_MAP_ATTRS(m)    ((void)0)
#endif

static inline void rc__CheckColors(const char *File, int Line, const rc_Color *c, int n) {
    int i;
    RC__WARN_IF(!c, "palette colors are NULL");
    if (c) for (i = 0; i < n; i++) RC__WARN_IF(c[i] > 0x7FFF, "color 0x%04X uses bit 15, which is ignored", c[i]);
}
static inline void rc__CheckBgPalette(const char *File, int Line, int p, const rc_Color *c) {
    RC__DMG_NO_COLOR("rc_BgPalette");
    RC__RANGE("background palette", p, 0, RC_BG_PALETTES - 1);
    rc__CheckColors(File, Line, c, RC_BG_PALETTE_COLORS);
    (rc_BgPalette)(p, c);
}
static inline void rc__CheckSpritePalette(const char *File, int Line, int p, const rc_Color *c) {
    RC__DMG_NO_COLOR("rc_SpritePalette");
    RC__RANGE("sprite palette", p, 0, RC_SPRITE_PALETTES - 1);
    rc__CheckColors(File, Line, c, RC_SPRITE_PALETTE_COLORS);
    (rc_SpritePalette)(p, c);
}
static inline void rc__CheckPaletteLoad(const char *File, int Line, const rc_PaletteData *d) {
    RC__DMG_NO_COLOR("rc_PaletteLoad");
    RC__WARN_IF(!d, "palette data is NULL");
    if (d) {
        RC__RANGE("background palette count", d->BgCount, 0, RC_BG_PALETTES);
        RC__RANGE("sprite palette count", d->SpriteCount, 0, RC_SPRITE_PALETTES);
        RC__WARN_IF(d->BgCount && !d->Bg, "background colors are NULL");
        RC__WARN_IF(d->SpriteCount && !d->Sprite, "sprite colors are NULL");
    }
    (rc_PaletteLoad)(d);
}
static inline int rc__CheckBanksSetup(const char *File, int Line, const int *Sizes, int Count) {
    int i, Total = 0;
    RC__WARN_IF(!Sizes && Count > 0, "bank sizes are NULL");
    RC__RANGE("bank count", Count, 0, RC_MAX_BANKS);
    if (Sizes) for (i = 0; i < Count && i < RC_MAX_BANKS; i++) {
        RC__WARN_IF(Sizes[i] < 0, "bank %d has negative size %d", i, Sizes[i]);
        if (Sizes[i] > 0) Total += Sizes[i] > RC_MAX_TILES ? RC_MAX_TILES + 1 : Sizes[i];
    }
    RC__WARN_IF(Total > RC_MAX_TILES, "banks request more than %d tiles; later banks are cut", RC_MAX_TILES);
    return (rc_BanksSetup)(Sizes, Count);
}
static inline void rc__CheckBankLoad(const char *File, int Line, int Bank, int First, const uint8_t *Tiles, int Count) {
    int Size = (rc_BankSize)(Bank);
    RC__BANK(Bank);
    RC__WARN_IF(!Tiles, "tile data is NULL");
    RC__WARN_IF(Count < 0, "tile count %d is negative", Count);
    RC__WARN_IF(First < 0 || First >= Size, "first tile %d is outside bank %d (size %d)", First, Bank, Size);
    RC__WARN_IF(First >= 0 && First < Size && Count > Size - First,
                "%d tiles at %d overflow bank %d (size %d); extra tiles are not copied", Count, First, Bank, Size);
    (rc_BankLoad)(Bank, First, Tiles, Count);
}
static inline void rc__CheckBankClear(const char *File, int Line, int Bank) {
    RC__BANK(Bank);
    (rc_BankClear)(Bank);
}
static inline void rc__CheckBind(const char *File, int Line, int Slot, int Bank, int First) {
    RC__RANGE("slot", Slot, 0, RC_BIND_SLOTS - 1);
    if (Bank != RC_NO_BANK) {
        int Size = (rc_BankSize)(Bank);
        RC__BANK(Bank);
        RC__WARN_IF(First < 0 || First >= Size, "first tile %d is outside bank %d (size %d); slot is unbound", First, Bank, Size);
    }
}
static inline void rc__CheckBgBind(const char *File, int Line, int Slot, int Bank, int First) {
    rc__CheckBind(File, Line, Slot, Bank, First);
    (rc_BgBind)(Slot, Bank, First);
}
static inline void rc__CheckSpriteBind(const char *File, int Line, int Slot, int Bank, int First) {
    rc__CheckBind(File, Line, Slot, Bank, First);
    (rc_SpriteBind)(Slot, Bank, First);
}
static inline void rc__CheckMapSet(const char *File, int Line, int Layer, int x, int y, rc_MapEntry e) {
    RC__DMG_ATTR(e.Attr);
    RC__RANGE("layer", Layer, 0, 1);
    RC__RANGE("map x", x, 0, RC_MAP_SIZE - 1);
    RC__RANGE("map y", y, 0, RC_MAP_SIZE - 1);
    (rc_MapSet)(Layer, x, y, e);
}
static inline rc_MapEntry rc__CheckMapGet(const char *File, int Line, int Layer, int x, int y) {
    RC__RANGE("layer", Layer, 0, 1);
    RC__RANGE("map x", x, 0, RC_MAP_SIZE - 1);
    RC__RANGE("map y", y, 0, RC_MAP_SIZE - 1);
    return (rc_MapGet)(Layer, x, y);
}
static inline void rc__CheckMapFill(const char *File, int Line, int Layer, rc_MapEntry e) {
    RC__DMG_ATTR(e.Attr);
    RC__RANGE("layer", Layer, 0, 1);
    (rc_MapFill)(Layer, e);
}
static inline void rc__CheckMapLoad(const char *File, int Line, int Layer, int x, int y, const rc_MapData *m) {
    RC__RANGE("layer", Layer, 0, 1);
    RC__WARN_IF(!m || !m->Entries, "map data is NULL");
    if (m) {
        RC__RANGE("map width", m->Width, 1, RC_MAP_SIZE);
        RC__RANGE("map height", m->Height, 1, RC_MAP_SIZE);
        RC__DMG_MAP_ATTRS(m);
        RC__WARN_IF(x < 0 || y < 0 || x + m->Width > RC_MAP_SIZE || y + m->Height > RC_MAP_SIZE,
                    "%dx%d map at (%d,%d) doesn't fit; outside cells are not copied", m->Width, m->Height, x, y);
    }
    (rc_MapLoad)(Layer, x, y, m);
}
static inline void rc__CheckWindowPosition(const char *File, int Line, int x, int y) {
    RC__WARN_IF(x < -7, "window x %d is below -7 and counts as -7", x);
    RC__WARN_IF(y < 0, "window y %d is negative", y);
    (rc_WindowPosition)(x, y);
}
static inline void rc__CheckSpriteSize(const char *File, int Line, int s) {
    RC__RANGE("sprite size", s, RC_SPRITE_8X8, RC_SPRITE_8X16);
    (rc_SpriteSize)(s);
}
static inline void rc__CheckSpriteSet(const char *File, int Line, int i, int x, int y, uint8_t t, uint8_t a) {
    RC__DMG_SPRITE_ATTR(a);
    RC__RANGE("sprite", i, 0, RC_MAX_SPRITES - 1);
    RC__RANGE("sprite x", x, -32768, 32767);
    RC__RANGE("sprite y", y, -32768, 32767);
    (rc_SpriteSet)(i, x, y, t, a);
}
static inline void rc__CheckSpriteMove(const char *File, int Line, int i, int x, int y) {
    RC__RANGE("sprite", i, 0, RC_MAX_SPRITES - 1);
    RC__RANGE("sprite x", x, -32768, 32767);
    RC__RANGE("sprite y", y, -32768, 32767);
    (rc_SpriteMove)(i, x, y);
}
static inline void rc__CheckSpriteTile(const char *File, int Line, int i, uint8_t t) {
    RC__RANGE("sprite", i, 0, RC_MAX_SPRITES - 1);
    (rc_SpriteTile)(i, t);
}
static inline void rc__CheckSpriteAttr(const char *File, int Line, int i, uint8_t a) {
    RC__DMG_SPRITE_ATTR(a);
    RC__RANGE("sprite", i, 0, RC_MAX_SPRITES - 1);
    (rc_SpriteAttr)(i, a);
}
static inline void rc__CheckSpriteShow(const char *File, int Line, int i, bool s) {
    RC__RANGE("sprite", i, 0, RC_MAX_SPRITES - 1);
    (rc_SpriteShow)(i, s);
}
static inline void rc__CheckAudioPlay(const char *File, int Line, int Ch, const rc_Voice *v) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH4);
    RC__WARN_IF(!v, "voice is NULL");
    if (v) {
        int MaxLen = Ch == RC_CH3 ? RC_WAVE_LENGTH_MAX : RC_PULSE_LENGTH_MAX;
        RC__RANGE("length", v->Length, 0, MaxLen);
        if (Ch != RC_CH4) RC__RANGE("period", v->Period, 0, RC_PERIOD_MAX);
        if (Ch != RC_CH3) {
            RC__RANGE("volume", v->Volume, 0, RC_VOLUME_MAX);
            RC__RANGE("envelope direction", v->EnvDir, RC_ENV_DOWN, RC_ENV_UP);
            RC__RANGE("envelope pace", v->EnvPace, 0, RC_ENV_PACE_MAX);
        }
        if (Ch == RC_CH1 || Ch == RC_CH2) RC__RANGE("duty", v->Duty, RC_DUTY_12, RC_DUTY_75);
        if (Ch == RC_CH1) {
            RC__RANGE("sweep pace", v->SweepPace, 0, RC_SWEEP_PACE_MAX);
            RC__RANGE("sweep direction", v->SweepDir, RC_SWEEP_UP, RC_SWEEP_DOWN);
            RC__RANGE("sweep shift", v->SweepShift, 0, RC_SWEEP_SHIFT_MAX);
        }
        if (Ch == RC_CH3) RC__RANGE("wave level", v->WaveLevel, RC_WAVE_MUTE, RC_WAVE_25);
        if (Ch == RC_CH4) {
            RC__RANGE("noise width", v->NoiseWidth, RC_NOISE_15BIT, RC_NOISE_7BIT);
            RC__RANGE("noise shift", v->NoiseShift, 0, RC_NOISE_SHIFT_MAX);
            RC__RANGE("noise divisor", v->NoiseDivisor, 0, RC_NOISE_DIVISOR_MAX);
        }
    }
    (rc_AudioPlay)(Ch, v);
}
static inline void rc__CheckAudioStop(const char *File, int Line, int Ch) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH4);
    (rc_AudioStop)(Ch);
}
static inline void rc__CheckAudioPeriod(const char *File, int Line, int Ch, int p) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH3);
    RC__RANGE("period", p, 0, RC_PERIOD_MAX);
    (rc_AudioPeriod)(Ch, p);
}
static inline void rc__CheckAudioPan(const char *File, int Line, int Ch, int p) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH4);
    RC__RANGE("pan", p, RC_PAN_OFF, RC_PAN_BOTH);
    (rc_AudioPan)(Ch, p);
}
static inline void rc__CheckAudioMaster(const char *File, int Line, int l, int r) {
    RC__RANGE("left master volume", l, 0, RC_MASTER_MAX);
    RC__RANGE("right master volume", r, 0, RC_MASTER_MAX);
    (rc_AudioMaster)(l, r);
}
static inline void rc__CheckAudioWave(const char *File, int Line, const uint8_t *w) {
    RC__WARN_IF(!w, "wave data is NULL");
    (rc_AudioWave)(w);
}
static inline void rc__CheckMusicPlay(const char *File, int Line, const rc_Music *m) {
    RC__WARN_IF(!m || (!m->Events && m->EventCount), "music data is NULL");
    if (m) {
        uint32_t i;
        RC__WARN_IF(m->FrameCount == 0, "music has no frames");
        RC__WARN_IF(m->LoopFrame != RC_MUSIC_NO_LOOP &&
                    (m->LoopFrame < 0 || (uint32_t)m->LoopFrame >= m->FrameCount),
                    "music loop frame %d is outside the song", (int)m->LoopFrame);
        if (m->Events) for (i = 1; i < m->EventCount; i++)
            RC__WARN_IF(m->Events[i].Frame < m->Events[i - 1].Frame, "music event %u is out of order", (unsigned)i);
    }
    (rc_MusicPlay)(m);
}
static inline void rc__CheckButtons(const char *File, int Line, int b) {
    RC__WARN_IF(b < 0 || b > RC_BTN_ALL, "button mask 0x%X has bits outside the 8 inputs", (unsigned)b);
}
static inline bool rc__CheckHeld(const char *File, int Line, int b)     { rc__CheckButtons(File, Line, b); return (rc_Held)(b); }
static inline bool rc__CheckPressed(const char *File, int Line, int b)  { rc__CheckButtons(File, Line, b); return (rc_Pressed)(b); }
static inline bool rc__CheckReleased(const char *File, int Line, int b) { rc__CheckButtons(File, Line, b); return (rc_Released)(b); }
static inline void rc__CheckInputFeed(const char *File, int Line, int b) { rc__CheckButtons(File, Line, b); (rc_InputFeed)(b); }
static inline int rc__CheckRandomBelow(const char *File, int Line, int n) {
    RC__WARN_IF(n < 1, "rc_RandomBelow(%d) has nothing to choose from; it returns 0", n);
    return (rc_RandomBelow)(n);
}
static inline int rc__CheckRandomRange(const char *File, int Line, int Lo, int Hi) {
    RC__WARN_IF(Hi < Lo, "random range %d..%d is empty; it returns %d", Lo, Hi, Lo);
    return (rc_RandomRange)(Lo, Hi);
}
static inline void rc__CheckShade(const char *File, int Line, int s) {
    RC__RANGE("shade", s, 0, RC_DMG_SHADES - 1);
}
static inline void rc__CheckDmgBgShades(const char *File, int Line, int S0, int S1, int S2, int S3) {
    RC__DMG_ONLY("rc_DmgBgShades");
    rc__CheckShade(File, Line, S0); rc__CheckShade(File, Line, S1);
    rc__CheckShade(File, Line, S2); rc__CheckShade(File, Line, S3);
    (rc_DmgBgShades)(S0, S1, S2, S3);
}
static inline void rc__CheckDmgSpriteShades(const char *File, int Line, int p, int S1, int S2, int S3) {
    RC__DMG_ONLY("rc_DmgSpriteShades");
    RC__RANGE("sprite palette", p, 0, RC_SPRITE_PALETTES - 1);
    rc__CheckShade(File, Line, S1); rc__CheckShade(File, Line, S2); rc__CheckShade(File, Line, S3);
    (rc_DmgSpriteShades)(p, S1, S2, S3);
}
static inline void bios__CheckDmgBgColors(const char *File, int Line, const rc_Color *Ramp) {
    RC__DMG_ONLY("bios__DmgBgColors");
    RC__WARN_IF(!Ramp, "bios__DmgBgColors: no ramp (NULL), so the colors are unchanged");
    (bios__DmgBgColors)(Ramp);
}
static inline void bios__CheckDmgSpriteColors(const char *File, int Line, int p, const rc_Color *Ramp) {
    RC__DMG_ONLY("bios__DmgSpriteColors");
    RC__RANGE("sprite palette", p, 0, RC_SPRITE_PALETTES - 1);
    RC__WARN_IF(!Ramp, "bios__DmgSpriteColors: no ramp (NULL), so the colors are unchanged");
    (bios__DmgSpriteColors)(p, Ramp);
}
static inline void bios__CheckInit(const char *Title)    { (bios__Init)(Title); rc__DbgEnable(); }
static inline void bios__CheckDmgInit(const char *Title) { (bios__DmgInit)(Title); rc__DbgEnable(); }
static inline void rc__CheckReset(void)                  { (rc_Reset)(); rc__DbgEnable(); }

/* These are variadic so that compound literals with commas pass through. */
#define bios__Init(...)         bios__CheckInit(__VA_ARGS__)
#define bios__DmgInit(...)      bios__CheckDmgInit(__VA_ARGS__)
#define rc_Reset()              rc__CheckReset()
#define rc_BgPalette(...)       rc__CheckBgPalette(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SpritePalette(...)   rc__CheckSpritePalette(__FILE__, __LINE__, __VA_ARGS__)
#define rc_PaletteLoad(...)     rc__CheckPaletteLoad(__FILE__, __LINE__, __VA_ARGS__)
#define rc_BanksSetup(...)      rc__CheckBanksSetup(__FILE__, __LINE__, __VA_ARGS__)
#define rc_BankLoad(...)        rc__CheckBankLoad(__FILE__, __LINE__, __VA_ARGS__)
#define rc_BankClear(...)       rc__CheckBankClear(__FILE__, __LINE__, __VA_ARGS__)
#define rc_BgBind(...)          rc__CheckBgBind(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SpriteBind(...)      rc__CheckSpriteBind(__FILE__, __LINE__, __VA_ARGS__)
#define rc_MapSet(...)          rc__CheckMapSet(__FILE__, __LINE__, __VA_ARGS__)
#define rc_MapGet(...)          rc__CheckMapGet(__FILE__, __LINE__, __VA_ARGS__)
#define rc_MapFill(...)         rc__CheckMapFill(__FILE__, __LINE__, __VA_ARGS__)
#define rc_MapLoad(...)         rc__CheckMapLoad(__FILE__, __LINE__, __VA_ARGS__)
#define rc_WindowPosition(...)  rc__CheckWindowPosition(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SpriteSize(...)      rc__CheckSpriteSize(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SpriteSet(...)       rc__CheckSpriteSet(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SpriteMove(...)      rc__CheckSpriteMove(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SpriteTile(...)      rc__CheckSpriteTile(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SpriteAttr(...)      rc__CheckSpriteAttr(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SpriteShow(...)      rc__CheckSpriteShow(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioPlay(...)       rc__CheckAudioPlay(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioStop(...)       rc__CheckAudioStop(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioPeriod(...)     rc__CheckAudioPeriod(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioPan(...)        rc__CheckAudioPan(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioMaster(...)     rc__CheckAudioMaster(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioWave(...)       rc__CheckAudioWave(__FILE__, __LINE__, __VA_ARGS__)
#define rc_MusicPlay(...)       rc__CheckMusicPlay(__FILE__, __LINE__, __VA_ARGS__)
#define rc_Held(...)            rc__CheckHeld(__FILE__, __LINE__, __VA_ARGS__)
#define rc_Pressed(...)         rc__CheckPressed(__FILE__, __LINE__, __VA_ARGS__)
#define rc_Released(...)        rc__CheckReleased(__FILE__, __LINE__, __VA_ARGS__)
#define rc_InputFeed(...)       rc__CheckInputFeed(__FILE__, __LINE__, __VA_ARGS__)
#define rc_RandomBelow(...)     rc__CheckRandomBelow(__FILE__, __LINE__, __VA_ARGS__)
#define rc_RandomRange(...)     rc__CheckRandomRange(__FILE__, __LINE__, __VA_ARGS__)
#define rc_DmgBgShades(...)     rc__CheckDmgBgShades(__FILE__, __LINE__, __VA_ARGS__)
#define rc_DmgSpriteShades(...) rc__CheckDmgSpriteShades(__FILE__, __LINE__, __VA_ARGS__)
#define bios__DmgBgColors(...)     bios__CheckDmgBgColors(__FILE__, __LINE__, __VA_ARGS__)
#define bios__DmgSpriteColors(...) bios__CheckDmgSpriteColors(__FILE__, __LINE__, __VA_ARGS__)

#else /* !RC_DEBUG: the debug API compiles to nothing and reports zeros. */

static inline void rc_DebugUsage(rc_Usage *Out) { if (Out) { rc_Usage z = {0}; *Out = z; } }
static inline void rc_DebugLine(int Line, rc_LineInfo *Out) { (void)Line; if (Out) { rc_LineInfo z = {0}; *Out = z; } }
static inline int  rc_DebugDropped(int Out[RC_MAX_SPRITES]) { (void)Out; return 0; }
static inline int  rc_DebugSpriteDroppedLines(int Sprite) { (void)Sprite; return 0; }
static inline void rc_DebugChannel(int Channel, rc_ChannelInfo *Out) { (void)Channel; if (Out) { rc_ChannelInfo z = {0}; *Out = z; } }
static inline void rc_DebugInput(rc_InputInfo *Out) { if (Out) { rc_InputInfo z = {0}; *Out = z; } }
static inline rc_Color rc_DebugPixel(int x, int y) { (void)x; (void)y; return 0; }
static inline const int16_t *rc_DebugAudio(void) { return NULL; }
static inline void rc_DebugOverlay(bool Show) { (void)Show; }
static inline void rc_DebugPrint(void) { }

#endif /* RC_DEBUG */

#endif /* RC_DEV_H */
