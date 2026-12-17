/* rc_dev.h - the Roswell Color library's header. Included by bios.h after the
 * cartridge header.
 */

#ifndef RC_DEV_H
#define RC_DEV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* --- Limits -------------------------------------------------------------- */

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
#define RC_AUDIO_CHANNELS            5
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
#define RC_WAVE_SAMPLES             32  /* CH3, 4 bits each */
#define RC_WAVE_BYTES               16
#define RC_WAVE24_SAMPLES           24  /* CH4, CH5 */
#define RC_WAVE24_BYTES             12
#define RC_MASTER_MAX                7  /* 8 levels, level 0 is still audible */

/* Controls */
#define RC_BUTTON_COUNT              8

/* Saves */
#define RC_SAVE_SIZE_MIN          4096  /* bytes of save RAM: 0, or a power of two */
#define RC_SAVE_SIZE_MAX        131072
#define RC_SAVE_META_ENTRIES        32  /* metadata entries in a save */
#define RC_SAVE_META_BYTES        1024  /* their values, all together */
#define RC_SAVE_NAME_MAX            31  /* characters in an entry's name */
#define RC_SAVE_RESERVED_ENTRIES     6  /* of those entries, reserved */
#define RC_SAVE_RESERVED_BYTES     156  /* of those bytes, reserved */
#define RC_SAVE_TITLE_MAX           63  /* characters in the reserved entries */
#define RC_SAVE_VERSION_MAX         15
#define RC_SAVE_COMPANY_MAX         31
#define RC_SAVE_YEAR_MAX             8

/* DMG mode */
#define RC_DMG_MAX_TILES           384
#define RC_DMG_MAX_BANKS           384
#define RC_DMG_BIND_SLOTS            1
#define RC_DMG_MAX_BG_TILES        256
#define RC_DMG_MAX_SPRITE_TILES    256
#define RC_DMG_BG_PALETTES           1  /* BGP */
#define RC_DMG_SPRITE_PALETTES       2  /* OBP0 and OBP1 */
#define RC_DMG_MAX_SCREEN_COLORS    10  /* 4 background + 3 + 3 sprite */
#define RC_DMG_SHADES                4  /* shade selectors 0..3 */

/* In a DMG build the shared names take the DMG values. */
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


/* --- Lifecycle and the frame --------------------------------------------- */

typedef void (*rc_FrameFn)(void *User);

void bios__Init(const char *Title);

void rc_Reset(void);

void rc_Run(rc_FrameFn Frame, void *User);

uint32_t rc_FrameCount(void);


/* --- Colors and palettes ------------------------------------------------- */

typedef uint16_t rc_Color;

#define RC_RGB(r, g, b) \
    ((rc_Color)(((r) & 31) | (((g) & 31) << 5) | (((b) & 31) << 10)))

#define RC_COLOR_R(c) ((c) & 31)
#define RC_COLOR_G(c) (((c) >> 5) & 31)
#define RC_COLOR_B(c) (((c) >> 10) & 31)

void rc_BgPalette(int Palette, const rc_Color Colors[RC_BG_PALETTE_COLORS]);

void rc_SpritePalette(int Palette, const rc_Color Colors[RC_SPRITE_PALETTE_COLORS]);


/* --- Tiles and tile banks ------------------------------------------------ */

/* Passing this as a bank to rc_BgBind/rc_SpriteBind unbinds the slot. */
#define RC_NO_BANK (-1)

int rc_BanksSetup(const int *Sizes, int Count);

int rc_BankCount(void);

int rc_BankSize(int Bank);

void rc_BankLoad(int Bank, int First, const uint8_t *Tiles, int Count);

void rc_BankClear(int Bank);

void rc_BgBind(int Slot, int Bank, int First);

void rc_SpriteBind(int Slot, int Bank, int First);


/* --- Background and window ----------------------------------------------- */

enum { RC_LAYER_BG = 0, RC_LAYER_WINDOW = 1 };

#define RC_MAP_PALETTE(n)  ((uint8_t)((n) & 7))
#define RC_MAP_SLOT1       0x08
#define RC_FLIP_X          0x20
#define RC_FLIP_Y          0x40
#define RC_MAP_PRIORITY    0x80

typedef struct rc_MapEntry {
    uint8_t Tile;   /* tile index 0..255 within the chosen slot */
    uint8_t Attr;   /* attribute bits above */
} rc_MapEntry;

typedef struct rc_MapData {
    const rc_MapEntry *Entries;
    uint8_t Width;   /* 1..32 */
    uint8_t Height;  /* 1..32 */
} rc_MapData;

void rc_MapSet(int Layer, int x, int y, rc_MapEntry Entry);

rc_MapEntry rc_MapGet(int Layer, int x, int y);

void rc_MapFill(int Layer, rc_MapEntry Entry);

void rc_MapLoad(int Layer, int x, int y, const rc_MapData *Map);

void rc_BgScroll(int x, int y);

void rc_WindowPosition(int x, int y);

void rc_WindowShow(bool Show);


/* --- Sprites ------------------------------------------------------------- */

#define RC_SPRITE_PALETTE(n)  ((uint8_t)((n) & 7))
#define RC_SPRITE_SLOT1       0x08
#define RC_SPRITE_BEHIND      0x80

enum { RC_SPRITE_8X8 = 0, RC_SPRITE_8X16 = 1 };

void rc_SpriteSize(int Size);

void rc_SpriteSet(int Sprite, int x, int y, uint8_t Tile, uint8_t Attr);

void rc_SpriteMove(int Sprite, int x, int y);
void rc_SpriteTile(int Sprite, uint8_t Tile);
void rc_SpriteAttr(int Sprite, uint8_t Attr);

void rc_SpriteShow(int Sprite, bool Show);

void rc_SpritesHideAll(void);


/* --- Audio --------------------------------------------------------------- */

enum { RC_CH1 = 0, RC_CH2 = 1, RC_CH3 = 2, RC_CH4 = 3, RC_CH5 = 4 };
enum { RC_DUTY_12 = 0, RC_DUTY_25 = 1, RC_DUTY_50 = 2, RC_DUTY_75 = 3 };
enum { RC_ENV_DOWN = 0, RC_ENV_UP = 1 };
enum { RC_SWEEP_UP = 0, RC_SWEEP_DOWN = 1 };
enum { RC_WAVE_MUTE = 0, RC_WAVE_100 = 1, RC_WAVE_50 = 2, RC_WAVE_25 = 3 };
enum { RC_NOISE_15BIT = 0, RC_NOISE_7BIT = 1 };
enum { RC_PAN_OFF = 0, RC_PAN_LEFT = 1, RC_PAN_RIGHT = 2, RC_PAN_BOTH = 3 };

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
    uint8_t  Noise;        /* CH4, CH5: 1 = noise, 0 = wave */
} rc_Voice;

void rc_AudioNote(int Channel, const rc_Voice *Voice);

void rc_AudioStop(int Channel);

void rc_AudioPeriod(int Channel, int Period);

void rc_AudioVolume(int Channel, int Volume);

void rc_AudioDuty(int Channel, int Duty);

void rc_AudioPan(int Channel, int Pan);

void rc_AudioMaster(int Left, int Right);

/* 16 bytes for CH3, 12 for CH4 and CH5. */
void rc_AudioWave(int Channel, const uint8_t *Wave);

bool rc_AudioActive(int Channel);

/* --- Music --------------------------------------------------------------- */

typedef struct rc_Audio rc_Audio;

/* As LoopFrame, plays the music once. */
#define RC_MUSIC_NO_LOOP (-1)

/* Repeats until stopped, returning to LoopFrame at the end. */
void rc_MusicPlay(const rc_Audio *Audio, int32_t LoopFrame);

void rc_MusicStop(void);

bool rc_MusicPlaying(void);


/* --- Sound effects ------------------------------------------------------- */

/* Plays once, over the music. */
void rc_SfxPlay(const rc_Audio *Audio);

void rc_SfxStop(void);

bool rc_SfxPlaying(void);


/* --- Controls ------------------------------------------------------------ */

#define RC_BTN_UP      0x01
#define RC_BTN_DOWN    0x02
#define RC_BTN_LEFT    0x04
#define RC_BTN_RIGHT   0x08
#define RC_BTN_A       0x10
#define RC_BTN_B       0x20
#define RC_BTN_START   0x40
#define RC_BTN_C       0x80
#define RC_BTN_ALL     0xFF

bool rc_Held(int Buttons);

bool rc_Pressed(int Buttons);

bool rc_Released(int Buttons);

void rc_InputFeed(int Buttons);

void rc_InputFeedStop(void);


/* --- Asset data formats -------------------------------------------------- */

typedef struct rc_PaletteData {
    const rc_Color *Bg;
    const rc_Color *Sprite;
    uint8_t BgCount;
    uint8_t SpriteCount;
} rc_PaletteData;

void rc_PaletteLoad(const rc_PaletteData *Data);

/* What an audio event does. */
enum {
    RC_AUDIO_NOTE = 0,   /* rc_AudioNote(Channel, &Voice) */
    RC_AUDIO_STOP,       /* rc_AudioStop(Channel) */
    RC_AUDIO_PERIOD,     /* rc_AudioPeriod(Channel, Value) */
    RC_AUDIO_PAN,        /* rc_AudioPan(Channel, Value) */
    RC_AUDIO_WAVE,       /* rc_AudioWave(Channel, Wave) */
    RC_AUDIO_VOLUME,     /* rc_AudioVolume(Channel, Value) */
    RC_AUDIO_DUTY        /* rc_AudioDuty(Channel, Value) */
};

typedef struct rc_AudioEvent {
    uint32_t Frame;        /* frame it plays on; must not decrease */
    uint8_t  Channel;      /* RC_CH1..RC_CH5 */
    uint8_t  Op;           /* RC_AUDIO_... */
    uint16_t Value;        /* for RC_AUDIO_PERIOD, PAN, VOLUME, and DUTY */
    const uint8_t *Wave;   /* for RC_AUDIO_WAVE */
    rc_Voice Voice;        /* for RC_AUDIO_NOTE */
} rc_AudioEvent;

struct rc_Audio {
    const rc_AudioEvent *Events;
    uint32_t EventCount;
    uint32_t FrameCount;    /* length in frames (60 = one second) */
};


/* --- System clock -------------------------------------------------------- */

uint32_t rc_SystemClock(void);

uint16_t rc_SystemCounter(void);


/* --- DMG mode ------------------------------------------------------------ */

void bios__DmgInit(const char *Title);

bool rc_Dmg(void);

void rc_DmgBgShades(int S0, int S1, int S2, int S3);

void rc_DmgSpriteShades(int Palette, int S1, int S2, int S3);

void bios__DmgBgColors(const rc_Color Ramp[RC_DMG_SHADES]);
void bios__DmgSpriteColors(int Palette, const rc_Color Ramp[RC_DMG_SHADES]);


/* --- Saves --------------------------------------------------------------- */

/* What the open found. */
enum {
    RC_SAVE_NEW = 0,    /* no save yet: save RAM is zeros, there is no metadata */
    RC_SAVE_LOADED,     /* the save was read into the working copy */
    RC_SAVE_LOCKED,     /* the save has another key: nothing was read, commits fail */
    RC_SAVE_DAMAGED,    /* the save can't be read: nothing was read, commits fail */
    RC_SAVE_BAD_ID,     /* the UUID is not one: commits fail */
    RC_SAVE_NOT_OPEN    /* nothing is open yet */
};

int bios__SaveOpen(const char *Uuid, uint16_t Key, int Size);

bool bios__SaveStamp(const char *Title, const char *Version, const char *Company,
                     const char *Year);

int rc_SaveState(void);

void *rc_SaveData(void);

int rc_SaveSize(void);

void rc_SaveRevert(void);

bool rc_SaveMetaSet(const char *Name, const void *Data, int Size);

void rc_SaveMetaClear(const char *Name);

bool rc_SaveCommit(void);

bool rc_SaveExists(const char *Uuid);

int rc_SaveMetaGet(const char *Uuid, const char *Name, void *Out, int Size);


/* --- Debug --------------------------------------------------------------- */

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

typedef struct rc_LineInfo {
    int Covering;                               /* visible sprites covering the line */
    int DrawnCount;                             /* 0..10 */
    int DroppedCount;                           /* Covering - DrawnCount */
    uint8_t Drawn[RC_MAX_SPRITES_PER_LINE];     /* sprite indexes, in table order */
    uint8_t Dropped[RC_MAX_SPRITES];            /* sprite indexes, in table order */
} rc_LineInfo;

typedef struct rc_ChannelInfo {
    bool  Active;
    int   Period;        /* current period, after any sweep */
    float FrequencyHz;   /* tone frequency, or LFSR clock for noise */
    int   Volume;        /* envelope volume (pulse and noise) */
    int   Duty;          /* CH1, CH2 */
    int   EnvDir;
    int   EnvPace;
    int   LengthLeft;    /* 1/256 s ticks left, 0 = no length limit */
    int   Pan;           /* RC_PAN_... */
    int   SweepPace;     /* CH1, CH2 */
    int   SweepDir;      /* CH1, CH2 */
    int   SweepShift;    /* CH1, CH2 */
    int   WaveLevel;     /* CH3, and CH4, CH5 as waves */
    bool  Noise;         /* CH4, CH5 playing noise */
    int   NoiseWidth;    /* noise */
    int   NoiseShift;    /* noise */
    int   NoiseDivisor;  /* noise */
} rc_ChannelInfo;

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
bool rc__DbgWaveVolume(int Channel);
void rc__DbgInput(rc_InputInfo *Out);
rc_Color rc__DbgPixel(int x, int y);
const int16_t *rc__DbgAudio(void);
void rc__DbgOverlay(bool Show);
void rc__DbgPrint(void);

#ifdef RC_DEBUG

static inline void rc_DebugUsage(rc_Usage *Out) { rc__DbgUsage(Out); }

static inline void rc_DebugLine(int Line, rc_LineInfo *Out) { rc__DbgLine(Line, Out); }

static inline int rc_DebugDropped(int Out[RC_MAX_SPRITES]) { return rc__DbgDropped(Out); }

static inline int rc_DebugSpriteDroppedLines(int Sprite) { return rc__DbgSpriteDroppedLines(Sprite); }

static inline void rc_DebugChannel(int Channel, rc_ChannelInfo *Out) { rc__DbgChannel(Channel, Out); }

static inline void rc_DebugInput(rc_InputInfo *Out) { rc__DbgInput(Out); }

static inline rc_Color rc_DebugPixel(int x, int y) { return rc__DbgPixel(x, y); }

static inline const int16_t *rc_DebugAudio(void) { return rc__DbgAudio(); }

static inline void rc_DebugOverlay(bool Show) { rc__DbgOverlay(Show); }

static inline void rc_DebugPrint(void) { rc__DbgPrint(); }

/* --- Checked versions of the SDK functions -------------------------------- */

#define RC__WARN_IF(Cond, ...) \
    do { if (Cond) rc__DbgWarn(File, Line, __VA_ARGS__); } while (0)
#define RC__RANGE(Name, v, Lo, Hi) \
    RC__WARN_IF((v) < (Lo) || (v) > (Hi), "%s %d is outside %d..%d", Name, (int)(v), (int)(Lo), (int)(Hi))
#define RC__BANK(b) \
    RC__WARN_IF((b) < 0 || (b) >= (rc_BankCount)(), "bank %d doesn't exist (%d banks set up)", (b), (rc_BankCount)())

/* Calls that exist in only one kind of build. */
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
static inline void rc__CheckAudioNote(const char *File, int Line, int Ch, const rc_Voice *v) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH5);
    RC__WARN_IF(!v, "voice is NULL");
    if (v) {
        bool Noise = (Ch == RC_CH4 || Ch == RC_CH5) && v->Noise;
        bool Wave  = Ch >= RC_CH3 && !Noise;
        int MaxLen = Wave ? RC_WAVE_LENGTH_MAX : RC_PULSE_LENGTH_MAX;
        RC__RANGE("noise", v->Noise, 0, 1);
        RC__RANGE("length", v->Length, 0, MaxLen);
        if (!Noise) RC__RANGE("period", v->Period, 0, RC_PERIOD_MAX);
        if (!Wave) {
            RC__RANGE("volume", v->Volume, 0, RC_VOLUME_MAX);
            RC__RANGE("envelope direction", v->EnvDir, RC_ENV_DOWN, RC_ENV_UP);
            RC__RANGE("envelope pace", v->EnvPace, 0, RC_ENV_PACE_MAX);
        }
        if (Ch == RC_CH1 || Ch == RC_CH2) RC__RANGE("duty", v->Duty, RC_DUTY_12, RC_DUTY_75);
        if (Ch == RC_CH1 || Ch == RC_CH2) {
            RC__RANGE("sweep pace", v->SweepPace, 0, RC_SWEEP_PACE_MAX);
            RC__RANGE("sweep direction", v->SweepDir, RC_SWEEP_UP, RC_SWEEP_DOWN);
            RC__RANGE("sweep shift", v->SweepShift, 0, RC_SWEEP_SHIFT_MAX);
        }
        if (Wave) RC__RANGE("wave level", v->WaveLevel, RC_WAVE_MUTE, RC_WAVE_25);
        if (Noise) {
            RC__RANGE("noise width", v->NoiseWidth, RC_NOISE_15BIT, RC_NOISE_7BIT);
            RC__RANGE("noise shift", v->NoiseShift, 0, RC_NOISE_SHIFT_MAX);
            RC__RANGE("noise divisor", v->NoiseDivisor, 0, RC_NOISE_DIVISOR_MAX);
        }
    }
    (rc_AudioNote)(Ch, v);
}
static inline void rc__CheckAudioStop(const char *File, int Line, int Ch) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH5);
    (rc_AudioStop)(Ch);
}
static inline void rc__CheckAudioPeriod(const char *File, int Line, int Ch, int p) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH5);
    RC__RANGE("period", p, 0, RC_PERIOD_MAX);
    (rc_AudioPeriod)(Ch, p);
}
static inline void rc__CheckAudioVolume(const char *File, int Line, int Ch, int v) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH5);
    if (rc__DbgWaveVolume(Ch)) RC__RANGE("wave level", v, RC_WAVE_MUTE, RC_WAVE_25);
    else RC__RANGE("volume", v, 0, RC_VOLUME_MAX);
    (rc_AudioVolume)(Ch, v);
}
static inline void rc__CheckAudioDuty(const char *File, int Line, int Ch, int d) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH2);
    RC__RANGE("duty", d, RC_DUTY_12, RC_DUTY_75);
    (rc_AudioDuty)(Ch, d);
}
static inline void rc__CheckAudioPan(const char *File, int Line, int Ch, int p) {
    RC__RANGE("channel", Ch, RC_CH1, RC_CH5);
    RC__RANGE("pan", p, RC_PAN_OFF, RC_PAN_BOTH);
    (rc_AudioPan)(Ch, p);
}
static inline void rc__CheckAudioMaster(const char *File, int Line, int l, int r) {
    RC__RANGE("left master volume", l, 0, RC_MASTER_MAX);
    RC__RANGE("right master volume", r, 0, RC_MASTER_MAX);
    (rc_AudioMaster)(l, r);
}
static inline void rc__CheckAudioWave(const char *File, int Line, int Ch, const uint8_t *w) {
    RC__RANGE("wave channel", Ch, RC_CH3, RC_CH5);
    RC__WARN_IF(!w, "wave data is NULL");
    (rc_AudioWave)(Ch, w);
}
static inline void rc__CheckWaveEvents(const char *File, int Line, const rc_Audio *m) {
    uint32_t i;
    if (m->Events) for (i = 0; i < m->EventCount; i++)
        RC__WARN_IF(m->Events[i].Op == RC_AUDIO_WAVE && m->Events[i].Channel < RC_CH3,
                    "wave event %u is on a pulse channel", (unsigned)i);
}
static inline void rc__CheckMusicPlay(const char *File, int Line, const rc_Audio *m, int32_t LoopFrame) {
    RC__WARN_IF(!m || (!m->Events && m->EventCount), "music data is NULL");
    if (m) {
        uint32_t i;
        RC__WARN_IF(m->FrameCount == 0, "music has no frames");
        RC__WARN_IF(LoopFrame != RC_MUSIC_NO_LOOP &&
                    (LoopFrame < 0 || (uint32_t)LoopFrame >= m->FrameCount),
                    "music loop frame %d is outside the music", (int)LoopFrame);
        if (m->Events) for (i = 1; i < m->EventCount; i++)
            RC__WARN_IF(m->Events[i].Frame < m->Events[i - 1].Frame, "music event %u is out of order", (unsigned)i);
        rc__CheckWaveEvents(File, Line, m);
    }
    (rc_MusicPlay)(m, LoopFrame);
}
static inline void rc__CheckSfxPlay(const char *File, int Line, const rc_Audio *m) {
    RC__WARN_IF(!m || (!m->Events && m->EventCount), "sound effect data is NULL");
    if (m) {
        uint32_t i;
        RC__WARN_IF(m->FrameCount == 0, "sound effect has no frames");
        if (m->Events) for (i = 1; i < m->EventCount; i++)
            RC__WARN_IF(m->Events[i].Frame < m->Events[i - 1].Frame, "sound effect event %u is out of order", (unsigned)i);
        rc__CheckWaveEvents(File, Line, m);
    }
    (rc_SfxPlay)(m);
}
static inline void rc__CheckButtons(const char *File, int Line, int b) {
    RC__WARN_IF(b < 0 || b > RC_BTN_ALL, "button mask 0x%X has bits outside the 8 inputs", (unsigned)b);
}
static inline bool rc__CheckHeld(const char *File, int Line, int b)     { rc__CheckButtons(File, Line, b); return (rc_Held)(b); }
static inline bool rc__CheckPressed(const char *File, int Line, int b)  { rc__CheckButtons(File, Line, b); return (rc_Pressed)(b); }
static inline bool rc__CheckReleased(const char *File, int Line, int b) { rc__CheckButtons(File, Line, b); return (rc_Released)(b); }
static inline void rc__CheckInputFeed(const char *File, int Line, int b) { rc__CheckButtons(File, Line, b); (rc_InputFeed)(b); }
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
#define rc_AudioNote(...)       rc__CheckAudioNote(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioStop(...)       rc__CheckAudioStop(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioPeriod(...)     rc__CheckAudioPeriod(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioVolume(...)     rc__CheckAudioVolume(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioDuty(...)       rc__CheckAudioDuty(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioPan(...)        rc__CheckAudioPan(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioMaster(...)     rc__CheckAudioMaster(__FILE__, __LINE__, __VA_ARGS__)
#define rc_AudioWave(...)       rc__CheckAudioWave(__FILE__, __LINE__, __VA_ARGS__)
#define rc_MusicPlay(...)       rc__CheckMusicPlay(__FILE__, __LINE__, __VA_ARGS__)
#define rc_SfxPlay(...)         rc__CheckSfxPlay(__FILE__, __LINE__, __VA_ARGS__)
#define rc_Held(...)            rc__CheckHeld(__FILE__, __LINE__, __VA_ARGS__)
#define rc_Pressed(...)         rc__CheckPressed(__FILE__, __LINE__, __VA_ARGS__)
#define rc_Released(...)        rc__CheckReleased(__FILE__, __LINE__, __VA_ARGS__)
#define rc_InputFeed(...)       rc__CheckInputFeed(__FILE__, __LINE__, __VA_ARGS__)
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
