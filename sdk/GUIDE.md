# Roswell Color SDK: guide

This guide shows, by example, how to write, build, and run a game with the Roswell Color SDK. Every function,
setting, and rule it uses is described in full in the reference, [`USAGE.md`](USAGE.md).

1. [A first game](#1-a-first-game)
2. [Building and running it](#2-building-and-running-it)
3. [The cartridge header](#3-the-cartridge-header)
4. [The game's frames](#4-the-games-frames)
5. [Tiles and banks](#5-tiles-and-banks)
6. [Background and window](#6-background-and-window)
7. [Sprites](#7-sprites)
8. [Sound effects and music](#8-sound-effects-and-music)
9. [Controls](#9-controls)
10. [The system clock](#10-the-system-clock)
11. [Saving progress](#11-saving-progress)
12. [A DMG game](#12-a-dmg-game)
13. [A debug build](#13-a-debug-build)
14. [Changing the firmware](#14-changing-the-firmware)

---

## 1. A first game

A ball that rolls left and right with the direction pad:

```c
#include "bios.h"

static const uint8_t Ball[RC_TILE_BYTES] = {
    0x3C, 0x3C, 0x7E, 0x42, 0xFF, 0x81, 0xFF, 0x81,
    0xFF, 0x81, 0xFF, 0x81, 0x7E, 0x42, 0x3C, 0x3C
};
static int BallX;

static void Frame(void *User)
{
    (void)User;
    if (rc_Held(RC_BTN_LEFT) && BallX > 0) BallX--;
    if (rc_Held(RC_BTN_RIGHT) && BallX < RC_SCREEN_WIDTH - 8) BallX++;
    rc_SpriteMove(0, BallX, 68);
}

void rc_GameStart(void)
{
    static const int Sizes[1] = { 1 };
    static const rc_Color Sky[4] = {
        RC_RGB(20, 26, 31), RC_RGB(0, 0, 0), RC_RGB(0, 0, 0), RC_RGB(0, 0, 0)
    };
    static const rc_Color BallColors[3] = {
        RC_RGB(31, 31, 31), RC_RGB(31, 8, 8), RC_RGB(8, 0, 0)
    };

    BallX = 76;
    rc_BgPalette(0, Sky);
    rc_BanksSetup(Sizes, 1);
    rc_BankLoad(0, 0, Ball, 1);
    rc_SpriteBind(0, 0, 0);
    rc_SpritePalette(0, BallColors);
    rc_SpriteSet(0, BallX, 68, 0, RC_SPRITE_PALETTE(0));
    rc_Run(Frame, NULL);
}
```

A game has no `main()`: the firmware has it. The firmware starts the console, shows the Zentec wordmark, opens
the game's save, and then calls the game's `rc_GameStart()`.

`rc_GameStart()` sets the console up once: a sky-blue background palette, a bank of one tile, bound to sprite
slot 0, a palette for the ball, and sprite 0. Its last call, `rc_Run()`, makes `Frame` the game's frame
function, called 60 times a second from the next frame on.

`Frame` changes only what moves. The library holds the picture, and draws it again each frame from what the
game has set, so there is no drawing to do.

---

## 2. Building and running it

Build the SDK with `make` ([USAGE.md, section 19](USAGE.md#19-building-the-sdk)), which puts the package
together in `rcsdk-v1.0.0/`. Then, in the game's folder:

1. Copy `rcsdk-v1.0.0/inc/bios.h` into the folder. Its top is the game's cartridge header
   ([section 3](#3-the-cartridge-header)).
2. Save the game above as `game.c`.
3. Compile the game and the firmware together, and link both libraries:

```sh
emcc -std=c99 -O2 -I. -Ircsdk-v1.0.0/inc -Ircsdk-v1.0.0/inc/rcsdk \
    game.c rcsdk-v1.0.0/bios/bios.c \
    rcsdk-v1.0.0/lib/rcsdk/librc.a rcsdk-v1.0.0/lib/raylib/libraylib.web.a \
    -sUSE_GLFW=3 -o game.html
```

`-I.` comes first so that the firmware, too, compiles against the game's own `bios.h`. The build writes
`game.html`, `game.js`, and `game.wasm`. A browser loads them from a web server:

```sh
emrun game.html
```

The wordmark fades in and out, or **Space** skips it, and the ball appears. The arrow keys roll it.

---

## 3. The cartridge header

The top of the game's `bios.h` says what the game is:

```c
#define BIOS_GAME_TITLE     "My game"           /* up to 63 characters */
#define BIOS_GAME_VERSION   "1.0"               /* up to 15 */
#define BIOS_GAME_COMPANY   "My company"        /* up to 31 */
#define BIOS_GAME_YEAR      "2026"              /* up to 8 */

// #define RC_DMG

// #define BIOS_SCHEMES        ART_DMG_SCHEMES
// #define BIOS_SCHEME_COUNT   ART_DMG_SCHEME_COUNT

#define BIOS_GAME_UUID      "00000000-0000-0000-0000-000000000000"
#define BIOS_GAME_KEY       0x0000

#define BIOS_SAVE_SIZE      8192        /*   8 KB */
```

1. **The game.** Fill in the title, version, company, and year, in printable ASCII. The title is also the
   page's title. Text too long for its limit stops the build.
2. **A DMG game** uncomments `RC_DMG`, and may name color schemes ([section 12](#12-a-dmg-game)).
3. **The save's name.** Make a UUID once, as the game is begun, with `uuidgen` or Python's `uuid.uuid4()`,
   and keep it for the life of the game: it is how the game finds its save. Until it is set, the game saves
   nothing, because the all-zero UUID is refused.
4. **The key.** Pick any 16-bit number, such as `0x5A3C`. Only a game with the same key can write over the
   save.
5. **The save's size.** Leave one `BIOS_SAVE_SIZE` line uncommented: 0, or a power of two from 4 KB to 128 KB.
   A game with nothing of its own to save picks 0, and still appears in a catalog of saves.

---

## 4. The game's frames

`rc_GameStart()` runs inside a frame, on a reset console with the save open. A game can have several frame
functions, and switch between them with `rc_Run()`, which takes effect from the next frame:

```c
static bool StartLetGo;

static void PlayFrame(void *User)
{
    (void)User;
    /* ...the game... */
}

static void TitleFrame(void *User)
{
    (void)User;
    if (!rc_Held(RC_BTN_START))
        StartLetGo = true;
    if (StartLetGo && rc_Pressed(RC_BTN_START))
        rc_Run(PlayFrame, NULL);
}

void rc_GameStart(void)
{
    PlayerX = 40;                   /* starting values, set here */
    StartLetGo = false;
    /* ...tiles, palettes, maps, sprites... */
    rc_Run(TitleFrame, NULL);
}
```

**The press that skips the wordmark.** A button still held as the console is handed over reads as pressed on
the game's first frame, so the **Start** that skipped the wordmark would also pass the title screen. The title
screen above waits until **Start** has been let go before it takes a press.

**Starting values.** `bios_Again()` is a soft reset: from the next frame, the wordmark shows again, the save
is reopened, and `rc_GameStart()` is called again. Variables set in `rc_GameStart()`, rather than where they
are declared, start over with it.

---

## 5. Tiles and banks

A tile is 8 by 8 pixels of values 0 to 3, in 16 bytes: two bytes a row, from the top. The first byte holds
each pixel's low bit and the second its high bit, with the leftmost pixel in bit 7:

```c
/* A row of pixels 0 1 2 3 0 1 2 3: low bits 01010101, high bits 00110011. */
static const uint8_t Row[2] = { 0x55, 0x33 };
```

The video memory holds 768 tiles. A game divides it into banks, loads its tiles into them, and binds banks to
slots. The background and window have two slots, and so do the sprites:

```c
enum { BANK_FONT, BANK_LEVEL, BANK_PLAYER };

static void LoadTiles(void)
{
    static const int Sizes[3] = { FONT_TILES, LEVEL_TILES, PLAYER_TILES };

    rc_BanksSetup(Sizes, 3);
    rc_BankLoad(BANK_FONT, 0, FontTiles, FONT_TILES);
    rc_BankLoad(BANK_LEVEL, 0, LevelTiles, LEVEL_TILES);
    rc_BankLoad(BANK_PLAYER, 0, PlayerTiles, PLAYER_TILES);

    rc_BgBind(0, BANK_LEVEL, 0);        /* the level's cells use slot 0 */
    rc_BgBind(1, BANK_FONT, 0);         /* text uses slot 1 */
    rc_SpriteBind(0, BANK_PLAYER, 0);
}
```

A bank is bound from one of its tiles, and through the slot, tile index *i* is the *i*th tile from there.
Binding the bank from a later tile shifts every index, which swaps a whole set of tiles at once.

**Animated tiles.** Tiles can be loaded at any time. Every cell that shows a tile changes with it, so loading
the next frame of an animation over the same tiles animates them everywhere:

```c
/* Four frames of four water tiles, one frame after another. */
static void AnimateWater(void)
{
    uint32_t Step = rc_FrameCount() / 8 % 4;

    if (rc_FrameCount() % 8 == 0)
        rc_BankLoad(BANK_LEVEL, WATER_FIRST, WaterFrames + Step * 4 * RC_TILE_BYTES, 4);
}
```

---

## 6. Background and window

The background and the window are each a map of 32 by 32 cells. A cell holds a tile index and attributes: the
palette, the slot, the flips, and priority over sprites.

**Text.** With the font in slot 1, starting at the space, a string becomes a row of cells:

```c
static void Print(int Layer, int x, int y, const char *Text)
{
    rc_MapEntry Cell;

    Cell.Attr = RC_MAP_SLOT1 | RC_MAP_PALETTE(1);
    for (; *Text; Text++, x++) {
        Cell.Tile = (uint8_t)(*Text - ' ');     /* the font starts at the space */
        rc_MapSet(Layer, x, y, Cell);
    }
}
```

**A status bar.** The window covers everything to the right of and below its corner, and does not scroll, so
it makes a status bar across the bottom of the screen while the background scrolls behind it:

```c
static void ShowStatusBar(void)
{
    rc_WindowPosition(0, RC_SCREEN_HEIGHT - 16);    /* the bottom two rows of tiles */
    rc_WindowShow(true);
    Print(RC_LAYER_WINDOW, 1, 0, "SCORE 000000");
}
```

**A level wider than the map.** The screen is 20 cells wide and the map 32, and the background repeats at its
edges. A level of any width scrolls through it by writing each column of the level into the map just before
the column comes into view:

```c
static void DrawColumn(int Column)
{
    rc_MapEntry Cell = { 0, 0 };
    int y;

    if (Column < 0 || Column >= LEVEL_WIDTH) return;
    for (y = 0; y < LEVEL_HEIGHT; y++) {
        Cell.Tile = Level[y][Column];
        rc_MapSet(RC_LAYER_BG, Column % RC_MAP_SIZE, y, Cell);
    }
}

static void ScrollTo(int x)
{
    CameraX = x;
    while (DrawnColumn < CameraX / 8 + 21)  /* the screen's 20 columns, and one more */
        DrawColumn(DrawnColumn++);
    rc_BgScroll(CameraX, 0);
}
```

The scroll wraps at 256, so `rc_BgScroll()` takes the camera's position as it is.

---

## 7. Sprites

There are 40 sprites, 8 by 8 or, for all of them at once, 8 by 16. A sprite's position is the screen pixel of
its top-left corner.

**A player.** An 8 by 16 sprite is a pair of tiles: an even index and the one after it. Two frames of a walk
are tiles 0 and 1, then 2 and 3, and `RC_FLIP_X` turns the player around:

```c
static void DrawPlayer(void)
{
    uint8_t Attr = RC_SPRITE_PALETTE(0);

    if (FacingLeft) Attr |= RC_FLIP_X;
    rc_SpriteSet(0, PlayerX, PlayerY, (uint8_t)(Step * 2), Attr);
}
```

This takes `rc_SpriteSize(RC_SPRITE_8X16)` in `rc_GameStart()`.

**Ten on a line.** Only the first ten sprites in the table that cover a line are drawn on it, and the rest
vanish there. Twelve enemies in a row lose the last two. Giving the enemies different places in the table each
frame spreads the loss, so that they flicker instead:

```c
static void DrawEnemies(void)
{
    int i;

    for (i = 0; i < ENEMIES; i++) {
        int Entry = 1 + (i + (int)rc_FrameCount()) % ENEMIES;
        rc_SpriteSet(Entry, Enemy[i].x, Enemy[i].y, ENEMY_TILE, RC_SPRITE_PALETTE(1));
    }
}
```

Sprite 0, the player, stays first, so it is always drawn. A sprite counts on every line it covers, even off
screen to the side: to take one off its lines, hide it with `rc_SpriteShow()`.

---

## 8. Sound effects and music

**Audio** is a table of events, sorted by frame, which the library plays one frame at a time. A sound effect
and music are both written this way, and how they are played makes the difference.

**A sound effect** is a sound the game plays each time something happens: a jump, a hit, a coin picked up.
It is a single note or a short sequence of notes, played once with `rc_SfxPlay()`. A note is an `rc_Voice`,
with its unused fields zero. A jump is one note, on a pulse channel with the sweep, rising in pitch as it
fades:

```c
static const rc_AudioEvent JUMP_EVENTS[] = {
    { .Frame = 0, .Channel = RC_CH1, .Op = RC_AUDIO_NOTE,
      .Voice = { .Period = 1100, .Length = 16, .Volume = 12, .EnvPace = 2, .Duty = RC_DUTY_50,
                 .SweepPace = 1, .SweepDir = RC_SWEEP_UP, .SweepShift = 4 } },
};

static const rc_Audio JUMP = { JUMP_EVENTS, 1, 4 };
```

A pulse channel sounds 131072 / (2048 − *period*) Hz, so the period for *f* Hz is 2048 − 131072 / *f*: 440 Hz
is 1750. The note starts at 138 Hz and lasts 1/16 of a second, which the effect's 4 frames cover. Every 1/128
of a second the sweep adds a sixteenth of the period, and the pitch rises to about 350 Hz. A sweep that would
carry the period past 2047 stops the note, so a rising sweep starts low. A hit is one note on channel 4,
playing noise:

```c
static const rc_AudioEvent HIT_EVENTS[] = {
    { .Frame = 0, .Channel = RC_CH4, .Op = RC_AUDIO_NOTE,
      .Voice = { .Length = 8, .Volume = 15, .EnvPace = 1,
                 .Noise = 1, .NoiseShift = 4, .NoiseDivisor = 1 } },
};

static const rc_Audio HIT = { HIT_EVENTS, 1, 2 };
```

Channels 4 and 5 each play one of two kinds of note. With `Noise` 1 it is noise, as in the hit. With `Noise`
0 it is a wave of 24 samples, whose period for *f* Hz is 2048 − 262144 / (3 × *f*). Its shape is loaded with
`rc_AudioWave(RC_CH4, shape)`, in 12 bytes.

A coin is two quick notes that fade:

```c
static const rc_AudioEvent COIN_EVENTS[] = {
    { .Frame = 0, .Channel = RC_CH2, .Op = RC_AUDIO_NOTE,
      .Voice = { .Period = 1915, .Volume = 12, .Duty = RC_DUTY_25 } },  /* B5 */
    { .Frame = 5, .Channel = RC_CH2, .Op = RC_AUDIO_PERIOD, .Value = 1949 },  /* E6 */
    { .Frame = 12, .Channel = RC_CH2, .Op = RC_AUDIO_VOLUME, .Value = 5 },
};

static const rc_Audio COIN = {
    COIN_EVENTS, sizeof COIN_EVENTS / sizeof COIN_EVENTS[0], 20
};
```

`rc_SfxPlay(&JUMP)`, `rc_SfxPlay(&HIT)`, and `rc_SfxPlay(&COIN)` play them. Each holds the channels its events
name for as many frames as it is long.

**Music** plays until it is stopped. This tune is a bass line on channel 3, which takes its 32-sample shape
from wave RAM, and a melody on the second pulse channel. The bass slides from A to E with `RC_AUDIO_PERIOD`,
which changes the pitch without restarting the note:

```c
static const uint8_t TRIANGLE[RC_WAVE_BYTES] = {
    0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
    0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54, 0x32, 0x10
};

static const rc_AudioEvent TUNE_EVENTS[] = {
    { .Frame = 0,  .Channel = RC_CH3, .Op = RC_AUDIO_WAVE, .Wave = TRIANGLE },
    { .Frame = 0,  .Channel = RC_CH3, .Op = RC_AUDIO_NOTE,
      .Voice = { .Period = 1750, .WaveLevel = RC_WAVE_100 } },          /* A3 */
    { .Frame = 0,  .Channel = RC_CH2, .Op = RC_AUDIO_NOTE,
      .Voice = { .Period = 1750, .Volume = 10, .EnvPace = 3, .Duty = RC_DUTY_50 } },  /* A4 */
    { .Frame = 30, .Channel = RC_CH2, .Op = RC_AUDIO_NOTE,
      .Voice = { .Period = 1812, .Volume = 10, .EnvPace = 3, .Duty = RC_DUTY_50 } },  /* C#5 */
    { .Frame = 60, .Channel = RC_CH3, .Op = RC_AUDIO_PERIOD, .Value = 1650 },          /* E3 */
    { .Frame = 60, .Channel = RC_CH2, .Op = RC_AUDIO_NOTE,
      .Voice = { .Period = 1849, .Volume = 10, .EnvPace = 3, .Duty = RC_DUTY_50 } },  /* E5 */
    { .Frame = 90, .Channel = RC_CH2, .Op = RC_AUDIO_NOTE,
      .Voice = { .Period = 1812, .Volume = 10, .EnvPace = 3, .Duty = RC_DUTY_50 } },  /* C#5 */
};

static const rc_Audio TUNE = {
    TUNE_EVENTS, sizeof TUNE_EVENTS / sizeof TUNE_EVENTS[0], 120
};
```

The tune is 120 frames, two seconds. `rc_MusicPlay(&TUNE, 0)` starts it and repeats it from frame 0 until
`rc_MusicStop()` stops it. A later frame in place of 0 plays an introduction once and repeats the rest, and
`RC_MUSIC_NO_LOOP` plays the whole tune once. The same period sounds an octave lower on channel 3, whose
period for *f* Hz is 2048 − 65536 / *f*.

**Sharing the channels.** A sound effect takes its channels even while the music is using them. The coin takes
channel 2 from this tune: the tune plays on unheard there, and is heard again, as far along as it has got,
when the coin ends. `rc_AudioNote()` plays one note on a channel directly, without a table. It does not hold
the channel, so the music's next note there replaces it.

---

## 9. Controls

`rc_Pressed()` is true on the frame a button goes down, and suits actions that happen once a press.
`rc_Held()` is true for as long as it is down, and suits movement. Both take several buttons at once, and are
true if any of them is:

```c
if (rc_Pressed(RC_BTN_A)) rc_SfxPlay(&JUMP);
if (rc_Held(RC_BTN_LEFT))  { PlayerX--; FacingLeft = true; }
if (rc_Held(RC_BTN_RIGHT)) { PlayerX++; FacingLeft = false; }
if (rc_Held(RC_BTN_LEFT | RC_BTN_RIGHT)) Step = (int)(rc_FrameCount() / 8 % 2);
```

Of Left and Right, only the one pressed last is held, so a player who rolls from one to the other turns at
once. Up and Down are the same.

**A demonstration.** `rc_InputFeed()` stands in for the player, from the next frame on. Ten seconds after the
game starts, a title screen can play a recorded run, one input a frame, through the game's own frame function:

```c
static const uint8_t DEMO_INPUTS[] = {
    RC_BTN_RIGHT, RC_BTN_RIGHT, RC_BTN_RIGHT | RC_BTN_A, RC_BTN_RIGHT, 0, 0
};
static unsigned DemoAt;

static void DemoFrame(void *User)
{
    if (DemoAt == sizeof DEMO_INPUTS) {
        rc_InputFeedStop();
        rc_Run(TitleFrame, NULL);
        return;
    }
    rc_InputFeed(DEMO_INPUTS[DemoAt++]);
    PlayFrame(User);
}
```

With this in `TitleFrame`:

```c
if (rc_FrameCount() == 600) {
    DemoAt = 0;
    rc_Run(DemoFrame, NULL);
}
```

While the input is fed, the player's buttons are not read, so the demonstration runs to its end.

---

## 10. The system clock

The library has no random numbers of its own. A game seeds its own generator from the time of day, and can
print the seed to replay a run:

```c
static uint32_t Seed;

static uint32_t Random(void)
{
    Seed = Seed * 1664525u + 1013904223u;
    return Seed >> 16;
}

void rc_GameStart(void)
{
    Seed = rc_SystemClock();
    printf("seed %u\n", (unsigned)Seed);    /* printed to the browser's console */
    /* ... */
}
```

Two runs begun in the same second share a seed. The system counter tells apart the frames within a second, and
no two players press **Start** on the same one, so mixing it in at that press sets their runs apart:

```c
if (StartLetGo && rc_Pressed(RC_BTN_START)) {
    Seed ^= rc_SystemCounter();
    rc_MusicPlay(&TUNE, 0);
    rc_Run(PlayFrame, NULL);
}
```

The clock also tells the days apart, for something that changes once a day:

```c
uint32_t Day = rc_SystemClock() / 86400;    /* a new day at midnight UTC */
```

---

## 11. Saving progress

By `rc_GameStart()`, the firmware has opened the game's save. Save RAM is a block of bytes that the game lays
out as it likes, most simply as a struct:

```c
typedef struct {
    uint32_t HiScore;
    uint8_t  Level;
} Progress;

typedef char ProgressFits[sizeof(Progress) <= BIOS_SAVE_SIZE ? 1 : -1];
```

The second line stops the build if the struct grows past the save. `rc_SaveData()` is the working copy, which
the game reads and changes in place. On the game's first run it is zeros:

```c
Progress *Save = rc_SaveData();

if (rc_SaveState() == RC_SAVE_NEW)
    Save->Level = 1;
```

Nothing is stored until `rc_SaveCommit()`, which writes the whole save at once. It can fail, as when the
browser's storage is full, and the player should be told:

```c
static void SaveHiScore(uint32_t Score)
{
    Progress *Save = rc_SaveData();

    Save->HiScore = Score;
    rc_SaveMetaSet("hiscore", &Score, sizeof Score);
    if (!rc_SaveCommit())
        ShowMessage("NOT SAVED");
}
```

**Metadata** are named entries that any game can read. Above, the high score is also kept as `hiscore`, where
another game can find it by this game's UUID. Each save also holds the console's entries, such as its `title`:

```c
#define OTHER_GAME "0b6d2f6e-1c43-4f7a-8d2e-9a3b5c7d1e2f"

static void ReadOtherGame(void)
{
    uint32_t Theirs;
    char Title[RC_SAVE_TITLE_MAX + 1];
    int n;

    if (rc_SaveMetaGet(OTHER_GAME, "hiscore", &Theirs, sizeof Theirs) == sizeof Theirs)
        printf("their hiscore %u\n", (unsigned)Theirs);
    n = rc_SaveMetaGet(OTHER_GAME, "title", Title, RC_SAVE_TITLE_MAX);
    if (n >= 0) {
        Title[n] = '\0';                    /* entries carry no closing zero */
        printf("their title %s\n", Title);
    }
}
```

**When the save cannot be used.** `rc_SaveState()` is `RC_SAVE_LOCKED` if another game with another key holds
this UUID, and `RC_SAVE_DAMAGED` if the save cannot be read. Either way the game starts from zeros and its
commits fail, so it should say so before the player puts in any time.

---

## 12. A DMG game

A DMG game runs on the older machine inside the console: 384 tiles, one slot each for the background and the
sprites, one background palette, two sprite palettes, and four shades in place of colors. Turn it on in the
cartridge header:

```c
#define RC_DMG
```

**Shades.** A DMG game never names a color. Each pixel value chooses a shade through a selector, and the
player's scheme decides what the shades look like. A game fades by rewriting the selectors:

```c
static const uint8_t FADE_OUT[4][4] = {
    { 0, 1, 2, 3 }, { 0, 0, 1, 2 }, { 0, 0, 0, 1 }, { 0, 0, 0, 0 }
};

static int Fading = -1;     /* the frame of the fade, or -1 */

static void Frame(void *User)
{
    (void)User;
    if (rc_Pressed(RC_BTN_START)) Fading = 0;
    if (Fading >= 0 && Fading < 32) {
        const uint8_t *s = FADE_OUT[Fading / 8];
        rc_DmgBgShades(s[0], s[1], s[2], s[3]);
        Fading++;
    }
}
```

Sprite palettes 0 and 1 have selectors of their own, for pixel values 1 to 3:

```c
rc_DmgSpriteShades(1, 3, 2, 1);     /* sprite palette 1, its shades reversed */
```

**Schemes.** Without schemes, a DMG game is shown in the DMG's own greens. With them, the player picks one
while the wordmark is up. A scheme is four colors each for the background and the two sprite palettes, shade 0
first. The game's `art.h`, which `bios.h` includes, declares them:

```c
typedef struct art_Scheme {
    const char *Name;
    rc_Color Bg[RC_DMG_SHADES];     /* the background's ramp, shade 0 first */
    rc_Color Obp0[RC_DMG_SHADES];   /* sprite palette 0's */
    rc_Color Obp1[RC_DMG_SHADES];   /* sprite palette 1's */
} art_Scheme;
#define ART_DMG_SCHEME_COUNT 2
extern const art_Scheme ART_DMG_SCHEMES[ART_DMG_SCHEME_COUNT];
```

The game's art data defines them:

```c
#define GRAY  { RC_RGB(31, 31, 31), RC_RGB(21, 21, 21), RC_RGB(10, 10, 10), RC_RGB(0, 0, 0) }
#define SEPIA { RC_RGB(31, 28, 22), RC_RGB(24, 19, 12), RC_RGB(14, 9, 5), RC_RGB(5, 3, 1) }

const art_Scheme ART_DMG_SCHEMES[ART_DMG_SCHEME_COUNT] = {
    { "Gray", GRAY, GRAY, GRAY },
    { "Sepia", SEPIA, SEPIA, GRAY },
};
```

The cartridge header names them, by uncommenting its two lines:

```c
#define BIOS_SCHEMES        ART_DMG_SCHEMES
#define BIOS_SCHEME_COUNT   ART_DMG_SCHEME_COUNT
```

The count must be a plain number, which the firmware tests with `#if`.

While the wordmark is up, the player holds **A**, **B**, and **C** and presses **Up** or **Down** to step
through the schemes. The wordmark is drawn in each one, with the four shades in blocks under it, and waits
while the player picks. `bios_Scheme()` tells the game which scheme was picked.

---

## 13. A debug build

Add `-DRC_DEBUG` to the build, for every file, the firmware's included:

```sh
emcc -std=c99 -O2 -DRC_DEBUG -I. -Ircsdk-v1.0.0/inc -Ircsdk-v1.0.0/inc/rcsdk \
    game.c rcsdk-v1.0.0/bios/bios.c \
    rcsdk-v1.0.0/lib/rcsdk/librc.a rcsdk-v1.0.0/lib/raylib/libraylib.web.a \
    -sUSE_GLFW=3 -o game.html
```

Each call that goes past a limit then prints a warning to the browser's console, naming the file and line of
the call:

```
[rc] game.c:88: sprite palette 9 is outside 0..7
```

A panel at the top-left of the page shows the banks, tiles, sprites, and colors in use, the busiest line, the
channels, and the inputs. `rc_DebugOverlay(false)` hides it. Sprites that the ten-on-a-line rule drops are
printed as the set of them changes, and `rc_DebugLine()` tells which sprites cover a given line.

The `rc_Debug` functions can stay in a release build, where they do nothing.

---

## 14. Changing the firmware

The firmware is source that the game compiles in, so a game can change it: copy `bios/bios.c` into the game's
folder and compile that copy in its place.

| To change | In `bios.c` |
| --- | --- |
| The wordmark | `TILES[]`, its tiles, and `WORD[]`, the tile of each letter. `Setup()` writes them into the background map at `LOGO_X`, `LOGO_Y`. |
| The colors of the wordmark | `COLORS[]`, for a color game |
| The timing | `FADE` and `HOLD`, in frames |
| The fade | `Paint()`, which fades a color game's palette and steps a DMG game's shades |
| The scheme picker | `Step()`, which reads the buttons, and `Apply()`, which hands the console the colors of a scheme |

Whatever else changes, the firmware keeps what the game depends on: `main()`, which starts the console with
`bios__Init()` or `bios__DmgInit()`, and the hand-over, which resets the console, opens the save, writes the
console's entries into it, and calls `rc_GameStart()`.
