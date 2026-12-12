# tests

The library's test framework: a **cartridge** that checks every library function against the result
[`rc_dev.h`](../inc/rc_dev.h) documents. This folder is its project folder, as a game's would be. It builds
against the SDK release beside it (`../rcsdk-v*`, which `make release` at the top writes), and it is
built twice from the same sources: once as a color game and once as a DMG game.

```sh
make test       # build both, run each in headless Chromium; fails if any check fails
make view       # build both and serve them, to open in a browser and watch
make build      # build both
make clean
```

`make test` at the top level builds the release first, then runs `make test` here.

## What it is

| File | Is |
|---|---|
| `rpc_bios.h` | The color build's cartridge header: the SDK's `bios.h` with the cartridge header block filled in (title, UUID, key, save size). |
| `rp_bios.h` | The same for the DMG build, with `RC_DMG` defined. |
| `rctest.h` | The framework: the suites, the checks, the helpers. Its leading comment says how a suite is written. |
| `rctest.c` | `main()`, the frame function that runs the suites, the report and the exit code. |
| `test_*.c` | One suite each. |
| `GNUmakefile` | Builds both pages into `../build/test/`, runs them, and serves them. |

Both header copies have to match the SDK's `bios.h` everywhere outside the cartridge header block, and the
build stops if either does not: when `bios.h` changes, copy it again and fill the block in.

The program is a cartridge without the BIOS's boot. Its `main()` makes the BIOS's power-on call
(`bios__Init()` or `bios__DmgInit()`, as the header says) and takes the frames with `rc_Run()`; there is
no boot sequence, no `rc_GameStart()`, and no save opened for it. The suites make the firmware calls
themselves where they test them: `bios__SaveOpen()`, `bios__SaveStamp()`, `bios__DmgBgColors()` and
`bios__DmgSpriteColors()`. The library has nothing in it for testing; the framework reads the console
through the `rc_Debug*` functions, so it is built with `-DRC_DEBUG`, and it reaches the browser's storage
from outside the console, as another program on the site could, to clear, damage and refuse saves.

## Running

Every suite runs inside the console's frames, one step a frame, so the library works as it does for a
game: what a step sets up, the next step sees in the picture, the audio and the input. The framework
resets the console before each suite. At the end it prints the tally, turns the screen green when every
check passed or red when any failed, and exits with 0 or 1.

`make test` runs each page with `emrun` in headless Chromium. The page's exit code is `emrun`'s, so
`make test` fails when a check fails. A page that does not finish within `TIMEOUT` seconds (120) fails
with code 2. Both pages run even when the first fails.

Each run writes its whole report, warnings included, to a log beside its page, replacing the last run's:

| Log | Holds |
|---|---|
| `../build/test/rpc_test.log` | The color build's last `make test` run |
| `../build/test/rp_test.log` | The DMG build's last `make test` run |
| `../build/test/view.log` | Every page loaded while `make view` serves, one after another |

After each page, `make test` prints from its log the build, each suite's tally, every failed check and
the total, and names the log.

`make view` serves both pages on `localhost:6931` with `emrun`; open `rpc_test.html` or `rp_test.html` in
a browser. The report goes to `view.log` and to the browser's console. Leave the keyboard and gamepads
alone while the input suite runs, since it checks that nothing is held once the input feed stops.

The suites print warnings: they call functions out of range on purpose, and the checked calls of a debug
build say so. Those are expected; the `debug` suite counts them.

Settings go on the command line, as in `make test TIMEOUT=300`:

| Setting | Default |
|---|---|
| `SDK` | The newest `../rcsdk-v*` folder |
| `EMCC`, `EMRUN` | `emcc`, `emrun` (Emscripten's, on the `PATH`) |
| `BROWSER` | `chromium` |
| `PROFILE` | `~/snap/chromium/common/rctest`, where the snap's Chromium may write |
| `BROWSER_ARGS` | Headless, with that profile, audio allowed without a click, and software WebGL |
| `TIMEOUT` | `120` seconds |
| `PORT` | `6931`, for `make view` |

## The suites

| Suite | Covers |
|---|---|
| `dmg` | A DMG game's green screen before any ramp, the ramps the console pushes, shade selectors and their clamping, the color calls doing nothing, no attribute byte, one slot, and a reset keeping the ramps. In the color build: the DMG calls doing nothing. It runs first, before anything pushes a ramp. |
| `core` | The frame counter, `rc_Run()` switching frame functions, everything `rc_Reset()` returns to power-on, the limits of each build, and the color format. |
| `rng` | The power-on seed, replaying a seed, clock seeds, `rc_RandomBelow()` and `rc_RandomRange()` with their edge cases, an even spread, and every bit moving. |
| `tiles` | The bank layout and the tile pool, loading and clearing, the tile format, binding slots and the tiles they reach, swapping art by rebinding, and the palettes and `rc_PaletteLoad()`. |
| `map` | Setting, reading, filling and loading cells with clipping, drawing, scrolling and its wrap, flips, a cell's palette and slot, and the window: position, opacity, clamping, off screen. |
| `sprites` | Setting, changing and hiding sprites, transparency, flips, clamped positions, overlap order, ten per line and what is dropped, 8x16 sprites, priority against the background, palettes and slots, and the colors on screen. |
| `audio` | Each channel: clamping, voices that cannot sound, pitch, length, the envelope, the sweep and its overflow, `rc_AudioPeriod()`, panning, master volume, mixing and the DC filter, Wave RAM, and the noise channel. |
| `music` | Each event on its frame, looping and ending, sharing channels with sound effects, a song replacing another, the wave event, and a song without events. |
| `input` | Held, pressed and released, masks, the input feed, and every case of the rule for opposite directions. |
| `save` | Nothing open, UUIDs that are not ones, new and loaded saves, the stored record, the working copy, sizes of save RAM, the key, damaged records, metadata names, values and budget, the console's six entries, two games apart, storage that refuses, and the largest save full. |
| `debug` | Warnings counted per occurrence, checked calls still doing the work, the panel staying out of the picture, and a reset clearing the counters. |

## Adding a suite

Write `test_<name>.c` with a function `bool test_<Name>(int Step)`, declare it in `rctest.h`, and add it to
`SUITES` in `rctest.c`. The Makefile picks up every `test_*.c` by itself.
