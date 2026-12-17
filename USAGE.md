# Roswell Color SDK: reference

This is the reference for the Roswell Color SDK: every function, limit, data format, and rule of the library
(`rc_dev.h`) and the firmware (`bios.h`, `bios.c`), and the procedure for building the SDK. The guide,
[`GUIDE.md`](GUIDE.md), shows them in use.

1. [Conventions](#1-conventions)
2. [The package and a game's build](#2-the-package-and-a-games-build)
3. [The cartridge header](#3-the-cartridge-header)
4. [The firmware](#4-the-firmware)
5. [The frame](#5-the-frame)
6. [Limits](#6-limits)
7. [Colors and palettes](#7-colors-and-palettes)
8. [Tiles and tile banks](#8-tiles-and-tile-banks)
9. [Background and window](#9-background-and-window)
10. [Sprites](#10-sprites)
11. [The picture](#11-the-picture)
12. [Audio](#12-audio)
13. [Music and sound effects](#13-music-and-sound-effects)
14. [Controls](#14-controls)
15. [System clock](#15-system-clock)
16. [DMG mode](#16-dmg-mode)
17. [Saves](#17-saves)
18. [Debug](#18-debug)
19. [Building the SDK](#19-building-the-sdk)

---

## 1. Conventions

**Names.** A name's prefix says whose it is.

| Prefix | Belongs to |
| --- | --- |
| `rc_`, `RC_` | The library. These are the functions, types, and constants a game uses. |
| `bios_`, `BIOS_` | The firmware: the cartridge header's settings, and the firmware's functions a game may call. |
| `bios__` | The library's functions for the firmware alone, which start the console and open the save. |
| `rc__` | The library's internals, and the checks of the debug build. Nothing calls them directly. |

**Nothing fails.** Saves aside, no function reports an error, and every call does as much of its work as it
can:

- An index out of range (a palette, bank, slot, layer, map cell, sprite, or channel) makes the call do nothing.
- A value out of range is held to the nearest legal value. The scroll is the exception: it wraps.
- A block of data that partly fits is copied as far as it fits.
- A `NULL` pointer where data is expected makes the call do nothing.

The debug build reports each of these as it happens ([section 18](#18-debug)).

**When a change shows.** The library holds the console's state: tiles, maps, palettes, sprites, and audio
channels. Once a frame, after the game's frame function returns, it draws the picture from that state and
generates that frame's audio. A change shows in the picture of the frame that made it, and only the state as
the frame ends is drawn: a palette, scroll, or sprite cannot be changed partway down the screen.

---

## 2. The package and a game's build

`make` builds the SDK into a package, `rcsdk-v1.0.0/` ([section 19](#19-building-the-sdk)):

| Path | Contents |
| --- | --- |
| `inc/bios.h` | The firmware's header. Its top is the cartridge header, which each game fills in for itself. |
| `inc/rcsdk/rc_dev.h` | The library's header |
| `inc/raylib/raylib.h` | The header of raylib, which the library is built on |
| `lib/rcsdk/librc.a` | The library |
| `lib/raylib/libraylib.web.a` | raylib, built for the web |
| `bios/bios.c` | The firmware's source |
| `README.md`, `USAGE.md`, `GUIDE.md`, `LICENSE` | The introduction, this reference, the guide, and the license |

A game is built from four things:

1. **Its own source.** Each of its files includes `bios.h` first, in place of `rc_dev.h`. `bios.h` reads the
   cartridge header and then includes `rc_dev.h`, so that the header's settings reach the library's header.
   A file that includes `rc_dev.h` before `bios.h` stops the build.
2. **Its own copy of `bios.h`**, with the cartridge header filled in ([section 3](#3-the-cartridge-header)).
   The folder that holds it goes ahead of the package's `inc/` on the include path, so that `bios.c` compiles
   against the game's copy too.
3. **The firmware, `bios/bios.c`**, compiled with the game's files and with the same settings.
4. **The two libraries**, `librc.a` and `libraylib.web.a`.

With the package in `rcsdk-v1.0.0/` and the game's files in the current folder:

```sh
emcc -std=c99 -O2 -I. -Ircsdk-v1.0.0/inc -Ircsdk-v1.0.0/inc/rcsdk \
    game.c rcsdk-v1.0.0/bios/bios.c \
    rcsdk-v1.0.0/lib/rcsdk/librc.a rcsdk-v1.0.0/lib/raylib/libraylib.web.a \
    -sUSE_GLFW=3 -o game.html
```

`-sUSE_GLFW=3` is required: raylib reaches the browser through Emscripten's GLFW. The build writes
`game.html`, `game.js`, and `game.wasm`, which a browser loads from a web server, such as `emrun game.html`
or `python3 -m http.server` in that folder.

The page is the console alone. The picture fills the page at the largest whole-number scale that fits,
centered on black with sharp pixels, and the page's title is the game's title. The arrow keys and the space bar
do not scroll the page.

---

## 3. The cartridge header

The top of `bios.h` is the cartridge header: settings that say what the game is. Each game keeps its own
copy of `bios.h` and fills them in.

| Setting | What it is |
| --- | --- |
| `BIOS_GAME_TITLE` | The game's title, up to 63 characters. It is the page's title, and it is written into the save. |
| `BIOS_GAME_VERSION` | The game's version, up to 15 characters, written into the save |
| `BIOS_GAME_COMPANY` | The game's maker, up to 31 characters, written into the save |
| `BIOS_GAME_YEAR` | The game's year, up to 8 characters, written into the save |
| `RC_DMG` | Defined, the game is a DMG game ([section 16](#16-dmg-mode)) |
| `BIOS_SCHEMES`, `BIOS_SCHEME_COUNT` | A DMG game's color schemes, from which the player picks. Define both or neither. |
| `BIOS_GAME_UUID` | The name of the game's save: a UUID in its 36-character form |
| `BIOS_GAME_KEY` | The key that writes the game's save: any 16-bit number |
| `BIOS_SAVE_SIZE` | The bytes of save RAM in the game's save: 0, or a power of two from 4096 to 131072 |

**Text.** The four text settings are printable ASCII. Text longer than its limit stops the build. A character
outside printable ASCII is written into the save as `?`.

**The save's name.** A UUID is made once, when the game is made, and never changed: a game that changes it
starts over with a new save. Its hexadecimal digits may be in either case. The all-zero UUID that `bios.h`
comes with is refused, so a game saves nothing until it is given its own ([section 17](#17-saves)). The UUID
is public: other games read the save's metadata by it.

**The key.** The key is written into the save, and only a game with the same key can write over it.

**The size.** `bios.h` lists the legal sizes, with one line left uncommented. Any other size counts as the
next legal size up, and any size above 131072 as 131072. A save of size 0 has no save RAM: it holds only what
the console writes into every save, so the game still appears in a catalog of saves.

**The schemes.** The schemes are read only in a DMG game. `BIOS_SCHEMES` names an array of schemes,
`ART_DMG_SCHEMES` in the template, and `BIOS_SCHEME_COUNT` the number of them, `ART_DMG_SCHEME_COUNT`, as an
integer constant that the preprocessor can test: the firmware tests it with `#if`. A scheme is an
`art_Scheme`, whose members `Bg`, `Obp0`, and `Obp1` are each four `rc_Color`s: the colors of shades 0 to 3
for the background, sprite palette 0, and sprite palette 1. The game's `art.h`, which `bios.h` includes,
declares them.

---

## 4. The firmware

The firmware is the program that starts the console, shows the Zentec wordmark, and hands the console over to
the game. It is supplied as source, `bios/bios.c`, and is compiled into the game.

### Power-on

The firmware has the program's `main()`. It starts the console, with `bios__DmgInit()` for a DMG game or
`bios__Init()` for a color game, and then runs the boot sequence as its frame function. The page is set up
here, with the game's title as its title.

### The boot sequence

1. The console is reset. The wordmark's tiles are loaded into a single bank, bound to background slot 0, and
   written into the background map.
2. The wordmark fades in over 30 frames, holds for 90, and fades out over 30: 150 frames, two and a half
   seconds. In a color game, background palette 0 fades from white to the wordmark's colors. In a DMG game,
   the shades fade in four steps.
3. **Start** skips the rest of the sequence, and the hand-over takes place in that frame.

**The scheme picker.** A DMG game with two or more schemes shows the four shades as blocks under the wordmark.
While the player holds **A**, **B**, and **C** together, **Up** steps to the next scheme and **Down** to the
previous one, wrapping around, and the wordmark is drawn in the scheme being picked. The hold does not end
while the three buttons are held. **Start** still skips, keeping the scheme. With one scheme there is no
picker, and that scheme is used. With none, a DMG game is shown on the DMG's own green screen
([section 16](#16-dmg-mode)).

### The hand-over

1. The console is reset ([`rc_Reset()`](#5-the-frame)). A DMG game keeps the scheme's colors.
2. The save is opened with the cartridge header's UUID, key, and size.
3. The console's entries are written into the save ([section 17](#17-saves)). If any of them changed, as on
   the game's first run, the save is committed.
4. `rc_GameStart()` is called. It runs inside a frame, so `rc_Run()` there installs the game's frame function
   from the next frame on, and returns.

The game starts with the console in this state:

| Part | State |
| --- | --- |
| Tiles | No banks; every slot unbound |
| Maps | Every cell of both layers tile 0, attributes 0 |
| Scroll and window | Scroll (0, 0); window at (0, 0), hidden |
| Sprites | Every sprite hidden, at (0, 0) with tile 0 and attributes 0; sprites 8 by 8 |
| Palettes | A color game: every color black. A DMG game: every shade selector the plain ramp. |
| Audio | Every channel silent and panned to both sides; master volume 7 on each side; wave RAM zeros; no music or sound effect |
| Controls | Nothing held. An input still held reads as pressed on the first frame. |
| Frames | `rc_FrameCount()` is 0 |
| Save | Open ([section 17](#17-saves)) |

### Functions

`void rc_GameStart(void)`
: The game's entry point, which the game defines. The firmware calls it at the hand-over, inside a frame.

`int bios_Scheme(void)`
: The index of the scheme in use: the one picked, or 0. Always 0 in a game without schemes.

`void bios_Again(void)`
: A soft reset. From the next frame, the boot sequence runs again from the start, with the scheme in use
  selected, and then the hand-over: the console is reset, the save is reopened (changes not committed are
  lost), and `rc_GameStart()` is called again. Call it from a frame function.

### The firmware's own functions

These are the library's functions for the firmware, which a game reaches through its cartridge header. A game
does not call them.

`void bios__Init(const char *Title)`, `void bios__DmgInit(const char *Title)`
: Start the console as a color game or a DMG game, and reset it. The first call sets up the page, titled
  `Title` (`"Roswell Color"` if `NULL`), and starts the system counter.

`int bios__SaveOpen(const char *Uuid, uint16_t Key, int Size)`
: Opens the game's save and returns what it found ([section 17](#17-saves)).

`bool bios__SaveStamp(const char *Title, const char *Version, const char *Company, const char *Year)`
: Writes the console's entries into the open save. True if any of them changed. False, changing nothing, if
  the save cannot be written.

`void bios__DmgBgColors(const rc_Color Ramp[4])`,
`void bios__DmgSpriteColors(int Palette, const rc_Color Ramp[4])`
: In a DMG game, set the colors of shades 0 to 3 for the background, or for sprite palette 0 or 1. They are
  kept through every reset. Elsewhere they do nothing.

---

## 5. The frame

The console runs at exactly 60 frames each second. A frame has five steps:

1. The controls are read ([section 14](#14-controls)).
2. The frame function runs.
3. The picture is composed from the display's state ([section 11](#11-the-picture)).
4. The music and the sound effects advance by one frame ([section 13](#13-music-and-sound-effects)), and the frame's 735 stereo samples are generated.
5. The frame count and the system counter advance.

`typedef void (*rc_FrameFn)(void *User)`
: A frame function. `User` is the pointer given with it to `rc_Run()`.

`void rc_Run(rc_FrameFn Frame, void *User)`
: Makes `Frame` the function called once each frame, with `User`. Inside a frame, as in `rc_GameStart()` or a
  frame function, it takes effect from the next frame and returns. The firmware's `main()` calls it outside a
  frame, where it starts the frames and does not return. `NULL` does nothing.

`uint32_t rc_FrameCount(void)`
: The frames completed since the console was last reset: 0 in `rc_GameStart()`, and one more at the end of
  each frame.

`void rc_Reset(void)`
: Returns the display, the audio, and the controls to the state the game starts in
  ([section 4](#the-hand-over)), sets the frame count to 0, and clears the debug build's warnings. The frame
  function, the save, the system counter, and a DMG game's scheme colors are kept.

**Timing.** Frames are run by the browser's clock, at 60 a second whatever the display's refresh rate. A
browser that falls behind runs up to four frames at once to catch up, and drops what remains. After a pause of
more than a quarter of a second, as when the page is hidden, the game continues as if one frame had passed.

---

## 6. Limits

A DMG game reaches part of the console. In a DMG build, the names marked † take the DMG values, so that arrays
sized by them fit either kind of game. The `RC_DMG_` names hold the DMG values in every build.

| Constant | Color | DMG | Meaning |
| --- | --- | --- | --- |
| `RC_SCREEN_WIDTH`, `RC_SCREEN_HEIGHT` | 160, 144 | | The picture, in pixels. 144 is also the number of lines. |
| `RC_FRAME_RATE` | 60 | | Frames each second |
| `RC_CHANNEL_MAX` | 31 | | The highest level of red, green, or blue |
| `RC_TOTAL_COLORS` | 32768 | | Colors in all |
| `RC_BG_PALETTES` † | 8 | 1 | Background palettes |
| `RC_BG_PALETTE_COLORS` | 4 | | Colors in a background palette |
| `RC_SPRITE_PALETTES` † | 8 | 2 | Sprite palettes |
| `RC_SPRITE_PALETTE_COLORS` | 3 | | Colors in a sprite palette, besides transparent |
| `RC_MAX_SCREEN_COLORS` † | 56 | 10 | Palette colors on screen at once |
| `RC_TILE_PIXELS` | 8 | | A tile's width and height |
| `RC_TILE_BYTES` | 16 | | Bytes in a tile |
| `RC_MAX_TILES` † | 768 | 384 | Tiles in all the banks together |
| `RC_MAX_BANKS` † | 768 | 384 | Banks |
| `RC_BIND_SLOTS` † | 2 | 1 | Slots for the background, and for the sprites |
| `RC_SLOT_TILES` | 256 | | Tile indexes in a slot |
| `RC_MAX_BG_TILES` † | 512 | 256 | Tiles the background and window can show at once |
| `RC_MAX_SPRITE_TILES` † | 512 | 256 | Tiles the sprites can show at once |
| `RC_MAP_SIZE` | 32 | | A map's width and height, in tiles |
| `RC_MAX_SPRITES` | 40 | | Sprites |
| `RC_MAX_SPRITES_PER_LINE` | 10 | | Sprites drawn on one line |
| `RC_AUDIO_CHANNELS` | 5 | | Audio channels |
| `RC_AUDIO_RATE` | 44100 | | Samples each second |
| `RC_AUDIO_FRAME_SAMPLES` | 735 | | Stereo samples each frame |
| `RC_PERIOD_MAX` | 2047 | | The highest period |
| `RC_VOLUME_MAX` | 15 | | The highest volume |
| `RC_ENV_PACE_MAX` | 7 | | The slowest envelope |
| `RC_PULSE_LENGTH_MAX`, `RC_NOISE_LENGTH_MAX` | 64 | | The longest length of a pulse or noise note |
| `RC_WAVE_LENGTH_MAX` | 256 | | The longest length of a wave note |
| `RC_SWEEP_PACE_MAX`, `RC_SWEEP_SHIFT_MAX` | 7, 7 | | The slowest sweep, and its largest shift |
| `RC_NOISE_SHIFT_MAX`, `RC_NOISE_DIVISOR_MAX` | 15, 7 | | A noise note's largest shift and divisor |
| `RC_WAVE_SAMPLES`, `RC_WAVE_BYTES` | 32, 16 | | Channel 3's wave RAM, in 4-bit samples and in bytes |
| `RC_WAVE24_SAMPLES`, `RC_WAVE24_BYTES` | 24, 12 | | The wave RAM of channel 4, and of channel 5 |
| `RC_MASTER_MAX` | 7 | | The highest master volume |
| `RC_BUTTON_COUNT` | 8 | | Inputs |
| `RC_SAVE_SIZE_MIN`, `RC_SAVE_SIZE_MAX` | 4096, 131072 | | The smallest and largest save RAM, other than none |
| `RC_SAVE_META_ENTRIES`, `RC_SAVE_META_BYTES` | 32, 1024 | | Metadata entries in a save, and bytes in their values |
| `RC_SAVE_RESERVED_ENTRIES`, `RC_SAVE_RESERVED_BYTES` | 6, 156 | | Of those, the entries and bytes kept for the console's own |
| `RC_SAVE_NAME_MAX` | 31 | | Characters in an entry's name |
| `RC_SAVE_TITLE_MAX`, `RC_SAVE_VERSION_MAX` | 63, 15 | | Characters in the title and version |
| `RC_SAVE_COMPANY_MAX`, `RC_SAVE_YEAR_MAX` | 31, 8 | | Characters in the company and year |
| `RC_DMG_SHADES` | | 4 | Shades |

---

## 7. Colors and palettes

`rc_Color` is a 16-bit color: red in bits 0 to 4, green in bits 5 to 9, and blue in bits 10 to 14, each 0 to
31. Bit 15 is ignored. On screen, each level is widened to eight bits, so 31 is full brightness.

`RC_RGB(r, g, b)`
: The color of the three levels, each taken from 0 to 31 by its low five bits.

`RC_COLOR_R(c)`, `RC_COLOR_G(c)`, `RC_COLOR_B(c)`
: The red, green, and blue levels of a color.

A background palette holds 4 colors: color *n* for pixel value *n*. A sprite palette holds 3 colors, for pixel
values 1 to 3; pixel value 0 of a sprite is transparent.

`void rc_BgPalette(int Palette, const rc_Color Colors[4])`
: Sets the colors of background palette `Palette`, 0 to 7.

`void rc_SpritePalette(int Palette, const rc_Color Colors[3])`
: Sets the colors of sprite palette `Palette`, 0 to 7.

`void rc_PaletteLoad(const rc_PaletteData *Data)`
: Sets a run of palettes from palette 0 on.

```c
typedef struct rc_PaletteData {
    const rc_Color *Bg;         /* BgCount palettes of 4 colors, one after another */
    const rc_Color *Sprite;     /* SpriteCount palettes of 3 colors, one after another */
    uint8_t BgCount;            /* 0 to 8 */
    uint8_t SpriteCount;        /* 0 to 8 */
} rc_PaletteData;
```

A count above 8 counts as 8, and a `NULL` list is skipped. In a DMG game, which writes shades instead of
colors, all three functions do nothing ([section 16](#16-dmg-mode)).

---

## 8. Tiles and tile banks

### The tile format

A tile is 8 by 8 pixels, each a value from 0 to 3, in 16 bytes. Each row is two bytes, from the top row down.
The first byte of a row holds the low bit of each pixel's value, and the second the high bit. Bit 7 is the
leftmost pixel.

| Pixel values, left to right | First byte | Second byte |
| --- | --- | --- |
| 0 1 2 3 0 1 2 3 | `0x55` | `0x33` |
| 3 3 3 3 3 3 3 3 | `0xFF` | `0xFF` |
| 1 0 0 0 0 0 0 0 | `0x80` | `0x00` |

### Banks

The video memory holds 768 tiles (384 in a DMG game). The game divides it into banks, each a run of tiles,
laid out one after another in the order given.

`int rc_BanksSetup(const int *Sizes, int Count)`
: Replaces the layout with `Count` banks, `Sizes[i]` tiles in bank `i`, and returns the number of banks.
  Every tile is cleared to value 0, and every slot is unbound; maps, palettes, and sprites are untouched. A
  negative size counts as 0. A bank that would pass the end of the video memory is cut short, and the banks
  after it have size 0. `Count` above the number of banks allowed counts as that number. `NULL`, or a `Count`
  of 0 or less, leaves no banks.

`int rc_BankCount(void)`
: The number of banks.

`int rc_BankSize(int Bank)`
: The tiles in bank `Bank`, or 0 if there is no such bank.

`void rc_BankLoad(int Bank, int First, const uint8_t *Tiles, int Count)`
: Copies `Count` tiles, 16 bytes each, into bank `Bank` from its tile `First` on. Tiles that would pass the
  end of the bank are not copied. Tiles may be loaded at any time.

`void rc_BankClear(int Bank)`
: Clears every tile of bank `Bank` to value 0.

### Slots

The background and window share one group of slots, and the sprites have another. Each group has two slots
(one in a DMG game). A slot shows a bank through 256 tile indexes: index *i* is tile `First` + *i* of the
bank. An index past the end of the bank, or any index of an unbound slot, shows a tile of value 0.

`void rc_BgBind(int Slot, int Bank, int First)`, `void rc_SpriteBind(int Slot, int Bank, int First)`
: Binds slot `Slot` of the background or sprite group to bank `Bank`, from its tile `First`. `RC_NO_BANK`, or
  a `First` outside the bank, unbinds the slot.

A map cell chooses slot 1 with `RC_MAP_SLOT1` and a sprite with `RC_SPRITE_SLOT1`; otherwise they use slot 0.
A bank may be bound to any number of slots, in either group. With both slots bound to different tiles, the
background can show 512 tiles at once, and so can the sprites.

---

## 9. Background and window

The background and the window are each a map of 32 by 32 cells, 256 by 256 pixels. `RC_LAYER_BG` and
`RC_LAYER_WINDOW` name them.

```c
typedef struct rc_MapEntry {
    uint8_t Tile;   /* the tile index, 0 to 255, in the cell's slot */
    uint8_t Attr;   /* the attribute bits below */
} rc_MapEntry;
```

| Bits | Name | Meaning |
| --- | --- | --- |
| 0 to 2 | `RC_MAP_PALETTE(n)` | The cell's background palette, 0 to 7 |
| 3 | `RC_MAP_SLOT1` | The tile is in slot 1 |
| 4 | | Unused |
| 5 | `RC_FLIP_X` | The tile is mirrored left to right |
| 6 | `RC_FLIP_Y` | The tile is mirrored top to bottom |
| 7 | `RC_MAP_PRIORITY` | The cell's pixels of value 1 to 3 cover sprites ([section 11](#11-the-picture)) |

`void rc_MapSet(int Layer, int x, int y, rc_MapEntry Entry)`
: Sets the cell at column `x`, row `y`.

`rc_MapEntry rc_MapGet(int Layer, int x, int y)`
: The cell at column `x`, row `y`, or tile 0 with attributes 0 outside the map.

`void rc_MapFill(int Layer, rc_MapEntry Entry)`
: Sets every cell of the layer.

`void rc_MapLoad(int Layer, int x, int y, const rc_MapData *Map)`
: Copies a block of cells into the layer, its top-left cell at column `x`, row `y`. Cells that fall outside
  the map are not copied; the block does not wrap.

```c
typedef struct rc_MapData {
    const rc_MapEntry *Entries;     /* Width * Height cells, row by row from the top */
    uint8_t Width;                  /* 1 to 32 */
    uint8_t Height;                 /* 1 to 32 */
} rc_MapData;
```

### Scrolling

`void rc_BgScroll(int x, int y)`
: Sets the background's pixel at the screen's top-left corner. The values wrap at 256, so any value is legal,
  and the background repeats at its edges: screen pixel (*sx*, *sy*) shows background pixel
  ((*sx* + `x`) mod 256, (*sy* + `y`) mod 256).

### The window

The window is a second, unscrolled layer over the background. It covers every pixel at and to the right of its
left edge and at and below its top edge, and shows its map from its top-left corner, wrapping at 256 pixels.
The window is opaque: where it is shown, the background is not, and the window's pixels of value 0 show the
window cell's own color 0.

`void rc_WindowPosition(int x, int y)`
: Places the window's top-left corner at screen pixel (`x`, `y`). An `x` below -7 counts as -7. A window at
  `x` 160 or more, or `y` 144 or more, covers nothing.

`void rc_WindowShow(bool Show)`
: Shows or hides the window.

The window uses the background's slots and palettes. In a DMG game, map attributes are dropped as cells are
written ([section 16](#16-dmg-mode)).

---

## 10. Sprites

The sprite table holds 40 sprites, each with a position, a tile, attributes, and whether it is shown.

| Bits | Name | Meaning |
| --- | --- | --- |
| 0 to 2 | `RC_SPRITE_PALETTE(n)` | The sprite palette, 0 to 7 |
| 3 | `RC_SPRITE_SLOT1` | The tile is in slot 1 |
| 4 | | Unused |
| 5 | `RC_FLIP_X` | The sprite is mirrored left to right |
| 6 | `RC_FLIP_Y` | The sprite is mirrored top to bottom |
| 7 | `RC_SPRITE_BEHIND` | The sprite is behind background and window pixels of value 1 to 3 |

`void rc_SpriteSize(int Size)`
: Makes every sprite `RC_SPRITE_8X8` (8 by 8 pixels) or `RC_SPRITE_8X16` (8 by 16).

`void rc_SpriteSet(int Sprite, int x, int y, uint8_t Tile, uint8_t Attr)`
: Sets sprite `Sprite`, 0 to 39, and shows it.

`void rc_SpriteMove(int Sprite, int x, int y)`
: Moves a sprite.

`void rc_SpriteTile(int Sprite, uint8_t Tile)`, `void rc_SpriteAttr(int Sprite, uint8_t Attr)`
: Change a sprite's tile or its attributes.

`void rc_SpriteShow(int Sprite, bool Show)`
: Shows or hides a sprite.

`void rc_SpritesHideAll(void)`
: Hides every sprite.

**Position.** (`x`, `y`) is the screen pixel of the sprite's top-left corner. A sprite may be partly or wholly
off screen, and what is off screen is not drawn. Positions are kept from -32768 to 32767.

**8 by 16 sprites** are two tiles: the tile index with its lowest bit cleared on top, and with it set below.
`RC_FLIP_Y` mirrors the whole 16 rows.

**Ten on a line.** For each line of the screen, the table is read from sprite 0 to sprite 39, and each shown
sprite whose rows cover the line counts, wherever its `x` is, off screen included. The first ten are drawn on
that line, and the rest are not. A hidden sprite does not count, so hiding a sprite takes it off the line and
moving it sideways does not.

---

## 11. The picture

Each pixel of the picture is decided in this order:

1. **Background or window.** If the window is shown and covers the pixel, the window's pixel is taken;
   otherwise the background's. Either gives a value from 0 to 3 and the cell's attributes.
2. **Sprite.** Of the sprites drawn on the line, the one lowest in the table with a pixel of value 1 to 3 here
   is the front sprite.
3. **Priority.** The front sprite is shown unless the background or window pixel is 1 to 3 and either the cell
   has `RC_MAP_PRIORITY` or the sprite has `RC_SPRITE_BEHIND`. Only the front sprite is tested: where it is
   behind, the background shows, even over another sprite that is not.
4. **Color.** A sprite pixel of value *v* takes color *v* − 1 of its sprite palette. A background or window
   pixel of value *v* takes color *v* of its cell's palette.

---

## 12. Audio

The console has five channels, mixed into stereo at 44,100 samples each second.

| Channel | Kind | Voice fields it reads |
| --- | --- | --- |
| `RC_CH1`, `RC_CH2` | Pulse, with sweep | `Period`, `Length` (to 64), `Volume`, `EnvDir`, `EnvPace`, `Duty`, `SweepPace`, `SweepDir`, `SweepShift` |
| `RC_CH3` | Wave, 32 samples | `Period`, `Length` (to 256), `WaveLevel` |
| `RC_CH4`, `RC_CH5` | Wave, 24 samples, when `Noise` is 0 | `Noise`, `Period`, `Length` (to 256), `WaveLevel` |
| | Noise, when `Noise` is 1 | `Noise`, `Length` (to 64), `Volume`, `EnvDir`, `EnvPace`, `NoiseWidth`, `NoiseShift`, `NoiseDivisor` |

A note is described by an `rc_Voice`. A channel ignores the fields it does not read, and a value out of range
is held to the nearest legal one.

| Field | Values | Meaning |
| --- | --- | --- |
| `Period` | 0 to 2047 | The pitch. A pulse note sounds 131072 / (2048 − `Period`) Hz, a 32-sample wave 65536 / (2048 − `Period`) Hz, and a 24-sample wave 262144 / (3 × (2048 − `Period`)) Hz. |
| `Length` | 0 to the channel's limit | How long the note sounds, in 1/256 of a second. 0 sounds until stopped. |
| `Volume` | 0 to 15 | The starting volume |
| `EnvDir` | `RC_ENV_DOWN`, `RC_ENV_UP` | Whether the envelope lowers or raises the volume |
| `EnvPace` | 0 to 7 | Every `EnvPace` / 64 of a second, the volume moves one step, stopping at 0 or 15. 0 holds it. |
| `Duty` | `RC_DUTY_12`, `RC_DUTY_25`, `RC_DUTY_50`, `RC_DUTY_75` | The part of each cycle that is high: 12.5, 25, 50, or 75 percent |
| `SweepPace` | 0 to 7 | Every `SweepPace` / 128 of a second, the sweep moves the period. 0 turns the sweep off. |
| `SweepDir` | `RC_SWEEP_UP`, `RC_SWEEP_DOWN` | Whether the sweep raises or lowers the period, and so the pitch |
| `SweepShift` | 0 to 7 | Each sweep step moves the period by `Period >> SweepShift`. 0 turns the sweep off. |
| `WaveLevel` | `RC_WAVE_MUTE`, `RC_WAVE_100`, `RC_WAVE_50`, `RC_WAVE_25` | A wave's volume: silent, full, half, or a quarter |
| `NoiseWidth` | `RC_NOISE_15BIT`, `RC_NOISE_7BIT` | The noise generator's length. 7 bits repeats sooner, and sounds more like a tone. |
| `NoiseShift` | 0 to 15 | With `NoiseDivisor`, the noise generator's rate: 262144 / (*d* × 2^`NoiseShift`) Hz, where *d* is `NoiseDivisor`, or ½ when it is 0. From 14 the generator stops, and the channel is silent. |
| `NoiseDivisor` | 0 to 7 | See `NoiseShift` |
| `Noise` | 0, 1 | The kind of note on channel 4 or 5: a wave or noise |

For a pitch of *f* Hz, a pulse note's period is 2048 − 131072 / *f*, a 32-sample wave's is 2048 − 65536 / *f*,
and a 24-sample wave's is 2048 − 262144 / (3 × *f*). The same period sounds an octave lower on channel 3 than
on a pulse channel, and a fourth higher on channel 4 or 5 than on channel 3.

A note of length *L* sounds for exactly ⌈*L* × 44100 / 256⌉ samples. An upward sweep that would carry the
period past 2047 stops the channel. The sweep tests this as the note starts, at each step, and one step ahead,
so a note may stop a step early.

### Functions

`void rc_AudioNote(int Channel, const rc_Voice *Voice)`
: Starts a note on a channel, replacing what it was playing. The note starts from the beginning of its
  waveform, envelope, sweep, and length; the channel's pan is kept. A pulse or noise note with `Volume` 0 and
  `EnvDir` `RC_ENV_DOWN` does not start, nor does a sweep that would overflow at once.

`void rc_AudioStop(int Channel)`
: Silences a channel.

`void rc_AudioPeriod(int Channel, int Period)`
: Changes the period of a pulse or wave note without restarting it, for slides and vibrato. A sweep
  continues from the new period. Noise has no period.

`void rc_AudioVolume(int Channel, int Volume)`
: Changes the volume of the note on a channel without restarting it: 0 to 15 for pulse and noise, an
  `RC_WAVE_` level for a wave. An envelope carries on from the new volume.

`void rc_AudioDuty(int Channel, int Duty)`
: Changes the duty of the note on channel 1 or 2 without restarting it.

`void rc_AudioPan(int Channel, int Pan)`
: Sends a channel to `RC_PAN_OFF`, `RC_PAN_LEFT`, `RC_PAN_RIGHT`, or `RC_PAN_BOTH`. The pan is kept from note
  to note.

`void rc_AudioMaster(int Left, int Right)`
: Sets the volume of each side, 0 to 7. Level *n* is (*n* + 1) / 8 of full volume, so 0 is quiet but audible.

`void rc_AudioWave(int Channel, const uint8_t *Wave)`
: Loads the wave RAM of channel 3, 4, or 5: 4-bit samples, the high half of each byte first. Channel 3 takes 16
  bytes (32 samples), and channels 4 and 5 take 12 bytes (24 samples). Each has its own wave RAM, which keeps
  its shape while channel 4 or 5 plays noise. A wave note reads it as it plays, so a change is heard at once.

`bool rc_AudioActive(int Channel)`
: True while a channel sounds. False once its length runs out, its sweep overflows, or it is stopped, and for
  a note that did not start.

**The mix.** Each side adds the channels panned to it, scaled by its master volume. A filter takes out any
constant level, so silence and steady levels settle at zero. Each channel's output is averaged over the time
each sample covers, which keeps high pitches clean. All five channels at full volume reach full scale.

---

## 13. Music and sound effects

Music and sound effects are made of the same audio: a table of events, each a call to an audio function,
which the library plays one frame at a time. How it is played makes the difference: `rc_MusicPlay()` repeats
it until stopped, and `rc_SfxPlay()` plays it once, over the music.

```c
typedef struct rc_AudioEvent {
    uint32_t Frame;         /* the frame it plays on; events are sorted by it */
    uint8_t  Channel;       /* RC_CH1 to RC_CH5 */
    uint8_t  Op;            /* what it does, below */
    uint16_t Value;         /* for RC_AUDIO_PERIOD, PAN, VOLUME, and DUTY */
    const uint8_t *Wave;    /* for RC_AUDIO_WAVE */
    rc_Voice Voice;         /* for RC_AUDIO_NOTE */
} rc_AudioEvent;

struct rc_Audio {
    const rc_AudioEvent *Events;
    uint32_t EventCount;
    uint32_t FrameCount;    /* the length in frames */
};
```

| `Op` | Calls |
| --- | --- |
| `RC_AUDIO_NOTE` | `rc_AudioNote(Channel, &Voice)` |
| `RC_AUDIO_STOP` | `rc_AudioStop(Channel)` |
| `RC_AUDIO_PERIOD` | `rc_AudioPeriod(Channel, Value)` |
| `RC_AUDIO_PAN` | `rc_AudioPan(Channel, Value)` |
| `RC_AUDIO_WAVE` | `rc_AudioWave(Channel, Wave)` |
| `RC_AUDIO_VOLUME` | `rc_AudioVolume(Channel, Value)` |
| `RC_AUDIO_DUTY` | `rc_AudioDuty(Channel, Value)` |

**Playing.** Each frame, before the audio is generated, the events of the current frame are played in the
table's order, and the audio moves on a frame. An event at or past `FrameCount` never plays.

### Music

`void rc_MusicPlay(const rc_Audio *Audio, int32_t LoopFrame)`
: Stops any music and starts this at its frame 0, whose events sound in the frame that called it. At its end
  it returns to `LoopFrame` and plays on from there, events of that frame included: 0 repeats all of it, and a
  later frame plays what comes before only once. `RC_MUSIC_NO_LOOP` (-1) plays it once, as does any other
  value outside 0 to `FrameCount` − 1. Audio that is `NULL`, has a `FrameCount` of 0, or has events but
  `NULL` for `Events` is not started.

`void rc_MusicStop(void)`
: Stops the music, silencing each channel it has played on.

`bool rc_MusicPlaying(void)`
: True while music plays.

### Sound effects

A sound effect is a sound played each time something happens: a single note, or a short sequence of notes.
`rc_SfxPlay()` plays it once, over the music. It holds every channel its events name, from the call until its
`FrameCount` frames have played.

Meanwhile the music, and notes from `rc_AudioNote()`, carry on unheard on those channels, and are heard again,
as far along as they have got, when the effect gives them back. The effect has its own wave RAM, which starts
as a copy of the game's, and its pan starts as the channel's. The audio functions act on the game's side of a
borrowed channel; `rc_AudioActive()` and `rc_DebugChannel()` report what is heard.

A new effect takes the channels it needs from effects already playing, and one left with none ends.

`void rc_SfxPlay(const rc_Audio *Audio)`
: Starts a sound effect, whose frame 0 sounds in the frame that called it. Audio that is `NULL`, has a
  `FrameCount` of 0, names no channel, or has events but `NULL` for `Events` is not started.

`void rc_SfxStop(void)`
: Ends every sound effect.

`bool rc_SfxPlaying(void)`
: True while a sound effect holds a channel.

**Direct notes.** A note started with `rc_AudioNote()` shares its channel with the music on equal terms: it
lasts until the music's next event there, and music that stops or ends silences it. A sound effect, even of
one note, is played with `rc_SfxPlay()`, which holds the channel.

---

## 14. Controls

The console has a direction pad and four buttons.

| Input | Value |
| --- | --- |
| `RC_BTN_UP` | `0x01` |
| `RC_BTN_DOWN` | `0x02` |
| `RC_BTN_LEFT` | `0x04` |
| `RC_BTN_RIGHT` | `0x08` |
| `RC_BTN_A` | `0x10` |
| `RC_BTN_B` | `0x20` |
| `RC_BTN_START` | `0x40` |
| `RC_BTN_C` | `0x80` |
| `RC_BTN_ALL` | `0xFF` |

The controls are read once, as each frame begins, and hold still through the frame.

`bool rc_Held(int Buttons)`
: True if any of `Buttons` is held.

`bool rc_Pressed(int Buttons)`
: True if any of `Buttons` went down this frame.

`bool rc_Released(int Buttons)`
: True if any of `Buttons` went up this frame.

**Opposite directions.** When Left and Right are both down, only the one pressed more recently is held. When
it is let go, the other is held again, without being pressed. Pressed in the same frame, Right wins over Left.
Up and Down work the same way, and Down wins in the same frame. A direction that was held at any time since it
went down reports released when it goes up.

**After a reset**, as at the hand-over, nothing is held, and an input still down reads as pressed on the next
frame. A game that begins on **Start** sees the press that skipped the wordmark.

### The devices

Every device below works at once, and their inputs are combined.

| Input | Keyboard | Gamepad |
| --- | --- | --- |
| Up, Down, Left, Right | Arrow keys | Direction pad, or left stick past halfway |
| A | Z | The left face button (X on an Xbox pad) |
| B | X | The bottom face button (A on an Xbox pad) |
| C | C | The right face button (B on an Xbox pad) |
| Start | Space | Start (Menu on an Xbox pad) |

As many as four gamepads are read.

### Feeding the controls

`void rc_InputFeed(int Buttons)`
: From the next frame's read on, the controls read `Buttons` instead of the devices, with every rule above
  applied. Each call replaces the last.

`void rc_InputFeedStop(void)`
: Returns the controls to the devices. A reset does the same.

While the controls are fed, the devices are not read, so the game cannot see the player's input. Fed input
serves for a demonstration that plays itself, and for tests.

---

## 15. System clock

`uint32_t rc_SystemClock(void)`
: The time of day, in seconds since the start of 1970 in UTC, from the computer's clock: 0 if the computer
  has none. It is read when called, so it can change during a frame.

`uint16_t rc_SystemCounter(void)`
: The microcontroller's free-running counter, which counts at 65,536 Hz and returns to 0 once each second.
  It counts game time: it holds still during a frame, and the end of each frame advances it by one frame's
  ticks, 1,092 or 1,093. In the *n*th frame of a second, counting from 0, it reads *n* × 65536 / 60, rounded
  down: 0, 1,092, 2,184 and so on to 64,443. The seconds are counted from power-on; neither a reset nor
  `bios_Again()` restarts them.

The counter's rate comes from the crystal: 4,194,304 Hz, divided by 4 for the processor clock and by 16 for
the counter.

---

## 16. DMG mode

A DMG game runs on the older machine inside the console, which has half the video memory, a single palette for
the background, two for the sprites, and four shades in place of colors. `#define RC_DMG` in the cartridge
header makes the game a DMG game.

`bool rc_Dmg(void)`
: True in a DMG game.

| Part | In a DMG game |
| --- | --- |
| Limits | The DMG values ([section 6](#6-limits)) |
| Slots | One slot in each group: slot 1 cannot be bound, and `RC_MAP_SLOT1` and `RC_SPRITE_SLOT1` are dropped |
| Map cells | Attributes are dropped as cells are written: every cell uses palette 0 and slot 0, with no flips or priority |
| Sprites | Attributes keep the flips, `RC_SPRITE_BEHIND`, and bit 0 of the palette, which picks sprite palette 0 or 1 |
| Colors | `rc_BgPalette()`, `rc_SpritePalette()`, and `rc_PaletteLoad()` do nothing |

### Shades

A DMG pixel's value chooses a shade through a shade selector, and the shade's color comes from the scheme the
player picked ([section 3](#3-the-cartridge-header)). The game writes the selectors, and never names a color.

`void rc_DmgBgShades(int S0, int S1, int S2, int S3)`
: Sets the shades of background and window pixel values 0 to 3.

`void rc_DmgSpriteShades(int Palette, int S1, int S2, int S3)`
: Sets the shades of pixel values 1 to 3 in sprite palette 0 or 1.

A shade out of range is held to 0 or 3. After a reset, every selector is the plain ramp, value *n* taking
shade *n*. Outside a DMG game, both functions do nothing. Rewriting the selectors is how a DMG game fades or
flashes.

The background, sprite palette 0, and sprite palette 1 each have their own four colors, which the firmware sets
from the scheme in use. A game without schemes is shown in the DMG's own greens, shade 0 to 3: `9BBC0F`,
`8BAC0F`, `306230`, and `0F380F`.

---

## 17. Saves

A game has one save, named by its UUID and written with its key. The save holds the game's save RAM and its
metadata: named entries, some written by the console, that any game can read. Saves are kept in the browser's
local storage, so games served from the same site share them, and only those can read each other's.

The firmware opens the save before it calls `rc_GameStart()` ([section 4](#the-hand-over)). Opening reads it
into a working copy, which the game reads and changes; nothing is stored until the game commits it.

### What the open found

| `rc_SaveState()` | Meaning | Commits |
| --- | --- | --- |
| `RC_SAVE_NEW` | No save yet: save RAM is zeros, and there is no metadata | Allowed |
| `RC_SAVE_LOADED` | The save was read into the working copy | Allowed |
| `RC_SAVE_LOCKED` | The save has another key: nothing was read | Refused |
| `RC_SAVE_DAMAGED` | The save cannot be read: nothing was read | Refused |
| `RC_SAVE_BAD_ID` | `BIOS_GAME_UUID` is not a UUID, or is all zeros | Refused |
| `RC_SAVE_NOT_OPEN` | No save has been opened yet | Refused |

When nothing was read, the working copy is empty: save RAM zeros and no metadata.

### Functions

`int rc_SaveState(void)`
: What the open found, above.

`void *rc_SaveData(void)`
: The working copy of save RAM, `rc_SaveSize()` bytes. Only those bytes are saved.

`int rc_SaveSize(void)`
: The bytes of save RAM: `BIOS_SAVE_SIZE`, made legal ([section 3](#3-the-cartridge-header)). 0 until a save
  is open.

`void rc_SaveRevert(void)`
: Drops the changes made since the last commit, reading the stored save into the working copy again. It does
  nothing when commits are refused.

`bool rc_SaveMetaSet(const char *Name, const void *Data, int Size)`
: Sets the entry `Name` in the working copy to `Size` bytes of `Data`, replacing an entry of that name. False,
  changing nothing, if the save has no save RAM, if the name is not legal or is one of the console's, if
  `Size` is negative or `Data` is `NULL` with a `Size` above 0, or if it does not fit: the game's entries
  together are at most 26 entries and 868 bytes.

`void rc_SaveMetaClear(const char *Name)`
: Removes the entry `Name` from the working copy. The console's entries cannot be removed.

`bool rc_SaveCommit(void)`
: Stores the working copy, replacing the stored save whole. False if commits are refused, if the stored save
  has another key by now or can no longer be read, or if the browser refuses to store it, as when its storage
  is full or turned off.

`bool rc_SaveExists(const char *Uuid)`
: True if a save is stored under `Uuid`, whichever game it belongs to.

`int rc_SaveMetaGet(const char *Uuid, const char *Name, void *Out, int Size)`
: Reads the entry `Name` of the save stored under `Uuid`, any game's, this game's included. It copies at most
  `Size` bytes to `Out` and returns the entry's whole length, or -1 if there is no such save or entry or it
  cannot be read. With `Out` `NULL` or `Size` 0, it returns the length alone. It reads what is stored, so this
  game's changes since its last commit are not seen.

An entry's name is 1 to 31 characters of `a` to `z`, `0` to `9`, `_`, and `-`. Its value is any bytes, empty
included.

### The console's entries

At the hand-over, the console writes six entries into every save, and commits them if any changed. A game
reads them with `rc_SaveMetaGet()`, but cannot set them. Their values are text, without a closing zero.

| Entry | Value |
| --- | --- |
| `title` | `BIOS_GAME_TITLE` |
| `game_id` | The save's UUID, in lowercase |
| `game_version` | `BIOS_GAME_VERSION` |
| `company` | `BIOS_GAME_COMPANY` |
| `platform_code` | `RPC` for a color game, `RP` for a DMG game |
| `year` | `BIOS_GAME_YEAR` |

**A change of size.** A save stored with another size of save RAM loads what fits, and the next commit stores
it at the new size. A game with save size 0 drops the game's own entries as the save is read.

**What is lost.** Changes not committed are lost at `bios_Again()`, which reopens the save, and when the page
is closed.

### The stored form

A save is stored in local storage under the name `rc.save.` followed by its UUID in lowercase, as text, one
field to a line:

```
RCSAVE 1
id 3f2a9c1e-7b4d-4e8a-9c21-5d6e7f809a1b
key 5a3c
data <the save RAM, in base64>
meta title <the value, in base64>
meta hiscore <the value, in base64>
```

The first line is `RCSAVE 1`. The `id` line must match the name, and the `key` line holds four hexadecimal
digits. A save missing either line, or with a line that cannot be read, is damaged. Lines may end in a
carriage return, and other lines are ignored.

---

## 18. Debug

A game built with `RC_DEBUG` defined is a debug build. Define it for every file of the game, `bios.c`
included, with `-DRC_DEBUG`, and rebuild every file when changing between builds. The library is the same in
both builds: it is never built with `RC_DEBUG`.

**Checks.** Calls to the library's functions are checked before they run, for indexes and values out of range,
`NULL` data, banks larger than the video memory, tiles and maps that do not fit, music and sound effect events
out of order, wave events on a pulse channel, a loop frame outside the music, button masks with bits outside
the eight inputs, DMG functions in a color game, color functions in a DMG game, and attributes a DMG game
drops. A check that fails prints a warning to the browser's console with the file and line of the call:

```
[rc] game.c:42: sprite 40 is outside 0..39
```

The call then runs as it would in a release build. Each warning is printed once for each place and text. After
256 different warnings, the rest are only counted. A reset clears the count.

**Dropped sprites.** Whenever the set of sprites dropped by the ten-on-a-line rule changes, it is printed:

```
[rc] frame 1200: 2 sprite(s) dropped by the 10-per-line limit: 11 (8 lines) 12 (8 lines)
[rc] frame 1260: no sprites dropped
```

**The panel.** A panel at the top-left of the page shows the frame count, the banks, tiles, sprites, busiest
line, dropped sprites, colors, and warnings, each channel's frequency, volume, and pan, and the inputs held. It
is shown from the start.

### Functions

The reports on sprites, lines, colors, and pixels describe the picture last composed: called during a frame,
they describe the frame before.

`void rc_DebugUsage(rc_Usage *Out)`
: The use of the console's resources.

```c
typedef struct rc_Usage {
    int Banks;                  /* banks in the layout */
    int TilesReserved;          /* tiles in all the banks */
    int TilesLoaded;            /* tiles loaded and not cleared */
    int BgTilesBound;           /* different tiles the background slots reach */
    int SpriteTilesBound;       /* different tiles the sprite slots reach */
    int SpritesVisible;         /* sprites shown */
    int BusiestLine;            /* the line with the most sprites covering it, or -1 */
    int BusiestLineSprites;     /* how many cover it, which may be more than 10 */
    int SpritesDropped;         /* sprites dropped on at least one line */
    int PaletteColorsShown;     /* palette colors on screen */
    uint32_t Warnings;          /* warnings since the last reset */
} rc_Usage;
```

`void rc_DebugLine(int Line, rc_LineInfo *Out)`
: The sprites on one line of the screen.

```c
typedef struct rc_LineInfo {
    int Covering;               /* shown sprites covering the line */
    int DrawnCount;             /* 0 to 10 */
    int DroppedCount;           /* Covering - DrawnCount */
    uint8_t Drawn[10];          /* sprite numbers, in table order */
    uint8_t Dropped[40];        /* sprite numbers, in table order */
} rc_LineInfo;
```

`int rc_DebugDropped(int Out[40])`
: Writes the numbers of the sprites dropped on any line, and returns how many.

`int rc_DebugSpriteDroppedLines(int Sprite)`
: The lines on which a sprite was dropped.

`void rc_DebugChannel(int Channel, rc_ChannelInfo *Out)`
: A channel's state.

```c
typedef struct rc_ChannelInfo {
    bool  Active;
    int   Period;               /* the period now, after any sweep */
    float FrequencyHz;          /* the pitch, or a noise note's rate */
    int   Volume;               /* the envelope's volume now: pulse and noise */
    int   Duty;                 /* channels 1 and 2 */
    int   EnvDir;
    int   EnvPace;
    int   LengthLeft;           /* 1/256 s left; 0 for no length */
    int   Pan;
    int   SweepPace;            /* channels 1 and 2 */
    int   SweepDir;             /* channels 1 and 2 */
    int   SweepShift;           /* channels 1 and 2 */
    int   WaveLevel;            /* wave notes */
    bool  Noise;                /* channel 4 or 5 playing noise */
    int   NoiseWidth;           /* noise notes */
    int   NoiseShift;           /* noise notes */
    int   NoiseDivisor;         /* noise notes */
} rc_ChannelInfo;
```

`void rc_DebugInput(rc_InputInfo *Out)`
: The inputs this frame.

```c
typedef struct rc_InputInfo {
    uint8_t Held;               /* held, after the opposite-direction rule */
    uint8_t Pressed;
    uint8_t Released;
    uint8_t Physical;           /* down on the devices, before that rule */
} rc_InputInfo;
```

`rc_Color rc_DebugPixel(int x, int y)`
: The color of a pixel of the picture, or 0 off screen.

`const int16_t *rc_DebugAudio(void)`
: The last frame's audio: 735 stereo samples, left first, 1,470 values in all, until the next frame.

`void rc_DebugOverlay(bool Show)`
: Shows or hides the panel.

`void rc_DebugPrint(void)`
: Prints the panel's report, and the dropped sprites, to the browser's console.

Without `RC_DEBUG`, these functions do nothing and report zeros, and `rc_DebugAudio()` returns `NULL`. They
cost nothing, and can stay in a release build.

---

## 19. Building the SDK

### Requirements

- Emscripten (`emcc` and `emar`) on the `PATH`
- GNU Make, `git`, and `tar`
- `gzip` and `lzip`, for `make dist`

### Targets

Run `make` at the root of the repository. The paths in this section are relative to it.

| Target | What it does |
| --- | --- |
| `make`, `make release` | Builds raylib if needed, then the library, and puts the package together in `rcsdk-v1.0.0/` |
| `make rcsdk` | Builds the library alone, as `build/librc.a` |
| `make raylib` | Builds raylib for the web, as `lib/raylib/libraylib.web.a`, with its header in `inc/raylib/` |
| `make dist` | Packs the package as `rcsdk-v1.0.0.tar`, `rcsdk-v1.0.0.tar.gz`, and `rcsdk-v1.0.0.tar.lz` |
| `make clean` | Removes `build/` and the package, keeping raylib |
| `make distclean` | Removes everything built or fetched: also `lib/`, `inc/raylib/`, `vendor/`, and the packs |

raylib is built only when `lib/raylib/libraylib.web.a` is missing, from its source in `vendor/raylib/`. When
that is missing too, raylib 6.0 is fetched from GitHub with `git`. The library is compiled with
`-std=c99 -Wall -Wextra -O2`.

> **Note:** make reads `.RECIPEPREFIX` as a single byte, so `GNUmakefile` must stay in ISO 8859-1
> (Windows-1252). If `make` fails with "permission denied", check that your editor has not saved it as UTF-8.
> `.gitattributes` keeps the encoding in the repository.

### The package

```
rcsdk-v1.0.0/
├── inc/
│   ├── bios.h
│   ├── rcsdk/rc_dev.h
│   └── raylib/raylib.h
├── lib/
│   ├── rcsdk/librc.a
│   └── raylib/libraylib.web.a
├── bios/
│   └── bios.c
├── README.md
├── USAGE.md
├── GUIDE.md
└── LICENSE
```

### The repository

| Path | Contents |
| --- | --- |
| `GNUmakefile` | The SDK's build |
| `inc/rc_dev.h` | The library's header |
| `src/` | The library's source: `core.c`, `display.c`, `dmg.c`, `audio.c`, `input.c`, `clock.c`, `save.c`, and `platform.c`, the one file that uses raylib and the browser; `internal.h` is shared between them |
| `bios/` | The firmware: `bios.c` and `bios.h` |
| `README.md`, `USAGE.md`, `GUIDE.md`, `LICENSE` | The introduction, this reference, the guide, and the license |
| `build/`, `lib/`, `inc/raylib/`, `vendor/`, `rcsdk-v1.0.0/` | Built and fetched files, which git ignores |
