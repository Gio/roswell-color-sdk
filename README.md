# Roswell Color SDK

**Roswell Color** is a fantasy console with similar display, audio, and control limits to the Game Boy Color.
Games are written in C99 and compiled to WASM with Emscripten.

A game can also be built as a **DMG** game, held to the older machine inside the console: half the video
memory, one background palette, two sprite palettes, and shades in place of colors, which a color scheme
turns into real colors.

It is not a proper emulator: there are no registers or memory maps to poke. Games call a small, retained-mode C API
(`rc_dev.h`) that enforces the hardware's limits and reproduces its quirks: 10 sprites per scanline, 4-color tiles,
a 4-channel sound chip with sweeps, envelopes and an LFSR noise channel.

The SDK ships with an art editor and an audio editor that export assets straight to C.

## Features

| Area | What you get |
| --- | --- |
| **Display** | 160×144 pixels, 60 fps, integer-scaled to the browser window |
| **Color** | 15-bit RGB, 8 background palettes × 4 colors, 8 sprite palettes × 3 colors (+ transparent), up to 56 colors on screen |
| **Tiles** | 8×8 tiles at 2 bits per pixel, 768 tiles (12 KB) in banks you lay out yourself, 2 bindable slots per layer group |
| **Layers** | A scrolling, wrapping 32×32 background and an opaque window, with per-tile palette, flip and priority |
| **Sprites** | 40 sprites, 8×8 or 8×16, 10 per scanline, with hardware-accurate overlap and priority rules |
| **Audio** | 4 channels: pulse with sweep, pulse, 32-sample wave, noise. Stereo panning, master volume, 44.1 kHz output |
| **Music** | Frame-timed event tables, looping, shared with sound effects |
| **Random** | A seedable PCG generator, seeds taken from the computer clock, unbiased ranges |
| **Saves** | One save per game, kept in the browser's local storage: none, or 4 KB to 128 KB of save RAM the game lays out itself, and named metadata any other game can read. A UUID names it and a two-byte key guards writing it, and a commit writes it all at once. The console stamps the game's title, version, company and year into every save, so a catalog can list every game that has run |
| **Controls** | D-pad + A, B, C, Start. Two keyboard layouts and up to 4 gamepads, merged into one controller |
| **DMG mode** | A game marked DMG in its cartridge header (`RC_DMG` in `bios.h`) is held to 384 tiles, one background palette and two sprite palettes, writing shade selectors rather than colors |
| **Schemes** | What a DMG game's shades look like is the console's to push, a ramp for the background and one for each sprite palette. The schemes to choose from are art: `tools/arted.py` exports them, and the library holds only the DMG's own green screen, where a game is shown until something says otherwise |
| **BIOS** | The console's firmware: it owns `main()`, starts the console as the game's cartridge header says, shows the logo with the picker a player holds **A + B + C** at to choose a DMG game's scheme, opens the save, and hands over to the game's `rc_GameStart()`. It is source in [`bios/`](bios/README.md) that a game builds in, not part of the library, so a console can ship its own |
| **Debug** | `RC_DEBUG` build with per-line limit warnings, an on-screen usage panel and inspection functions |

### Design rules

- **Retained mode.** Set up tiles, palettes, maps and sprites once, then change only what moves. There is no
  per-frame draw call.
- **No error codes.** Like the hardware, calls never fail: out-of-range indexes are ignored, out-of-range values
  are clamped, and blocks that partly fit are partly copied. A debug build tells you each time it happens.

## Quick start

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

A game has no `main()`: the [BIOS](bios/README.md) has it, and hands over to `rc_GameStart()`. A game
includes [`bios/bios.h`](bios/README.md) in place of `rc_dev.h`: its cartridge header gives the game's title,
says whether it is a DMG game, and names its save, the save's key and how much save RAM it has.

Compile the game with `bios/bios.c`, link against `librc.a` and `libraylib.web.a` with `emcc`, then open the
generated page through a local web server. For a debug build, compile every file with `-DRC_DEBUG`, the
BIOS's included.

## Documentation

[`inc/rc_dev.h`](inc/rc_dev.h) is the complete API reference. You should not need to read the SDK's source to use
it. It covers:

1. Quick start
2. Rules that apply everywhere
3. Limits
4. Console lifecycle and the frame
5. Colors and palettes
6. Tiles and tile banks
7. Background and window
8. Sprites
9. Audio
10. Controls
11. Asset data formats
12. Random numbers
13. DMG mode
14. Saves
15. Debug

The editors are documented in [`tools/README.md`](tools/README.md), and the BIOS a game builds in by
[`bios/README.md`](bios/README.md).

## Controls

| Input | Keyboard 1 | Keyboard 2 | Gamepad (by position) |
| --- | --- | --- | --- |
| Up, Down, Left, Right | Arrow keys | W S A D | D-pad or left stick |
| A | Z | , | Left face |
| B | X | . | Bottom face |
| C | C | / | Right face |
| Start | Space | Enter | Right center (Options / Menu) |

## Tools

Two Python editors (standard library only, tkinter for the UI) keep their projects as JSON and export C that
compiles straight into your game.

| Tool | What it does |
| --- | --- |
| [`tools/arted.py`](tools/arted.py) | Art editor: palettes, DMG color schemes, fonts, tile sets, sprites, metatiles and scenes |
| [`tools/auded.py`](tools/auded.py) | Audio editor: songs, sound effects, instruments and waves, with a sample-accurate preview |

```sh
py tools/arted.py                 # open or create the art project in assets/
py tools/auded.py                 # open or create the audio project in assets/
py tools/arted.py new --dmg       # a DMG art project: one slot, no cell attributes, schemes
py tools/arted.py export          # export art as C to data/art/
py tools/auded.py export          # export audio as C to data/music/ and data/sounds/
py tools/auded.py wav assets <tune> out.wav
```

`check`, `new`, `export` and `wav` run without a display, so they fit in a build script.

## Building the SDK

### Requirements

- [Emscripten](https://emscripten.org/) (`emcc`, `emar`) on your `PATH`
- GNU Make, `git`, `tar` and `lzip` (for `make dist`)
- `node`, for `make test`. Emscripten brings its own; `make test NODE=...` points at another
- Python 3 with tkinter, for the editors

On Windows, run the build from a POSIX shell such as Git Bash or MSYS2.

### Build

```sh
make            # full build: raylib, librc, the tools and the boot sequence
```

The first build looks for `lib/raylib/libraylib.web.a`. If it is missing it builds raylib 6.0 from
`vendor/raylib`, cloning it from GitHub when that folder does not exist either.

| Target | What it does |
| --- | --- |
| `make` / `make release` | Full build into `rcsdk-v1.1.0/` |
| `make rcsdk` | Builds `librc.a` only |
| `make raylib` | Fetches and builds raylib for the web |
| `make tools` | Copies the editors into the SDK folder |
| `make bios` | Copies the BIOS: `bios.c` into `bios/`, `bios.h` in with the SDK's headers |
| `make test` | Builds and runs the test programs under node |
| `make dist` | Packs the SDK as `rcsdk-v1.1.0.tar.lz` |
| `make clean` | Removes intermediate files, keeps raylib |
| `make distclean` | Removes everything built or downloaded |

> **Note:** make reads `.RECIPEPREFIX` as a single byte, so the Makefile must stay in ISO 8859-1 (Windows-1252).
> If `make` fails with "permission denied", check that your editor has not re-saved it as UTF-8. `.gitattributes`
> keeps the encoding in the repository.

### Tests

```sh
make test                         # build and run every test program under node
node build/test/test_sprites.js   # run just one, after a make test
```

Thirteen headless C programs under [`tests/`](tests/README.md) drive the console with `rc_Step()` and check the
pixels, audio samples, channel state, input state and usage counters against the behaviour `rc_dev.h`
documents — the clamping and partial-copy rules, the 10-sprites-per-line drop order, sprite priority, the
opposite-direction input rule, note timing in samples, and the music player's frame timing. Each program
prints its own tally, and `make test` stops at the first one that fails. Three are built with a flag of
their own: `test_debug.c` with `RC_DEBUG`, so it can check the warnings and the debug API themselves, and
`test_dmg.c` and `test_biosdmg.c` with `RC_DMG`. The two bios programs are one source file built both ways,
as a color game and as a DMG game, and compile `bios/bios.c` in the way a game does.

### SDK layout

```
rcsdk-v1.1.0/
├── LICENSE
├── inc/
│   ├── rcsdk/rc_dev.h
│   ├── rcsdk/bios.h
│   └── raylib/raylib.h
├── lib/
│   ├── rcsdk/librc.a
│   └── raylib/libraylib.web.a
├── tools/
│   ├── README.md
│   ├── arted.py
│   └── auded.py
└── bios/
    ├── README.md
    └── bios.c
```

## Repository layout

| Path | Contents |
| --- | --- |
| `inc/rc_dev.h` | Public API and reference |
| `src/` | SDK source: `core.c`, `display.c`, `dmg.c`, `audio.c`, `input.c`, `rng.c`, `save.c`, `platform.c` |
| `tools/` | Art and audio editors |
| `bios/` | The BIOS a game builds in: `main()`, the logo and the scheme picker, and the save's open and stamp ([`bios/README.md`](bios/README.md)) |
| `tests/` | Test programs, run with `make test` ([`tests/README.md`](tests/README.md)) |
| `vendor/`, `lib/`, `build/` | raylib source, built libraries and intermediate files (generated, not tracked) |

## License

Roswell Color is released under the [MIT License](LICENSE). raylib, which the SDK builds and bundles, is
distributed under its own [zlib/libpng license](https://github.com/raysan5/raylib/blob/master/LICENSE).

## Acknowledgements

Built on [raylib](https://www.raylib.com/) by Ramon Santamaria.

Designed for the [Mall of the Future](https://malloffuture.com).

Roswell Color is an independent project. It is not affiliated with or endorsed by Nintendo. Game Boy Color is a
trademark of Nintendo.
