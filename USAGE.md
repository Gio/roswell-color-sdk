# Roswell Color SDK: usage reference

The complete reference for the SDK: every function, constant and setting of `rc_dev.h` and `bios.h`, the
rules they follow, and how the SDK itself is built. You should not need to read the SDK's source to use it.
For worked examples, see [`GUIDE.md`](GUIDE.md).

1. [Rules that apply everywhere](#1-rules-that-apply-everywhere)
2. [The library, the BIOS and the game](#2-the-library-the-bios-and-the-game)
3. [The cartridge header](#3-the-cartridge-header)
4. [Console lifecycle and the frame](#4-console-lifecycle-and-the-frame)
5. [Limits](#5-limits)
6. [Colors and palettes](#6-colors-and-palettes)
7. [Tiles and tile banks](#7-tiles-and-tile-banks)
8. [Background and window](#8-background-and-window)
9. [Sprites](#9-sprites)
10. [Audio](#10-audio)
11. [Controls](#11-controls)
12. [Asset data formats](#12-asset-data-formats)
13. [Random numbers](#13-random-numbers)
14. [DMG mode](#14-dmg-mode)
15. [Saves](#15-saves)
16. [Debug](#16-debug)
17. [Building the SDK](#17-building-the-sdk)

---

## 1. Rules that apply everywhere

**Retained mode.** A game sets up tiles, palettes, maps and sprites, then changes only what moves.
Everything stays in place until changed. There is no per-frame draw call.

**No error codes.** Like the hardware, the SDK never fails a call:

- An out-of-range **index** (a sprite, palette, bank, channel, map cell...) makes the call do nothing.
- An out-of-range **value** (a volume, period, length...) is clamped to the nearest legal value.
- A block that only partly fits (tiles into a bank, a map onto a layer) copies the part that fits.

With `RC_DEBUG` defined, each of these also prints a warning naming your source file and line
([section 16](#16-debug)). The save calls are the exception: storage can really refuse, so they report
failure ([section 15](#15-saves)).

**Coordinates.** The screen origin (0,0) is the top-left pixel. X grows right and Y grows down.

**Threads.** The SDK is single-threaded. Call it only from the main thread.

**Language.** Programs are compiled as strict C99 (`-std=c99`), where Emscripten's `EM_ASM` macro is
unavailable. Use `EM_JS` instead if you need it.

---

## 2. The library, the BIOS and the game

| | Is | Holds |
|---|---|---|
| **The library** (`librc.a`, `rc_dev.h`) | The machine | Mechanism without policy: the display, the audio, the input, the save store. |
| **The BIOS** (`bios/bios.c`, `bios.h`) | The firmware and the cartridge slot | `main()`, power-on, the boot sequence, opening and stamping the save, the hand-over. |
| **The game** | The cartridge | The cartridge header at the top of `bios.h`, and `rc_GameStart()`, its one entry point. |

The BIOS is a folder of C source, not part of `librc.a`: a game compiles `bios/bios.c` in, and the whole of
it is the game's to change. Its header, `bios.h`, ships in the SDK as `inc/bios.h`, next to the
`inc/rcsdk/` folder that holds `rc_dev.h`, so a game compiles with both `-Iinc` and `-Iinc/rcsdk`.

The BIOS is what a game reaches the library through, so `bios.h` is the game's header. Each of the game's
own files includes it first, in place of `rc_dev.h`, which `bios.h` includes after its cartridge header. A
file that includes `rc_dev.h` before `bios.h` does not compile, so a file cannot end up built as the wrong
kind of game. The data files the editors write include `rc_dev.h` themselves, which is fine: nothing in them
differs between the two kinds of game.

**Firmware calls.** The calls only the firmware makes are declared in `rc_dev.h` with the prefix `bios__`:
`bios__Init()`, `bios__DmgInit()`, `bios__DmgBgColors()`, `bios__DmgSpriteColors()`, `bios__SaveOpen()`
and `bios__SaveStamp()`. A game never makes them.

---

## 3. The cartridge header

The block at the top of `bios.h`: what the game is, what kind of game it is, and its save.

| Setting | Meaning |
|---|---|
| **`BIOS_GAME_TITLE`** | The game's title: the browser tab's, and the save's `title` entry. Up to 63 characters. Ships as `"My game"`. |
| **`BIOS_GAME_VERSION`** | Up to 15 characters, such as `"1.0"`. |
| **`BIOS_GAME_COMPANY`** | Up to 31 characters. Ships as `"My company"`. |
| **`BIOS_GAME_YEAR`** | Up to 8 characters, such as `"2026"`. |
| **`RC_DMG`** | Uncomment it for a DMG game ([section 14](#14-dmg-mode)). Every file that includes `bios.h` then agrees on the DMG's limits, which every file of a program must. It ships commented out: a color game. |
| **`BIOS_SCHEMES`**, **`BIOS_SCHEME_COUNT`** | A DMG game's color schemes, which the player picks from while the logo is up: `ART_DMG_SCHEMES` and `ART_DMG_SCHEME_COUNT`, as `tools/arted.py` exports them to `art.h`. `bios.h` then includes `art.h`. The count must be a plain number, as arted writes it, because the BIOS tests it with `#if`. Define both or neither. Optional: left out, a DMG game is shown on the DMG's own green screen; a color game names its own colors and leaves them out. |
| **`BIOS_GAME_UUID`** | The name of the game's save, made once and never changed, or the game loses its save. It is public: other games read the save's metadata by it. It ships as the all-zero UUID, a placeholder that the console refuses, so a game saves nothing until it has its own. |
| **`BIOS_GAME_KEY`** | Two bytes of the game's choosing that writing the save requires. It ships as `0x0000`. |
| **`BIOS_SAVE_SIZE`** | The size of the game's save RAM, in bytes: uncomment exactly one of the seven lines, 0 or 4 KB to 128 KB (0, 4096, 8192, 16384, 32768, 65536, 131072). It ships set to 8 KB. A save of size 0 has no save RAM: it holds only the console's entries, so the game still shows up in a catalog. |

The four text settings are printable ASCII. The console writes them into the game's save, where a catalog
of saves reads them, and longer text than the save keeps does not build.

---

## 4. Console lifecycle and the frame

### Power-on and the hand-over

Power-on is the BIOS's, not the game's. The BIOS's `main()` starts the console with `bios__Init()`, or
`bios__DmgInit()` in a DMG game, titled `BIOS_GAME_TITLE`, and runs the boot sequence in a frame function
of its own. When the boot ends it resets the console, opens the save ([section 15](#15-saves)), stamps the
console's entries into it and commits if they changed, and hands over by calling the game's one entry
point, `rc_GameStart()`.

`rc_GameStart()` is called from inside a frame, on a clean console at frame 0, with the save open. It sets
the console up for the game (tiles, palettes, maps, sprites, its own variables) and installs the game's
frame function with `rc_Run()`. From the next frame on the library calls that function, and the BIOS has no
part in the game unless the game calls `bios_Again()`.

### The boot sequence

| | |
|---|---|
| **The logo** | The Zentec wordmark, one 8x8 tile a letter, fading in over 30 frames, held for 90 and out over 30: 150 frames, two and a half seconds. Placeholder art. |
| **The picker** | Hold **A + B + C** and press **Up** or **Down** to cycle the schemes. The logo redraws in each one as you go, and a row of four blocks under it shows the whole ramp. The hold does not run down while the player is picking. DMG games that name schemes only. |
| **Skipping** | **Start** ends it at once, keeping the scheme the player is on. |
| **Handing over** | It resets the console, so the game gets a clean console at frame 0. A reset keeps the colors that were pushed, because they are the player's and not the game's. Then it opens the save, stamps the console's entries into it and commits if they changed, and calls `rc_GameStart()`. |
| **Soft reset** | `bios_Again()` takes the frames back from the next frame, resets the console, runs the sequence from the top, opens the save again (dropping what was not committed) and calls `rc_GameStart()` again. |
| **Both machines** | The same sequence serves a DMG game and a color one. It asks `rc_Dmg()` and writes shade selectors or colors to suit. |

### One frame

`rc_Run()` runs each frame in this order:

1. The 8 inputs are polled, once.
2. Your frame function runs.
3. The picture is composed from the retained state.
4. Music advances one frame and 735 stereo audio samples are mixed.
5. The picture is shown.

`rc_Run()` runs game frames at exactly 60 per second on any monitor refresh rate. If the browser falls
behind it runs at most 4 frames to catch up, then drops the remaining time. While the tab is hidden the
browser stops calling it, so the game and its audio pause.

**Display.** The 160x144 picture is scaled by the largest whole number that fits the window (never a
fraction), centered, with black borders. The scale is recalculated when the window is resized. If the
window is smaller than 160x144 the scale stays 1 and the picture is cropped.

### Functions

`void rc_GameStart(void)` (declared in `bios.h`, defined by the game)
: The game's entry point. The BIOS calls it once the boot sequence is over, and again after each
  `bios_Again()`, so a game gives its variables their starting values there rather than where they are
  declared.

`void bios_Again(void)` (`bios.h`)
: A soft reset. From the next frame the BIOS takes the frames back, resets the console, runs the boot
  sequence from the top, opens the save again (which drops what the game had not committed) and calls
  `rc_GameStart()` again.

`int bios_Scheme(void)` (`bios.h`)
: The scheme the player left a DMG game on: an index into `BIOS_SCHEMES`, 0 for a game with none.

`typedef void (*rc_FrameFn)(void *User)`
: A function called once per frame by `rc_Run()`.

`void bios__Init(const char *Title)` (firmware)
: Opens the display and audio output, then resets the console (see `rc_Reset`). The BIOS calls it once,
  before anything else; a game never does. Calling it again only resets the console. `Title` is the browser
  tab's title; `NULL` means "Roswell Color".

`void rc_Reset(void)`
: Returns every setting to its power-on state: no banks or tiles; all slots unbound; all palettes black;
  both maps filled with zero entries; scroll (0,0); window hidden at (0,0); all sprites hidden; sprite size
  8x8; all channels stopped and panned to both sides; master volume 7 on both sides; Wave RAM zeroed; no
  music; no inputs held; input feed off; frame counter 0; the generator seeded with `RC_SEED_DEFAULT`; the
  DMG shade selectors back to 0,1,2,3; debug counters cleared. The colors a DMG game's shades stand for are
  the player's, not the game's, and are kept. So is the save: the open save and its working copy are
  untouched.

`void rc_Run(rc_FrameFn Frame, void *User)`
: Calls `Frame(User)` 60 times per second. Called from inside a frame (from `rc_GameStart()` or from a
  frame function) it switches to `Frame` from the next frame on and returns: that is how a game takes over
  the frames, and how it changes frame functions later, say from a title screen to play. Called outside a
  frame, which only the BIOS does, it starts the loop, and in the browser never returns. Does nothing
  before the console is started, or given `NULL`.

`uint32_t rc_FrameCount(void)`
: The number of frames completed since the last reset.

---

## 5. Limits

In a DMG build the names marked † take the DMG value ([section 14](#14-dmg-mode)), so game code that
sizes its arrays from them ports between the two kinds of game unchanged.

| Display | Value | |
|---|---|---|
| `RC_SCREEN_WIDTH` | 160 | pixels |
| `RC_SCREEN_HEIGHT` | 144 | pixels, also the number of scanlines |
| `RC_FRAME_RATE` | 60 | frames per second, exactly |

| Color | Value | |
|---|---|---|
| `RC_CHANNEL_MAX` | 31 | 5 bits (32 levels) per R, G, B |
| `RC_TOTAL_COLORS` | 32768 | 15-bit RGB |
| `RC_BG_PALETTES` † | 8 (DMG 1) | |
| `RC_BG_PALETTE_COLORS` | 4 | |
| `RC_SPRITE_PALETTES` † | 8 (DMG 2) | |
| `RC_SPRITE_PALETTE_COLORS` | 3 | plus color 0, always transparent |
| `RC_MAX_SCREEN_COLORS` † | 56 (DMG 10) | 8×4 background + 8×3 sprite |

| Tiles | Value | |
|---|---|---|
| `RC_TILE_PIXELS` | 8 | tiles are 8x8 |
| `RC_TILE_BYTES` | 16 | 2 bits per pixel |
| `RC_MAX_TILES` † | 768 (DMG 384) | tiles held by all banks together (12 KB) |
| `RC_MAX_BANKS` † | 768 (DMG 384) | a bank holds at least one tile |
| `RC_BIND_SLOTS` † | 2 (DMG 1) | banks selectable per layer group |
| `RC_SLOT_TILES` | 256 | tile indexes per slot |
| `RC_MAX_BG_TILES` † | 512 (DMG 256) | background + window, at once |
| `RC_MAX_SPRITE_TILES` † | 512 (DMG 256) | sprites, at once |

| Background, sprites, controls | Value | |
|---|---|---|
| `RC_MAP_SIZE` | 32 | maps are 32x32 tiles (256x256 px) |
| `RC_MAX_SPRITES` | 40 | entries in the sprite table |
| `RC_MAX_SPRITES_PER_LINE` | 10 | |
| `RC_BUTTON_COUNT` | 8 | |

| Audio | Value | |
|---|---|---|
| `RC_AUDIO_CHANNELS` | 4 | |
| `RC_AUDIO_RATE` | 44100 | Hz, fixed |
| `RC_AUDIO_FRAME_SAMPLES` | 735 | stereo samples per frame (44100/60) |
| `RC_PERIOD_MAX` | 2047 | 11 bits |
| `RC_VOLUME_MAX` | 15 | 4 bits (16 levels) |
| `RC_ENV_PACE_MAX` | 7 | |
| `RC_PULSE_LENGTH_MAX` | 64 | also used by noise |
| `RC_NOISE_LENGTH_MAX` | 64 | |
| `RC_WAVE_LENGTH_MAX` | 256 | |
| `RC_SWEEP_PACE_MAX` | 7 | |
| `RC_SWEEP_SHIFT_MAX` | 7 | |
| `RC_NOISE_SHIFT_MAX` | 15 | |
| `RC_NOISE_DIVISOR_MAX` | 7 | |
| `RC_WAVE_SAMPLES` | 32 | 4 bits each |
| `RC_WAVE_BYTES` | 16 | |
| `RC_MASTER_MAX` | 7 | 8 levels; level 0 is still audible |

| Saves | Value | |
|---|---|---|
| `RC_SAVE_SIZE_MIN` | 4096 | bytes of save RAM: 0, or a power of two |
| `RC_SAVE_SIZE_MAX` | 131072 | |
| `RC_SAVE_META_ENTRIES` | 32 | metadata entries in a save |
| `RC_SAVE_META_BYTES` | 1024 | their values, all together |
| `RC_SAVE_NAME_MAX` | 31 | characters in an entry's name |
| `RC_SAVE_RESERVED_ENTRIES` | 6 | of those entries, the console's own |
| `RC_SAVE_RESERVED_BYTES` | 156 | of those bytes, kept for the console's |
| `RC_SAVE_TITLE_MAX` | 63 | characters in the console's entries |
| `RC_SAVE_VERSION_MAX` | 15 | |
| `RC_SAVE_COMPANY_MAX` | 31 | |
| `RC_SAVE_YEAR_MAX` | 8 | |

**DMG mode** names what a DMG game reaches of the same machine. 384 tiles of data (6 KB) plus two 32x32
maps of tile indexes alone (2 KB) is 8 KB, which is one of the console's two VRAM banks.

| DMG | Value | |
|---|---|---|
| `RC_DMG_MAX_TILES` | 384 | |
| `RC_DMG_MAX_BANKS` | 384 | |
| `RC_DMG_BIND_SLOTS` | 1 | slot 1 is the second VRAM bank |
| `RC_DMG_MAX_BG_TILES` | 256 | |
| `RC_DMG_MAX_SPRITE_TILES` | 256 | |
| `RC_DMG_BG_PALETTES` | 1 | BGP |
| `RC_DMG_SPRITE_PALETTES` | 2 | OBP0 and OBP1 |
| `RC_DMG_MAX_SCREEN_COLORS` | 10 | 4 background + 3 + 3 sprite |
| `RC_DMG_SHADES` | 4 | shade selectors 0..3 |

---

## 6. Colors and palettes

A color, `rc_Color`, is 15-bit RGB stored in a `uint16_t` as `0bbbbbgggggrrrrr`. Bit 15 is ignored. On
screen each 5-bit channel `v` becomes the 8-bit value `(v << 3) | (v >> 2)`, with no LCD color correction.

`RC_RGB(r, g, b)`
: Builds a color from channels 0..31. Higher bits of each channel are dropped.

`RC_COLOR_R(c)`, `RC_COLOR_G(c)`, `RC_COLOR_B(c)`
: A color's red, green and blue channel, 0..31.

`void rc_BgPalette(int Palette, const rc_Color Colors[4])`
: Sets background palette 0..`RC_BG_PALETTES`-1 from 4 colors. Pixel values 0..3 use `Colors[0..3]`. A DMG
  game names no colors of its own, so this does nothing in a DMG build: set shades instead.

`void rc_SpritePalette(int Palette, const rc_Color Colors[3])`
: Sets sprite palette 0..`RC_SPRITE_PALETTES`-1 from 3 colors. Sprite pixel values 1..3 use `Colors[0..2]`.
  Pixel value 0 is always transparent and has no color. Does nothing in a DMG build.

`void rc_PaletteLoad(const rc_PaletteData *Data)`
: Loads palettes 0..count-1 of each kind from an `rc_PaletteData` ([section 12](#12-asset-data-formats)).
  Does nothing in a DMG build.

---

## 7. Tiles and tile banks

A tile is 8x8 pixels with 4 possible values, stored in 16 bytes ([section 12](#12-asset-data-formats)).
Tiles live in **banks**. You choose how many banks there are and how big each one is, up to `RC_MAX_TILES`
(768) tiles in total.

Banks are not drawn directly. The background/window group and the sprite group each have 2 **slots**.
Binding a slot points it at up to 256 consecutive tiles of a bank. A map entry or sprite then picks slot 0
or 1 plus a tile index 0..255. So each group can reach at most 2 × 256 = 512 tiles at once, and it cannot
exceed that limit. Both groups may bind the same bank, which is also the only way for both to reach 512 at
once: 512 + 512 is more than the 768 tiles that exist, so past 768 the two groups must share tiles.

A tile index that lands past the end of its bank, or in an unbound slot, draws as pixel value 0 (background
color 0, or transparent for a sprite).

Rebinding a slot takes effect on the next composed frame and is how a game swaps art. It copies nothing.

`RC_NO_BANK` (-1)
: Passed as the bank to `rc_BgBind()` or `rc_SpriteBind()`, unbinds the slot.

`int rc_BanksSetup(const int *Sizes, int Count)`
: Replaces the whole bank layout. Bank i gets `Sizes[i]` tiles. All tile data is cleared to zero and all
  slots are unbound. More than `RC_MAX_BANKS` banks: the extra banks are not created. A negative size counts
  as 0. When the 768-tile pool runs out, that bank is cut to the tiles left and later banks get size 0.
  Returns the number of banks created; use `rc_BankSize()` to read actual sizes.

`int rc_BankCount(void)`
: The number of banks in the current layout.

`int rc_BankSize(int Bank)`
: The actual size of a bank in tiles, or 0 if it doesn't exist.

`void rc_BankLoad(int Bank, int First, const uint8_t *Tiles, int Count)`
: Copies `Count` tiles (16 bytes each) into a bank, starting at tile `First`. The data is copied, so it need
  not stay valid. Tiles past the end of the bank are not copied.

`void rc_BankClear(int Bank)`
: Zeroes all tiles of a bank and marks them as not loaded.

`void rc_BgBind(int Slot, int Bank, int First)`
: Points background/window slot 0..1 at tiles `First`..`First`+255 of a bank.

`void rc_SpriteBind(int Slot, int Bank, int First)`
: Points sprite slot 0..1 at tiles `First`..`First`+255 of a bank.

---

## 8. Background and window

There are two layers, each a 32x32 map of tiles:

| Layer | |
|---|---|
| `RC_LAYER_BG` | Scrolls and wraps around at 256 pixels. |
| `RC_LAYER_WINDOW` | Does not scroll. It is drawn opaque over the background, from its top-left position to the screen's bottom-right. |

Map entry attributes, combined with `|`:

| Attribute | |
|---|---|
| `RC_MAP_PALETTE(n)` | background palette 0..7 |
| `RC_MAP_SLOT1` (0x08) | use slot 1 (default slot 0) |
| `RC_FLIP_X` (0x20) | mirror horizontally |
| `RC_FLIP_Y` (0x40) | mirror vertically |
| `RC_MAP_PRIORITY` (0x80) | this tile's pixel values 1..3 draw over all sprites |

In a DMG build the attribute byte does not exist. It is cleared as the cell is written, so none of the bits
above have any effect and `rc_MapGet()` reads back attr 0.

`rc_MapEntry`
: One map cell: `uint8_t Tile`, the tile index 0..255 within the chosen slot, and `uint8_t Attr`, the
  attribute bits above.

`rc_MapData`
: A rectangular map stored as `Width`*`Height` entries, row by row: `const rc_MapEntry *Entries`,
  `uint8_t Width` (1..32) and `uint8_t Height` (1..32).

`void rc_MapSet(int Layer, int x, int y, rc_MapEntry Entry)`
: Sets one cell. `x` and `y` are 0..31.

`rc_MapEntry rc_MapGet(int Layer, int x, int y)`
: Reads one cell. Out-of-range arguments return a zero entry.

`void rc_MapFill(int Layer, rc_MapEntry Entry)`
: Sets every cell of a layer.

`void rc_MapLoad(int Layer, int x, int y, const rc_MapData *Map)`
: Copies a rectangular map onto a layer with its top-left at (x, y). Cells outside the 32x32 map are not
  copied.

`void rc_BgScroll(int x, int y)`
: Sets the background scroll: the map pixel shown at the screen's top-left. Values wrap around at 256, so
  any integer is valid.

`void rc_WindowPosition(int x, int y)`
: Places the window's top-left corner on screen. `x` below -7 counts as -7, the furthest left the hardware
  allows. A negative `y` shifts the window's content up. A window with x ≥ 160 or y ≥ 144 is entirely off
  screen.

`void rc_WindowShow(bool Show)`
: Shows or hides the window. It starts hidden.

---

## 9. Sprites

The sprite table has 40 entries, indexes 0..39. A sprite's (x, y) is the screen position of its top-left
pixel and may be off screen.

Going over a limit behaves like the hardware:

- For each scanline the table is checked in order, and only the first 10 visible sprites that cover that
  line are drawn. The rest are dropped on that line only.
- Only the vertical position is checked, so a sprite that is off screen horizontally still uses one of the
  line's 10 places.
- Hidden sprites never count.
- Where sprites overlap, the one earlier in the table is on top.

Priority against the background, per pixel:

1. Find the earliest-in-table drawn sprite with a non-transparent pixel. Later sprites are ignored at this
   pixel, even if this one ends up behind the background.
2. If the background/window pixel value is 0, the sprite is drawn.
3. Otherwise, if the map entry has `RC_MAP_PRIORITY` or the sprite has `RC_SPRITE_BEHIND`, the background is
   drawn.
4. Otherwise the sprite is drawn.

Sprite attributes, combined with `|`:

| Attribute | |
|---|---|
| `RC_SPRITE_PALETTE(n)` | sprite palette 0..7 |
| `RC_SPRITE_SLOT1` (0x08) | use slot 1 (default slot 0) |
| `RC_FLIP_X`, `RC_FLIP_Y` | mirror the sprite |
| `RC_SPRITE_BEHIND` (0x80) | background pixel values 1..3 draw over this sprite |

In a DMG build a sprite keeps its flips and `RC_SPRITE_BEHIND`, but there is no second bank and only two
palettes, so `RC_SPRITE_SLOT1` is dropped as the sprite is written and the palette keeps its low bit alone:
palette 5 becomes palette 1.

In 8x16 mode a sprite uses two consecutive tiles. Bit 0 of its tile index is ignored: the top half uses
`tile & 0xFE` and the bottom half `tile | 0x01`. `RC_FLIP_Y` flips the whole 8x16 sprite, swapping the
halves.

`void rc_SpriteSize(int Size)`
: Sets the size of all sprites: `RC_SPRITE_8X8` or `RC_SPRITE_8X16`.

`void rc_SpriteSet(int Sprite, int x, int y, uint8_t Tile, uint8_t Attr)`
: Sets every field of a sprite and makes it visible. `x` and `y` are clamped to -32768..32767.

`void rc_SpriteMove(int Sprite, int x, int y)`, `void rc_SpriteTile(int Sprite, uint8_t Tile)`,
`void rc_SpriteAttr(int Sprite, uint8_t Attr)`
: Change one part of a sprite. These don't change whether it is visible.

`void rc_SpriteShow(int Sprite, bool Show)`
: Makes a sprite visible or hidden, keeping its other fields.

`void rc_SpritesHideAll(void)`
: Hides all 40 sprites.

---

## 10. Audio

| Channel | |
|---|---|
| `RC_CH1` | Pulse with frequency sweep |
| `RC_CH2` | Pulse |
| `RC_CH3` | Wave (32 samples of 4 bits) |
| `RC_CH4` | Noise (15-bit or 7-bit LFSR) |

A sound starts from an `rc_Voice` passed to `rc_AudioPlay()`. Unset fields of a C99 designated initializer
are zero. Each channel reads only its own fields:

| Field | CH1 | CH2 | CH3 | CH4 | Range and meaning |
|---|:-:|:-:|:-:|:-:|---|
| `Period` | x | x | x | | 0..2047, higher is higher pitch |
| `Length` | x | x | x | x | 0 = play until stopped. 1..64 (CH1, CH2, CH4) or 1..256 (CH3): plays for length/256 seconds, then stops |
| `Volume` | x | x | | x | 0..15, starting volume |
| `EnvDir` | x | x | | x | `RC_ENV_DOWN` or `RC_ENV_UP` |
| `EnvPace` | x | x | | x | 0 = no envelope. 1..7: volume changes by 1 every pace/64 s, stopping at 0 or 15 |
| `Duty` | x | x | | | `RC_DUTY_12`, `_25`, `_50`, `_75` |
| `SweepPace` | x | | | | 0 = no sweep. 1..7: a step every pace/128 s |
| `SweepDir` | x | | | | `RC_SWEEP_UP` or `RC_SWEEP_DOWN` |
| `SweepShift` | x | | | | 0..7. Each step changes the period by period >> shift. 0 = no sweep |
| `WaveLevel` | | | x | | `RC_WAVE_MUTE`, `_100`, `_50`, `_25` |
| `NoiseWidth` | | | | x | `RC_NOISE_15BIT` or `RC_NOISE_7BIT` |
| `NoiseShift` | | | | x | 0..15. 14 and 15 freeze the LFSR |
| `NoiseDivisor` | | | | x | 0..7 |

**Pitch**, the same as the hardware, in real Hz:

- CH1, CH2: 131072 / (2048 − period) Hz
- CH3: 65536 / (2048 − period) Hz
- CH4 LFSR clock: 262144 / (d × 2^NoiseShift) Hz, where d = NoiseDivisor, or d = 0.5 when NoiseDivisor
  is 0.

**Timing.** Sound time is counted in 44.1 kHz samples, so durations are exact in seconds and don't depend
on the frame rate.

**Voices that cannot sound.** A pulse or noise voice with volume 0 and `RC_ENV_DOWN` can never make sound,
so like the hardware it doesn't start, and any sound on that channel stops.

**Sweep overflow.** A sweep step up that would pass period 2047 stops the channel. The check also runs when
the note starts and after each step.

**Mixing.** Each channel contributes equally. The panned sum is scaled by (master + 1) / 8, so master level
0 is 1/8 volume, never silent. A DC-blocking filter then removes the constant offset, as the hardware's
output capacitor does. Output is 16-bit stereo at 44.1 kHz; other device rates are resampled by the
browser.

**Starting audio.** Browsers keep audio silent until the player interacts with the page. The SDK starts it
on the first key press, click, touch or gamepad button.

Panning values: `RC_PAN_OFF`, `RC_PAN_LEFT`, `RC_PAN_RIGHT`, `RC_PAN_BOTH`.

`void rc_AudioPlay(int Channel, const rc_Voice *Voice)`
: Starts (or restarts from its beginning) a sound on a channel.

`void rc_AudioStop(int Channel)`
: Stops a channel immediately.

`void rc_AudioPeriod(int Channel, int Period)`
: Changes the pitch of CH1, CH2 or CH3 without restarting the note. On CH1 this also becomes the sweep's
  current period. Ignored for CH4.

`void rc_AudioPan(int Channel, int Pan)`
: Sends a channel to `RC_PAN_OFF`, `_LEFT`, `_RIGHT` or `_BOTH`. Default is both.

`void rc_AudioMaster(int Left, int Right)`
: Sets master volume per side, 0..7. Level 0 is 1/8 volume. Default is 7.

`void rc_AudioWave(const uint8_t Wave[16])`
: Loads the 16 bytes of Wave RAM (32 samples). The high nibble of each byte is played first. Takes effect
  immediately, even during a note.

`bool rc_AudioActive(int Channel)`
: True while the channel is producing sound.

### Music

The data format is in [section 12](#12-asset-data-formats).

`void rc_MusicPlay(const rc_Music *Music)`
: Starts a song from its first frame, replacing any current song. The data must stay valid while it plays.
  Music and sound effects share the 4 channels: a later music event on a channel replaces whatever is
  playing there.

`void rc_MusicStop(void)`
: Stops the song and silences the channels it has used.

`bool rc_MusicPlaying(void)`
: True while a song is playing.

---

## 11. Controls

| Input | Keyboard 1 | Keyboard 2 | Gamepad (by position) |
|---|---|---|---|
| Up, Down, Left, Right | Arrow keys | W S A D | D-pad or left stick |
| A | Z | , | Left face (Square / Xbox X) |
| B | X | . | Bottom face (Cross / Xbox A) |
| C | C | / | Right face (Circle / Xbox B) |
| Start | Space | Enter | Right center (Options / Menu) |

Mappings are fixed. Both keyboard sets and up to 4 connected gamepads work together, merged into one
controller. A stick direction counts as pressed past half of its travel.

Input is polled once per frame, so these values don't change during a frame. Each function takes one
`RC_BTN_` value, or several joined with `|`, and returns true if any of them matches.

| Input | Value |
|---|---|
| `RC_BTN_UP` | 0x01 |
| `RC_BTN_DOWN` | 0x02 |
| `RC_BTN_LEFT` | 0x04 |
| `RC_BTN_RIGHT` | 0x08 |
| `RC_BTN_A` | 0x10 |
| `RC_BTN_B` | 0x20 |
| `RC_BTN_START` | 0x40 |
| `RC_BTN_C` | 0x80 |
| `RC_BTN_ALL` | 0xFF |

Opposite directions (Left/Right, Up/Down) are never active together:

- The one pressed most recently is active and the other reads as not held.
- If that one is released while the first is still down, the first becomes active again. It reads as held,
  not as just pressed.
- A direction that loses to its opposite does not read as just released, because the player hasn't let go.
  It reads as just released on the frame the player really lets go.
- If both are pressed on the very same frame, Right beats Left and Down beats Up.

`bool rc_Held(int Buttons)`
: True while the input is active.

`bool rc_Pressed(int Buttons)`
: True only on the frame the input was pressed.

`bool rc_Released(int Buttons)`
: True only on the frame the player let go of the input.

`void rc_InputFeed(int Buttons)`
: Feeds input from code. From the next poll on, exactly these inputs count as physically down and real
  devices are ignored. The state stays until changed, so call it only when the inputs change. Opposite
  directions follow the same rules as a real player.

`void rc_InputFeedStop(void)`
: Stops feeding input and returns to real devices.

---

## 12. Asset data formats

Art and music are converted ahead of time into C data and compiled in. The project's `tools/` export its
art and audio as C ([`tools/README.md`](tools/README.md)). These are the formats the SDK reads.

**Tiles.** A `const uint8_t` array of 16 bytes per tile. Each of the 8 rows is two bytes: first the low
bits, then the high bits of its 8 pixels. Bit 7 is the leftmost pixel. Pixel value = (high bit << 1) | low
bit.

**Palettes.** `const rc_Color` arrays, gathered in an `rc_PaletteData`.

**Maps.** A `const rc_MapEntry` array of Width × Height entries, row by row, wrapped in an `rc_MapData`
([section 8](#8-background-and-window)).

**Waves.** A `const uint8_t` array of 16 bytes, high nibble played first.

**Music.** A table of timed events, sorted by frame, wrapped in an `rc_Music`.

`rc_PaletteData`
: A set of palettes: `const rc_Color *Bg` points to `BgCount`×4 colors and `const rc_Color *Sprite` to
  `SpriteCount`×3 colors. `uint8_t BgCount` and `uint8_t SpriteCount` are 0..8.

`rc_MusicEvent`
: One event. `uint32_t Frame`: frames since the song's start; must not decrease. `uint8_t Channel`:
  `RC_CH1`..`RC_CH4`. `uint8_t Op`: what it does (below). `uint16_t Value`: for `RC_MUSIC_PERIOD` and
  `RC_MUSIC_PAN`. `const uint8_t *Wave`: for `RC_MUSIC_WAVE`, 16 bytes. `rc_Voice Voice`: for
  `RC_MUSIC_PLAY`.

| `Op` | Does |
|---|---|
| `RC_MUSIC_PLAY` | `rc_AudioPlay(Channel, &Voice)` |
| `RC_MUSIC_STOP` | `rc_AudioStop(Channel)` |
| `RC_MUSIC_PERIOD` | `rc_AudioPeriod(Channel, Value)` |
| `RC_MUSIC_PAN` | `rc_AudioPan(Channel, Value)` |
| `RC_MUSIC_WAVE` | `rc_AudioWave(Wave)`; `Channel` is ignored |

`rc_Music`
: A song: `const rc_MusicEvent *Events`, `uint32_t EventCount`, `uint32_t FrameCount` (the song's length in
  frames, 60 to a second) and `int32_t LoopFrame`, the frame to return to at the end, or
  `RC_MUSIC_NO_LOOP` (-1) to end instead of looping.

---

## 13. Random numbers

One generator, shared by the whole program. It is a 32-bit PCG: a 64-bit multiply-and-add step whose output
is permuted down to 32 bits. The sequence depends only on the seed, so a seed replays the same run on every
machine, browser and build.

`rc_Reset()`, and so the console's start, seeds it with `RC_SEED_DEFAULT` (1). A test that resets the
console gets the same numbers every time it runs.

The clock seed mixes the local time in whole seconds (`time()`), the program's own clock (`clock()`) and a
count of calls, so two runs started in the same second still begin apart. Such a seed is easy to guess from
when the game was started: it is the right thing for shuffling a deck and the wrong thing for anything that
has to be unpredictable, such as a key.

The numbers come out without modulo bias: `rc_RandomBelow(6)` rolls each of its six values equally often,
which `rc_Random() % 6` does not.

`void rc_Seed(uint32_t Seed)`
: Starts the sequence over from `Seed`. Every 32-bit value is a valid seed.

`uint32_t rc_SeedFromClock(void)`
: Builds a seed from the local computer time, seeds the generator with it and returns it, so a run can be
  recorded and replayed later with `rc_Seed()`.

`uint32_t rc_SeedCurrent(void)`
: The seed the current sequence started from, whichever call set it.

`uint32_t rc_Random(void)`
: The next number in the sequence, 0..4294967295.

`int rc_RandomBelow(int n)`
: A number 0..n-1, each as likely as the others. `n` below 2 returns 0.

`int rc_RandomRange(int Lo, int Hi)`
: A number `Lo`..`Hi`, both included, each as likely as the others. A `Hi` below `Lo` returns `Lo`.

---

## 14. DMG mode

The console runs two kinds of game. A color game uses everything in this reference. A DMG game is held to
the older machine inside this one: half the video memory, one background palette, two sprite palettes, and
no color of its own.

It is turned on by `RC_DMG` in the game's cartridge header ([section 3](#3-the-cartridge-header)).
`bios.h` includes `rc_dev.h` after it, and each of the game's files includes `bios.h` first, so every file
agrees; files built the two ways would size their arrays differently. `-DRC_DMG` in the compiler flags does
the same. The library is built once and serves both kinds of game, so there is no second archive to link.

What a DMG game gets:

- `RC_MAX_TILES` and `RC_MAX_BANKS` 384. Tiles past the 384th do not exist.
- `RC_BIND_SLOTS` 1. Slot 1 is the console's second VRAM bank, which a DMG game cannot see, so
  `rc_BgBind(1, ...)` and `rc_SpriteBind(1, ...)` do nothing and `RC_MAP_SLOT1` and `RC_SPRITE_SLOT1` have no
  effect.
- One background palette and two sprite palettes.
- No map attributes. `rc_MapSet()`, `rc_MapFill()` and `rc_MapLoad()` store the tile index and clear the
  attribute byte, so a cell is one byte as it is on the hardware and `rc_MapGet()` reads back attr 0. The
  background and the window have no per-tile palette, flip or priority. Sprites keep their flips,
  `RC_SPRITE_BEHIND` and one palette bit.
- Everything else is unchanged: both layers, the window, 40 sprites, 10 per scanline, the same drawing and
  priority rules, and all four audio channels.

**Shades, not colors.** A DMG game never names a color. It writes four shade selectors, 0..3, for the
background and three for each sprite palette, and the console decides what a shade looks like. A DMG game
fades by rewriting the selectors, never the colors. `rc_BgPalette()`, `rc_SpritePalette()` and
`rc_PaletteLoad()` do nothing in a DMG build, and a debug build says so.

**Colors.** What a shade looks like is the console's to decide: it pushes a ramp of four colors, shade 0
first, for the background and one for each sprite palette. A reset keeps them, since they are the player's
choice and not the game's. Until something pushes a ramp, a DMG game is shown on the DMG's own green
screen, which is where it boots.

The schemes to choose between are art, not library: an art project holds them and `tools/arted.py` exports
them as `ART_DMG_SCHEMES`, and the cartridge header names the table the BIOS offers (`BIOS_SCHEMES`), so a
console can offer whatever set it likes and the library never names one. A scheme that puts black at shade
0 turns a game that clears to shade 0 dark; that is the scheme, not something for the game to work around.

What pushes a ramp is the boot sequence ([section 4](#4-console-lifecycle-and-the-frame)), in the BIOS
rather than the library. The two calls that push a ramp are firmware: a game never makes them.

The three palettes hold 10 entries between them (4 + 3 + 3), which is what `RC_MAX_SCREEN_COLORS` counts.
Three different ramps put up to 10 colors on the screen at once; one ramp through all three keeps it to
four.

`void bios__DmgInit(const char *Title)` (firmware)
: Starts the console as a DMG game, otherwise exactly as `bios__Init()` does. The BIOS calls it in a DMG
  build; a game never does.

`bool rc_Dmg(void)`
: True once a DMG game has started the console.

`void rc_DmgBgShades(int S0, int S1, int S2, int S3)`
: Sets the four background shade selectors. Pixel value 0 takes `S0`, 1 takes `S1`, and so on. Each
  selector is clamped to 0..3. The power-on value is 0, 1, 2, 3, the plain ramp. Does nothing outside DMG
  mode.

`void rc_DmgSpriteShades(int Palette, int S1, int S2, int S3)`
: Sets the three shade selectors of sprite palette 0 or 1. Sprite pixel values 1..3 take `S1`..`S3`; value 0
  stays transparent. Each selector is clamped to 0..3. Does nothing outside DMG mode.

`void bios__DmgBgColors(const rc_Color Ramp[4])`, `void bios__DmgSpriteColors(int Palette, const rc_Color Ramp[4])` (firmware)
: Set the colors the shades stand for: a ramp of 4, shade 0 first, for the background and one for each
  sprite palette (0 is OBP0, 1 is OBP1). This is the console's to set and the player's to choose, so a reset
  keeps it, and only the BIOS calls these. Do nothing outside DMG mode, or given no ramp.

---

## 15. Saves

A game keeps one save, as a cartridge keeps its battery-backed RAM. It holds:

- **Save RAM:** a block of bytes the game lays out as it likes, slots and all. Only the game that owns the
  save can read it.
- **Metadata:** named entries that any game can read, for one game to see what another has done. Six are
  the console's own (below); the rest are the game's, names and values both.

The game declares its save in its cartridge header ([section 3](#3-the-cartridge-header)): its UUID, its
key, the size of save RAM, and the four text settings the console writes into it. The key's first commit
stores it, and from then on only the same key may write the save. The BIOS opens the save before it hands
over, so by `rc_GameStart()` it is there, as cartridge RAM is.

**The working copy.** The open reads the save into a working copy, and the game changes only that.
`rc_SaveCommit()` writes all of it at once, so a save is never left half-written. `rc_SaveRevert()` drops
what was not committed, and so do a soft reset and closing the page. A reset keeps the working copy.

**The console's entries.** At every hand-over the BIOS stamps six entries into the save, as printable ASCII
text, and commits if the save is new or any of them changed, so every game that has run shows up in a
catalog:

| Entry | Holds |
|---|---|
| `title` | `BIOS_GAME_TITLE`, up to `RC_SAVE_TITLE_MAX` characters |
| `game_id` | the save's UUID, 36 characters |
| `game_version` | `BIOS_GAME_VERSION`, up to `RC_SAVE_VERSION_MAX` characters |
| `company` | `BIOS_GAME_COMPANY`, up to `RC_SAVE_COMPANY_MAX` characters |
| `platform_code` | `"RP"` for a DMG game, `"RPC"` for a color game |
| `year` | `BIOS_GAME_YEAR`, up to `RC_SAVE_YEAR_MAX` characters |

Longer text is cut short, and any character outside space..`~` becomes `?`. A game reads these like any
other entry but cannot set or clear them, and they keep `RC_SAVE_RESERVED_ENTRIES` entries and
`RC_SAVE_RESERVED_BYTES` bytes of their own. A save of size 0 holds these six and nothing else: no save RAM
and no entries of the game's.

**Errors.** Unlike the rest of the SDK, `rc_SaveCommit()` and `rc_SaveMetaSet()` report failure, because
storage can really refuse: a browser can turn it off, or run out of room for it. `rc_SaveState()` says what
the open found.

**Where saves are kept.** In the browser's local storage, one item named `rc.save.<uuid>` per game, shared
by every game served from the same site. Each is text, one field to a line, which a catalog outside the
console can read:

```
RCSAVE 1
id <the UUID, lowercase>
key <the key, 4 hex digits>
data <save RAM, base64>
meta <name> <the value, base64>     (one line per entry)
```

**What the key does not do.** It stops one game writing over another's save through these calls, by
mistake or with a copied UUID. It is not security: 65,536 keys take no time to try, and any script on the
same site can change local storage directly.

**Metadata names** are 1..`RC_SAVE_NAME_MAX` characters of a-z, 0-9, `_` and `-`. A save holds up to
`RC_SAVE_META_ENTRIES` entries, whose values add up to at most `RC_SAVE_META_BYTES`, the console's
included.

What the open found, as `rc_SaveState()` returns it:

| State | |
|---|---|
| `RC_SAVE_NEW` | no save yet: save RAM is zeros, there is no metadata |
| `RC_SAVE_LOADED` | the save was read into the working copy |
| `RC_SAVE_LOCKED` | the save has another key: nothing was read, commits fail |
| `RC_SAVE_DAMAGED` | the save can't be read: nothing was read, commits fail |
| `RC_SAVE_BAD_ID` | the UUID is not one: commits fail |
| `RC_SAVE_NOT_OPEN` | nothing is open yet |

`int bios__SaveOpen(const char *Uuid, uint16_t Key, int Size)` (firmware)
: Opens the game's save and reads it into the working copy, dropping whatever was open before. The BIOS
  calls it at every hand-over with the cartridge header's values; a game never does. `Uuid` is the
  36-character form, in any case; the all-zero UUID is not one. `Size` is the size of save RAM: 0, or a
  power of two from `RC_SAVE_SIZE_MIN` to `RC_SAVE_SIZE_MAX`, and any other size counts as the next one up,
  or as the largest. A save kept at another size keeps what fits of its save RAM, and the rest starts as
  zeros. Returns an `RC_SAVE_` value.

`bool bios__SaveStamp(const char *Title, const char *Version, const char *Company, const char *Year)` (firmware)
: Writes the console's six entries into the working copy. True if the save is new or any entry changed, and
  so needs a commit. Does nothing, and returns false, unless the save could be written. The BIOS calls it at
  every hand-over; a game never does.

`int rc_SaveState(void)`
: What the open found: an `RC_SAVE_` value. It stays as it was after a commit, so a game can tell its first
  run from the rest.

`void *rc_SaveData(void)`
: The working copy's save RAM: `rc_SaveSize()` bytes, zeros until something is read or written. Never
  `NULL`.

`int rc_SaveSize(void)`
: The size of save RAM: `BIOS_SAVE_SIZE`, which may be 0.

`void rc_SaveRevert(void)`
: Throws away the working copy's changes since the last commit, reading the save back as it is stored.

`bool rc_SaveMetaSet(const char *Name, const void *Data, int Size)`
: Sets one of the game's metadata entries in the working copy to `Size` bytes of `Data`, replacing an entry
  of the same name. Size 0 is an entry with no bytes. False, changing nothing, in a save of size 0, for a
  name that is not legal or is one of the console's, or when it does not fit in what the console's entries
  leave.

`void rc_SaveMetaClear(const char *Name)`
: Removes one of the game's metadata entries from the working copy, if there is one. The console's entries
  stay.

`bool rc_SaveCommit(void)`
: Writes the working copy as the save, all at once. False, writing nothing, if the open did not find
  `RC_SAVE_NEW` or `RC_SAVE_LOADED`, if the save has since been written with another key, or if storage
  refused.

`bool rc_SaveExists(const char *Uuid)`
: True if a save is stored under `Uuid`, whatever its key.

`int rc_SaveMetaGet(const char *Uuid, const char *Name, void *Out, int Size)`
: Reads a metadata entry of any game's save, as last committed, copying at most `Size` bytes of it to
  `Out`. Returns the entry's full length, or -1 if there is no such save or entry. With `Out` `NULL` it only
  returns the length.

---

## 16. Debug

Debug is turned on from the command line, for the whole build: `-DRC_DEBUG` for every file, the BIOS's
included. It is not set in a source file, because every file of a game, and the BIOS built in with it, has
to agree. It is checked with `#ifdef`, so any definition counts, even `-DRC_DEBUG=0`. Rebuild from clean
when switching, so no object file is left built the other way.

With `RC_DEBUG`:

- Every SDK call with a limit is replaced by a checked version that prints a warning with your file and line
  when it goes over that limit, then does exactly what the normal function does. Each different warning
  prints once per source line, and `rc_Usage.Warnings` counts every occurrence.
- The console log reports the sprites dropped, whenever that set changes.
- An on-screen panel shows usage against each limit, each audio channel, and the 8 inputs. It draws over the
  window, never into the 160x144 picture, so `rc_DebugPixel()` is unaffected. It starts shown; turn it off
  with `rc_DebugOverlay(false)`.
- The `rc_Debug*` functions return real data.

Without `RC_DEBUG`, the `rc_Debug*` functions still compile but do nothing and report zeros, so debug calls
can be left in a release build.

Per-frame values describe the most recently completed frame.

`rc_Usage`, usage against each limit:

| Field | |
|---|---|
| `int Banks` | banks in the layout, of `RC_MAX_BANKS` |
| `int TilesReserved` | tiles in all banks, of `RC_MAX_TILES` |
| `int TilesLoaded` | tiles written and not cleared, of `RC_MAX_TILES` |
| `int BgTilesBound` | distinct tiles reachable, of `RC_MAX_BG_TILES` |
| `int SpriteTilesBound` | distinct tiles reachable, of `RC_MAX_SPRITE_TILES` |
| `int SpritesVisible` | visible table entries, of `RC_MAX_SPRITES` |
| `int BusiestLine` | scanline with the most sprites covering it, or -1 |
| `int BusiestLineSprites` | how many cover it (may exceed 10) |
| `int SpritesDropped` | sprites dropped on at least one line |
| `int PaletteColorsShown` | palette entries on screen, of `RC_MAX_SCREEN_COLORS` |
| `uint32_t Warnings` | limit warnings since the last reset |

`rc_LineInfo`, which sprites cover one scanline:

| Field | |
|---|---|
| `int Covering` | visible sprites covering the line |
| `int DrawnCount` | 0..10 |
| `int DroppedCount` | `Covering` − `DrawnCount` |
| `uint8_t Drawn[10]` | sprite indexes, in table order |
| `uint8_t Dropped[40]` | sprite indexes, in table order |

`rc_ChannelInfo`, what an audio channel is playing right now:

| Field | |
|---|---|
| `bool Active` | |
| `int Period` | current period, after any sweep |
| `float FrequencyHz` | tone frequency, or LFSR clock on CH4 |
| `int Volume` | current envelope volume (CH1, CH2, CH4) |
| `int Duty` | CH1, CH2 |
| `int EnvDir`, `int EnvPace` | |
| `int LengthLeft` | 1/256 s ticks left, 0 = no length limit |
| `int Pan` | `RC_PAN_...` |
| `int SweepPace`, `int SweepDir`, `int SweepShift` | CH1 |
| `int WaveLevel` | CH3 |
| `int NoiseWidth`, `int NoiseShift`, `int NoiseDivisor` | CH4 |

`rc_InputInfo`, the 8 inputs this frame as `RC_BTN_` bitmasks:

| Field | |
|---|---|
| `uint8_t Held` | active inputs, after opposite-direction rules |
| `uint8_t Pressed` | |
| `uint8_t Released` | |
| `uint8_t Physical` | physically down, before opposite-direction rules |

`void rc_DebugUsage(rc_Usage *Out)`
: Fills `Out` with usage against each limit.

`void rc_DebugLine(int Line, rc_LineInfo *Out)`
: Fills `Out` with the sprites drawn and dropped on scanline 0..143.

`int rc_DebugDropped(int Out[RC_MAX_SPRITES])`
: Writes the indexes of sprites dropped on at least one line, ascending, and returns how many. `Out` must
  hold `RC_MAX_SPRITES` ints.

`int rc_DebugSpriteDroppedLines(int Sprite)`
: The number of scanlines on which this sprite was dropped.

`void rc_DebugChannel(int Channel, rc_ChannelInfo *Out)`
: Fills `Out` with what a channel is playing.

`void rc_DebugInput(rc_InputInfo *Out)`
: Fills `Out` with this frame's input state.

`rc_Color rc_DebugPixel(int x, int y)`
: The 15-bit color of a composed pixel, or 0 if off screen.

`const int16_t *rc_DebugAudio(void)`
: The last frame's audio: `RC_AUDIO_FRAME_SAMPLES` stereo pairs (1,470 `int16_t` values, left first). Valid
  until the next frame. `NULL` without `RC_DEBUG`.

`void rc_DebugOverlay(bool Show)`
: Shows or hides the on-screen debug panel. It starts shown.

`void rc_DebugPrint(void)`
: Prints usage, dropped sprites, channels and inputs to the console.

---

## 17. Building the SDK

### Requirements

- [Emscripten](https://emscripten.org/) (`emcc`, `emar`) on your `PATH`
- GNU Make, `git`, `tar` and `lzip` (for `make dist`)
- Chromium, for `make test`, which runs the tests in it headless with Emscripten's `emrun`.
  `make test BROWSER=...` points at another browser
- Python 3 with tkinter, for the editors

On Windows, run the build from a POSIX shell such as Git Bash or MSYS2.

### Targets

The first build looks for `lib/raylib/libraylib.web.a`. If it is missing it builds raylib 6.0 from
`vendor/raylib`, cloning it from GitHub when that folder does not exist either.

| Target | What it does |
| --- | --- |
| `make` / `make release` | Full build into `rcsdk-v2.0.0/`: raylib, librc, the documentation, the tools and the BIOS |
| `make rcsdk` | Builds `librc.a` only |
| `make raylib` | Fetches and builds raylib for the web |
| `make test` | Builds the SDK, then builds the test cartridge both ways and runs it in headless Chromium |
| `make dist` | Packs the SDK as `rcsdk-v2.0.0.tar.lz` |
| `make clean` | Removes intermediate files, keeps raylib |
| `make distclean` | Removes everything built or downloaded |

> **Note:** make reads `.RECIPEPREFIX` as a single byte, so the Makefile must stay in ISO 8859-1
> (Windows-1252). If `make` fails with "permission denied", check that your editor has not re-saved it as
> UTF-8. `.gitattributes` keeps the encoding in the repository.

### Tests

`make test` builds the SDK, then builds and runs the tests in headless Chromium; `make -C tests view` serves
them, to watch in a browser.

The tests are a cartridge: one program under [`tests/`](tests/README.md) that checks every library function
against the behavior this reference documents. `tests/` is its project folder, as a game's would be, and it
builds against the SDK release with no test-only code in the library. It is built twice from the same
sources, as a color game and as a DMG game, each with its own cartridge header (`tests/rpc_bios.h`,
`tests/rp_bios.h`): copies of `bios.h` that the build checks still match it outside the cartridge header.
The program skips the BIOS's boot and makes the firmware calls itself.

Eleven suites run one after another inside the console's frames, reading the pixels, audio samples, channel
state, input state, save storage and usage counters through the `RC_DEBUG` functions: the clamping and
partial-copy rules, the 10-sprites-per-line drop order, sprite priority, the opposite-direction input rule,
the envelope, sweep and length timing, the music player's frame timing, the save's states and metadata
budget, and DMG mode. Each build writes its whole report to a log, `build/test/rpc_test.log` and
`build/test/rp_test.log`, and `make test` prints each suite's tally and every failed check from it. A check
that fails fails `make test`; both builds run either way.

### SDK layout

```
rcsdk-v2.0.0/
├── LICENSE
├── USAGE.md
├── GUIDE.md
├── inc/
│   ├── bios.h
│   ├── rcsdk/rc_dev.h
│   └── raylib/raylib.h
├── lib/
│   ├── rcsdk/librc.a
│   └── raylib/libraylib.web.a
├── tools/
│   ├── README.md
│   ├── arted.py
│   └── auded.py
└── bios/
    └── bios.c
```

### Repository layout

| Path | Contents |
| --- | --- |
| `inc/rc_dev.h` | The library's header |
| `src/` | SDK source: `core.c`, `display.c`, `dmg.c`, `audio.c`, `input.c`, `rng.c`, `save.c`, `platform.c` |
| `tools/` | Art and audio editors ([`tools/README.md`](tools/README.md)) |
| `bios/` | The BIOS a game builds in: `main()`, the logo and the scheme picker, and the save's open and stamp |
| `tests/` | The test cartridge, run with `make test` ([`tests/README.md`](tests/README.md)) |
| `vendor/`, `lib/`, `build/` | raylib source, built libraries and intermediate files (generated, not tracked) |
