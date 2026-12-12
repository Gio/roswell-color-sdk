# Roswell Color SDK

Material from the old `README.md`, `bios/README.md`, `rc_dev.h`, `bios.h` and `bios.c` that is neither
configuration reference ([`USAGE.md`](USAGE.md)) nor example guide ([`GUIDE.md`](GUIDE.md)).

## Overview

**Roswell Color** is a fantasy console with similar display, audio, and control limits to the Game Boy Color.
Games are written in C99 and compiled to WASM with Emscripten.

A game can also be built as a **DMG** game, held to the older machine inside the console: half the video
memory, one background palette, two sprite palettes, and shades in place of colors, which a color scheme
turns into real colors.

It is not a proper emulator: there are no registers or memory maps to poke. Games call a small, retained-mode C API
(`rc_dev.h`) that enforces the hardware's limits and reproduces its quirks: 10 sprites per scanline, 4-color tiles,
a 4-channel sound chip with sweeps, envelopes and an LFSR noise channel.

The SDK ships with an art editor and an audio editor that export assets straight to C.

From `rc_dev.h`'s heading: "Roswell Color SDK public API (v2.0.0)". Roswell Color is a browser-based fantasy
console inspired by the GameBoy Color. It does not emulate hardware: games call the SDK's functions.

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
| **BIOS** | The console's firmware: it owns `main()`, starts the console as the game's cartridge header says, shows the logo with the picker a player holds **A + B + C** at to choose a DMG game's scheme, opens the save, and hands over to the game's `rc_GameStart()`. It is source in `bios/` that a game builds in, not part of the library, so a console can ship its own |
| **Debug** | `RC_DEBUG` build with per-line limit warnings, an on-screen usage panel and inspection functions |

### Design rules

- **Retained mode.** Set up tiles, palettes, maps and sprites once, then change only what moves. There is no
  per-frame draw call.
- **No error codes.** Like the hardware, calls never fail: out-of-range indexes are ignored, out-of-range values
  are clamped, and blocks that partly fit are partly copied. A debug build tells you each time it happens.

## Why the BIOS is not the library

The BIOS is the console's own program, built into the game rather than into the library, so a game can be
handed a different one. The library is mechanism without policy; the logo, the picker, which schemes are
offered and how the save is opened are the console's choices, and live in the BIOS a game builds in.

## License

Roswell Color is released under the [MIT License](LICENSE). raylib, which the SDK builds and bundles, is
distributed under its own [zlib/libpng license](https://github.com/raysan5/raylib/blob/master/LICENSE).

## Acknowledgements

Built on [raylib](https://www.raylib.com/) by Ramon Santamaria.

Designed for the [Mall of the Future](https://malloffuture.com).

Roswell Color is an independent project. It is not affiliated with or endorsed by Nintendo. Game Boy Color is a
trademark of Nintendo.
