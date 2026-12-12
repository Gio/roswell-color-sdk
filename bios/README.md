# bios

The Roswell Color **firmware**: power-on, the boot sequence with the console's logo and the picker a player
uses to choose what a DMG game's shades look like, and the hand-over to the game.

It is a folder of C source, not part of `librc.a`, and a game compiles it in:

```
emcc -std=c99 -Iinc/rcsdk game.c bios/bios.c lib/rcsdk/librc.a ...
```

The source, `bios.c`, lives here; its header is `inc/rcsdk/bios.h`. The whole of it is yours to change.

## The split

| | Is | Holds |
|---|---|---|
| **The library** (`librc.a`) | The machine | Mechanism without policy: the display, the audio, the input, the save store. |
| **The BIOS** (`bios.c`) | The firmware and the cartridge slot | `main()`, power-on, the boot sequence, opening and stamping the save, the hand-over. |
| **The game** | The cartridge | The cartridge header at the top of `bios.h`, and `rc_GameStart()`, its one entry point. |

The calls only the firmware makes are declared in `rc_dev.h` with the prefix `bios__`: `bios__Init()`,
`bios__DmgInit()`, `bios__DmgBgColors()`, `bios__DmgSpriteColors()`, `bios__SaveOpen()` and
`bios__SaveStamp()`. A game never makes them.

## The cartridge header

The BIOS is what a game reaches the library through, so `bios.h` is the game's header. Each of the game's
own files includes it first, in place of `rc_dev.h`, which `bios.h` includes after its **cartridge
header**: what the game is, what kind of game it is, and its save.

| | |
|---|---|
| **`BIOS_GAME_TITLE`** | The game's title: the browser tab's, and the save's `title` entry. Up to 63 characters. |
| **`BIOS_GAME_VERSION`** | Up to 15 characters, such as `"1.0"`. |
| **`BIOS_GAME_COMPANY`** | Up to 31 characters. |
| **`BIOS_GAME_YEAR`** | Up to 8 characters, such as `"2026"`. |
| **`RC_DMG`** | Uncomment it for a DMG game. Every file that includes `bios.h` then agrees on the DMG's limits, which is what `rc_dev.h` section 13 asks of every file of a program. It ships commented out: a color game. |
| **`BIOS_SCHEMES`**, **`BIOS_SCHEME_COUNT`** | A DMG game's color schemes, which the player picks from: `ART_DMG_SCHEMES` and `ART_DMG_SCHEME_COUNT`, as `tools/arted.py` exports them to `art.h`. `bios.h` then includes `art.h`. The count must be a plain number, as arted writes it, because the BIOS tests it with `#if`. Optional; a color game leaves them out. |
| **`BIOS_GAME_UUID`** | The name of the game's save, made once (`uuidgen`, or Python's `uuid.uuid4()`) and never changed. Other games read the save's metadata by it. It ships as the all-zero UUID, which the console refuses, so a game saves nothing until it has its own. |
| **`BIOS_GAME_KEY`** | Two bytes of the game's choosing that writing the save requires. It ships as `0x0000`. |
| **`BIOS_SAVE_SIZE`** | The size of the game's save RAM: uncomment one of the seven lines, 0 or 4 KB to 128 KB. It ships set to 8 KB. A save of size 0 holds only the console's entries below. |

The four text lines are printable ASCII, and longer text than the save keeps does not build.

A file that includes `rc_dev.h` before `bios.h` does not compile, so a file cannot end up built as the
wrong kind of game. The data files the editors write include `rc_dev.h` themselves, which is fine: nothing
in them differs between the two kinds.

## Using it

A game has no `main()`. It defines `rc_GameStart()`, which the BIOS calls once it has booted:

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

`rc_GameStart()` runs inside a frame, on a clean console at frame 0, with the save open. Calling `rc_Run()`
there switches the frames to the game's function and returns. The game can call `rc_Run()` again later to
change frame functions, and `bios_Again()` for a soft reset.

| | |
|---|---|
| **Power-on** | `main()` starts the console with `bios__Init()`, or `bios__DmgInit()` in a DMG game, titled `BIOS_GAME_TITLE`, and runs the boot sequence as its frame function. |
| **The logo** | The Zentec wordmark, one 8x8 tile a letter, fading in over 30 frames, held for 90 and out over 30: 150 frames, two and a half seconds. **Placeholder art** - draw the real one in `tools/arted.py` and paste its tiles over `TILES[]` in `bios.c`. |
| **The picker** | Hold **A + B + C** and press **Up** or **Down** to cycle the schemes. The logo redraws in each one as you go, and a row of four blocks under it shows the whole ramp. The hold does not run down while you are picking, so there is no hurry. DMG games that name schemes only. |
| **Skipping** | **Start** ends it at once, keeping the scheme the player is on. |
| **Handing over** | It resets the console, so the game gets a clean console at frame 0. A reset keeps the colors that were pushed, because they are the player's and not the game's. Then it opens the save, stamps the console's entries into it and commits if they changed, and calls `rc_GameStart()`. |
| **The save's stamp** | Six entries every save holds, as ASCII text: `title`, `game_id` (the UUID), `game_version`, `company`, `platform_code` (`"RP"` for a DMG game, `"RPC"` for a color one) and `year`. A game reads them but cannot set them. They let a catalog outside the console list every game that has run; `rc_dev.h` section 14 documents how saves are stored for it. |
| **Soft reset** | `bios_Again()` takes the frames back from the next frame, runs the sequence from the top, opens the save again (dropping what was not committed) and calls `rc_GameStart()` again. |
| **Both machines** | The same sequence serves a DMG game and a color one. It asks `rc_Dmg()` and writes shade selectors or colors to suit. |

## Changing it

The logo is `TILES[]` and `WORD[]` in `bios.c`, drawn into the background map by `Setup()`; the fade is
`Paint()`, which a DMG game takes in four steps because four shades is all it has. `FADE`, `HOLD` and the
positions are `#define`s at the top. Nothing else in the SDK depends on any of it - a console that wants a
different logo, a different combination or no picker at all replaces this folder, keeping `main()`, the
save's open and stamp, and the call to `rc_GameStart()`.
