# Roswell Color SDK: guide

How to write, build and run a game, with examples. Every function, setting and rule named here is
described in full in [`USAGE.md`](USAGE.md).

1. [A first game](#1-a-first-game)
2. [Building and running it](#2-building-and-running-it)
3. [The cartridge header](#3-the-cartridge-header)
4. [The game's entry point](#4-the-games-entry-point)
5. [Art and audio from the editors](#5-art-and-audio-from-the-editors)
6. [Tiles by hand](#6-tiles-by-hand)
7. [Music by hand](#7-music-by-hand)
8. [The system clock](#8-the-system-clock)
9. [Saving progress](#9-saving-progress)
10. [A DMG game](#10-a-dmg-game)
11. [A debug build](#11-a-debug-build)
12. [Changing the BIOS](#12-changing-the-bios)

---

## 1. A first game

A sprite that moves left and right with the d-pad:

```c
#include "bios.h"           // the game's header; it includes rc_dev.h

static const uint8_t Art[16] = { 0xFF,0x00, 0x81,0x7E, 0x81,0x7E, 0x81,0x7E,
                                 0x81,0x7E, 0x81,0x7E, 0x81,0x7E, 0xFF,0x00 };
static int Px;

static void Frame(void *User) {
    (void)User;
    if (rc_Held(RC_BTN_LEFT))  Px--;
    if (rc_Held(RC_BTN_RIGHT)) Px++;
    rc_SpriteMove(0, Px, 68);
}

void rc_GameStart(void) {   // the BIOS calls this once it has booted
    static const int BankSizes[1] = { 16 };
    static const rc_Color Colors[3] = {
        RC_RGB(31,31,31), RC_RGB(31,0,0), RC_RGB(0,0,0) };

    Px = 76;
    rc_BanksSetup(BankSizes, 1);
    rc_BankLoad(0, 0, Art, 1);
    rc_SpriteBind(0, 0, 0);
    rc_SpritePalette(0, Colors);
    rc_SpriteSet(0, Px, 68, 0, RC_SPRITE_PALETTE(0));
    rc_Run(Frame, NULL);    // the game takes the frames from here
}
```

A game has no `main()`: the BIOS has it. The BIOS starts the console as the game's cartridge header says,
runs the boot sequence, opens the game's save, and hands over by calling `rc_GameStart()`.

A game includes `bios.h` in place of `rc_dev.h`, first in each of its own files: its cartridge header gives
the game's title, says whether it is a DMG game, and names its save, the save's key and how much save RAM it
has.

`rc_GameStart()` sets everything up once and installs `Frame`. From then on the game changes only what
moves: the frame function moves the sprite, and the console redraws it. There is no per-frame draw call.

---

## 2. Building and running it

Compile the game with the BIOS's `bios/bios.c`, link against `librc.a` and `libraylib.web.a` with `emcc`:

```
emcc -std=c99 -Iinc -Iinc/rcsdk game.c bios/bios.c lib/rcsdk/librc.a ...
```

Then open the generated page through a local web server.

A game project with a Makefile builds with `make` at the project root; the project's Makefile lists its
targets. It compiles the game's source with Emscripten and writes the page, its `.js` and its `.wasm` to
`build/`, and `make host` serves it.

Programs are compiled as strict C99 (`-std=c99`), where Emscripten's `EM_ASM` macro is unavailable. Use
`EM_JS` instead if you need it.

---

## 3. The cartridge header

The top of `bios.h` is the game's cartridge header. Copy `bios.h` into the game and fill it in:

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

1. **The game.** Set the title, version, company and year, in printable ASCII. Text longer than the save
   keeps does not build.
2. **The save's name.** Make a UUID once, when the game is made (`uuidgen`, or Python's `uuid.uuid4()`),
   and never change it, or the game loses its save. Until it is set, the game saves nothing: the console
   refuses the all-zero UUID.
3. **The key.** Pick any two bytes, such as `0x5a3c`.
4. **The save's size.** Leave exactly one `BIOS_SAVE_SIZE` line uncommented: 0, or 4 KB to 128 KB. A game
   that saves nothing of its own can pick 0 and still shows up in a catalog of saves.
5. **A DMG game** uncomments `RC_DMG` ([section 10](#10-a-dmg-game)), and may name color schemes for the
   player to pick from.

---

## 4. The game's entry point

`rc_GameStart()` runs inside a frame, on a clean console at frame 0, with the save open. Calling `rc_Run()`
there switches the frames to the game's function and returns.

```c
#include "bios.h"

static int Score;

static void Frame(void *User)
{
    (void)User;
    /* ...the game... */
}

void rc_GameStart(void)
{
    Score = 0;                      /* starting values here, for a soft reset */
    /* ...tiles, palettes, maps, sprites... */
    rc_Run(Frame, NULL);            /* the game's frames, from the next one on */
}
```

**Starting values.** A soft reset, `bios_Again()`, runs the boot sequence again and calls `rc_GameStart()`
again, so give the game's variables their starting values there rather than where they are declared.

**Changing frame functions.** The game can call `rc_Run()` again later, from a frame function, to switch
functions from the next frame on, say from a title screen to play.

**Soft reset.** `bios_Again()` takes the frames back from the next frame, shows the logo again, reopens the
save (dropping what was not committed) and calls `rc_GameStart()`.

---

## 5. Art and audio from the editors

Two Python editors (standard library only, tkinter for the UI) keep their projects as JSON and export C that
compiles straight into the game.

| Tool | What it does |
| --- | --- |
| [`tools/arted.py`](tools/arted.py) | Art editor: palettes, DMG color schemes, fonts, tile sets, sprites, metatiles and scenes |
| [`tools/auded.py`](tools/auded.py) | Audio editor: songs, sound effects, instruments and waves, with a sample-accurate preview |

```sh
py tools/arted.py                 # open or create the art project in assets/
py tools/auded.py                 # open or create the audio project in assets/
py tools/arted.py new --dmg       # a DMG art project: one slot, no cell attributes, schemes
py tools/arted.py export          # export art as C to data/art/
py tools/auded.py export          # export audio as C to data/audio/
py tools/auded.py wav assets <tune> out.wav
```

`check`, `new`, `export` and `wav` run without a display, so they fit in a build script. The editors are
documented in [`tools/README.md`](tools/README.md).

---

## 6. Tiles by hand

Each row of a tile is two bytes, the low bits of its 8 pixels first, then the high bits, bit 7 leftmost:

```c
// Row of pixels 0,1,2,3,0,1,2,3 -> low 0x55, high 0x33
static const uint8_t Tiles[] = { 0x55,0x33, ... };   // 16 bytes per tile
```

---

## 7. Music by hand

A song is a table of events, sorted by frame:

```c
static const uint8_t LeadWave[16] = { 0x01,0x23, ... };
static const rc_MusicEvent Events[] = {
    { .Frame = 0,  .Channel = RC_CH3, .Op = RC_MUSIC_WAVE, .Wave = LeadWave },
    { .Frame = 0,  .Channel = RC_CH1, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1750, .Volume = 12, .Duty = RC_DUTY_50 } },
    { .Frame = 30, .Channel = RC_CH1, .Op = RC_MUSIC_STOP },
};
static const rc_Music Song = { Events, 3, 60, 0 };   // loops to frame 0
```

`rc_MusicPlay(&Song)` starts it. Unset fields of the voice are zero.

---

## 8. The system clock

`rc_SystemClock()` is the time of day in seconds. The library has no random numbers of its own, so a game
that wants them seeds its own generator from the clock, and reports the seed to be able to replay a run:

```c
static uint32_t Seed;

void rc_GameStart(void)
{
    Seed = rc_SystemClock();
    printf("seed %u\n", (unsigned)Seed);    // set Seed to a reported one to replay that run
    ...
}
```

The clock also tells days apart, for something that changes once a day:

```c
uint32_t Day = rc_SystemClock() / 86400;    // changes at midnight UTC
```

Two runs started in the same second get the same clock seed. `rc_SystemCounter()` tells apart the frames
within a second, so mixing it in when the player first presses Start, which no two players time alike,
sets them apart:

```c
if (rc_Pressed(RC_BTN_START)) Seed ^= rc_SystemCounter();
```

The counter runs in game time and holds still during a frame, so it cannot time the game's own code.

---

## 9. Saving progress

The BIOS opens the save before it hands over, so by `rc_GameStart()` it is there, as cartridge RAM is. Lay
out save RAM as a struct, and change it in place:

```c
typedef struct { uint32_t HiScore; uint8_t Level; } Progress;
Progress *Save = rc_SaveData();     // zeros in a new save
...
Save->HiScore = Score;
rc_SaveMetaSet("hiscore", &Save->HiScore, sizeof Save->HiScore);
if (!rc_SaveCommit()) { ... }       // tell the player it wasn't saved

// another game
uint32_t Theirs;
if (rc_SaveMetaGet(THEIRUUID, "hiscore", &Theirs, sizeof Theirs) == 4) ...
```

Nothing is stored until `rc_SaveCommit()`, which writes it all at once. `rc_SaveState()` tells the game's
first run (`RC_SAVE_NEW`) from the rest.

---

## 10. A DMG game

Turn it on in the cartridge header, by uncommenting one line:

```c
#define RC_DMG
```

**Shades.** A DMG game never names a color. It writes shade selectors, and fades by rewriting them:

```c
rc_DmgBgShades(0, 1, 2, 3);     // the plain ramp, and the power-on value
rc_DmgBgShades(0, 0, 0, 0);     // every background pixel shade 0
```

**Schemes.** Make the schemes in `tools/arted.py` (`new --dmg`), export them, and name them in the
cartridge header:

```c
#define BIOS_SCHEMES        ART_DMG_SCHEMES
#define BIOS_SCHEME_COUNT   ART_DMG_SCHEME_COUNT
```

While the logo is up, the player holds **A + B + C** and presses **Up** or **Down** to cycle them. The logo
redraws in each one, with the whole ramp shown in four blocks under it, and the logo waits while the player
picks. **Start** skips the logo, keeping the scheme the player is on. `bios_Scheme()` tells the game which
one it was.

---

## 11. A debug build

Compile every file with `-DRC_DEBUG`, the BIOS's included, and rebuild from clean when switching. A call
that goes over a limit then prints a warning naming the file and line, and a panel over the window shows
usage, channels and inputs; `rc_DebugOverlay(false)` hides it.

The `rc_Debug*` calls can stay in a release build, where they do nothing and report zeros.

---

## 12. Changing the BIOS

The BIOS is source that the game builds in, and the whole of it is the game's to change.

**The logo** is `TILES[]` and `WORD[]` in `bios.c`, drawn into the background map by `Setup()`. It is
placeholder art: draw the real one in `tools/arted.py` and paste its tiles over `TILES[]`.

**The fade** is `Paint()`, which a DMG game takes in four steps because four shades is all it has. `FADE`,
`HOLD` and the positions are `#define`s at the top.

**Pushing a scheme** is `Apply()`, which hands the console the colors of scheme `s`:

```c
bios__DmgBgColors(s->Bg);           // s: a scheme the console offers
bios__DmgSpriteColors(0, s->Obp0);  // OBP0
bios__DmgSpriteColors(1, s->Obp1);  // OBP1
```

Nothing else in the SDK depends on any of it. A console that wants a different logo, a different
combination or no picker at all replaces the folder, keeping `main()`, the save's open and stamp, and the
call to `rc_GameStart()`.
