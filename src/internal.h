/* internal.h - shared between the SDK's source files. Not part of the API. */

#ifndef RC_INTERNAL_H
#define RC_INTERNAL_H

#ifdef RC_DEBUG
#error "Build the SDK itself without RC_DEBUG. Debug is enabled per program in rc_dev.h."
#endif

#include "rc_dev.h"

/* What this program may reach, which DMG mode narrows (rc_dev.h section 13). */
typedef struct {
    int Tiles, Banks, BindSlots;
    int BgTiles, SpriteTiles;
    int BgPalettes, SpritePalettes;
    int ScreenColors;
} rc__Limits;

/* Display (display.c) */
void rc__DisplayReset(void);
void rc__DisplayCompose(void);
const uint8_t *rc__DisplayRgba(void);     /* 160*144*4 bytes, R G B A */
void rc__DisplayLimits(rc__Limits *Out);
void rc__DisplayBgColors(int Palette, const rc_Color *Colors);
void rc__DisplaySpriteColors(int Palette, const rc_Color *Colors);

/* DMG mode (dmg.c) */
void rc__DmgModeSet(void);
void rc__DmgReset(void);
void rc__DmgApply(void);     /* resolves the shade selectors into the palettes */

/* Audio (audio.c) */
void rc__AudioReset(void);
void rc__AudioFrame(int16_t Out[RC_AUDIO_FRAME_SAMPLES * 2]);

/* Input (input.c) */
void rc__InputReset(void);
void rc__InputUpdate(uint8_t Physical);

/* Random numbers (rng.c) */
void rc__RngReset(void);

/* Core (core.c) */
void rc__FrameBegin(void);
void rc__FrameEnd(void);
void rc__RunGameFrame(void);
int  rc__DebugPanel(char *Out, int Size);    /* returns 0 when the panel is off */
uint32_t rc__WarningCount(void);
bool rc__Windowed(void);                     /* rc_Init() opened a window */

/* Platform (platform.c): the only file that uses raylib or the browser. */
void    rc__PlatformInit(const char *Title);
void    rc__PlatformRun(void);
uint8_t rc__PlatformPoll(void);
void    rc__PlatformAudio(const int16_t *Samples);

/* Saves (platform.c): one item of text under each name. Persistent ones are kept
 * in the browser's local storage, the rest in memory for as long as the program
 * runs. Read returns the text's length, copying it to Out only if it fits
 * (length < Size), or -1 if there is none. Write returns false if refused. */
int  rc__PlatformSaveRead(const char *Name, char *Out, int Size, bool Persistent);
bool rc__PlatformSaveWrite(const char *Name, const char *Text, int Length, bool Persistent);

#endif /* RC_INTERNAL_H */
