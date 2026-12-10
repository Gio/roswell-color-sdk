# tests

The SDK's test programs. Each one is a small C99 program that starts the console with
`rc_InitHeadless()`, drives it with `rc_Step()`, and checks what came out: pixels, audio samples, channel
state, input state and the usage counters. They need no window and no browser — they are built with `emcc`
and run under node.

```sh
make test                         # build and run all of them
node build/test/test_sprites.js   # run one on its own, after a make test
make test NODE=/path/to/node      # if node is not on your PATH
```

Every check is against the documented behaviour in [`inc/rc_dev.h`](../inc/rc_dev.h), including the parts that
are easy to get wrong: the no-error-codes rules (an out-of-range index does nothing, an out-of-range value is
clamped, a block that partly fits is partly copied), the 10-sprites-per-line drop order, sprite-against-
background priority, the opposite-direction input rule, note length and envelope timing in samples, and the
music player's frame timing.

| Program | What it covers |
| --- | --- |
| `test_core.c` | Lifecycle: the frame counter, `rc_Run` in headless mode, what `rc_Reset` clears, NULL and out-of-range arguments, and that nothing is counted or warned without `RC_DEBUG` |
| `test_rng.c` | The generator: the power-on seed, replay from a seed, clock seeds, bounded draws and an even spread |
| `test_tiles.c` | Bank layout, the tile pool and what happens when it runs out, tile loading and clearing, slot binding and reachable-tile counts, palettes and `rc_PaletteLoad` |
| `test_map.c` | Both map layers, `rc_MapSet`/`Get`/`Fill`/`Load` with clipping, scroll wrapping, tile flips, the second slot and the window (position, clamping, opacity) |
| `test_sprites.c` | The sprite table, transparency, flips, partly off-screen sprites, overlap order, the 10-per-line limit and its drop reporting, 8x16 mode, priority, and colors on screen |
| `test_audio.c` | All four channels: clamping, pitch in Hz, length, envelopes, the sweep (including the overflow that ends a note), panning, master volume, mixing, the DC filter, Wave RAM and the noise LFSR |
| `test_music.c` | Event timing frame by frame, looping and ending, sharing channels with sound effects, wave events, and music data that cannot play |
| `test_input.c` | `rc_Held`/`Pressed`/`Released`, the input feed, masks, and the opposite-direction rule in all of its cases |
| `test_save.c` | The save: UUIDs that are not ones, save RAM sizes, new and loaded saves, the working copy dropped by an open and kept by a reset, the key locking out writes, a save kept at another size, metadata names, values and limits, two games' saves kept apart, and the largest save full |
| `test_dmg.c` | DMG mode: the smaller pool, the single slot, the attribute byte being dropped, shades against colors, the ramps the console pushes, and what a reset keeps |
| `test_bios.c` | The boot sequence in `bios/`: the logo's fade, the 150 frames, Start skipping it, and the clean console it hands over |
| `test_biosdmg.c` | The same program as a DMG game, which is where the scheme picker lives: A + B + C with Up or Down, the hold waiting while the player picks, and the colors surviving the hand-over |
| `test_debug.c` | The `RC_DEBUG` build itself: the checked calls still do the work, warnings are counted per occurrence and printed once per source line, the `rc_Debug*` functions return real data, and a reset clears the counters |

## How a test is written

[`rctest.h`](rctest.h) is the whole harness: `GROUP` prints a heading, `CHECK`, `CHECK_EQ` and `CHECK_COLOR`
record a result and print the file, line and values when one fails, and `rct_Report()` prints the tally and
returns the program's exit status. Each program is its own `main` and prints its own tally, so a failure in
one says exactly which suite and which line it was; `make test` stops at the first program that exits
non-zero.

The tests are built **without** `RC_DEBUG`, the way a released game is, so they exercise the real functions
rather than the checked wrappers. That leaves the public `rc_Debug*` functions reporting zeros, so the
harness reads the library side (`rc__Dbg*`) through the `PIXEL`, `USAGE`, `LINE_INFO`, `CHANNEL`,
`INPUT_INFO`, `DROPPED`, `DROPPED_LINES` and `AUDIO` macros. `test_debug.c` is the exception: the Makefile
builds it with `-DRC_DEBUG`, and the warnings it prints are what it is checking. `test_dmg.c` and
`test_biosdmg.c` are built with `-DRC_DMG` instead, so their limits, their palettes and their map cells are a
DMG game's. `test_biosdmg.c` is `test_bios.c` again under that flag, so one source file checks the boot
sequence on both machines; both of them compile `bios/bios.c` alongside, the way a game does.

`rct_SolidTile()` and `rct_DotTile()` build the 16-byte tiles the drawing tests need — a tile of one pixel
value, or a single dot, which is what tells a flip or an off-by-one apart.

To add a program, drop `test_<name>.c` in this folder and add `<name>` to `TESTS` in the
[Makefile](../Makefile). One that needs more than the library — the bios programs compile `bios/bios.c` —
needs a rule of its own there as well; the two bios targets share one.
