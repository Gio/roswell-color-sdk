# bios

The Roswell Color **boot sequence**: the console's logo, and the picker a player uses to choose what a DMG
game's shades look like.

It is a folder of C source, not part of `librc.a`, and a game compiles it in:

```
emcc -std=c99 -Iinc/rcsdk game.c bios/bios.c lib/rcsdk/librc.a ...
```

The source, `bios.c`, lives here; its header is `inc/rcsdk/bios.h`. The whole of it is yours to change.

The BIOS is what a game reaches the library through, so `bios.h` is the game's header. Each of the game's
own files includes it first, in place of `rc_dev.h`, which `bios.h` includes after its **cartridge
header**: what kind of game this is, and its save.

| | |
|---|---|
| **`RC_DMG`** | Uncomment it for a DMG game. Every file that includes `bios.h` then agrees on the DMG's limits, which is what `rc_dev.h` section 13 asks of every file of a program. It ships commented out: a color game. |
| **`BIOS_GAME_UUID`** | The name of the game's save, made once (`uuidgen`, or Python's `uuid.uuid4()`) and never changed. Other games read the save's metadata by it. It ships as the all-zero UUID, which `rc_SaveOpen()` refuses, so a game saves nothing until it has its own. |
| **`BIOS_GAME_KEY`** | Two bytes of the game's choosing that writing the save requires. It ships as `0x0000`. |
| **`BIOS_SAVE_SIZE`** | The size of the game's save RAM: uncomment one of the six lines, 4 KB to 128 KB. It ships set to 8 KB. |

The three save lines go to `rc_SaveOpen(BIOS_GAME_UUID, BIOS_GAME_KEY, BIOS_SAVE_SIZE)`; see `rc_dev.h`
section 14.

A file that includes `rc_dev.h` before `bios.h` does not compile, so a file cannot end up built as the
wrong kind of game. The data files the editors write include `rc_dev.h` themselves, which is fine: nothing
in them differs between the two kinds.

That is on purpose. What a shade looks like is the console's business, not the game's, and the schemes to
choose between live in the art project (`ART_DMG_SCHEMES`, exported by `tools/arted.py`), which the library
knows nothing about. Keeping the boot sequence in the game's own build is what lets it reach both.

## Using it

```c
#include "bios.h"
#include "art.h"

static void Apply(int k)
{
    rc_DmgBgColors(ART_DMG_SCHEMES[k].Bg);
    rc_DmgSpriteColors(0, ART_DMG_SCHEMES[k].Obp0);
    rc_DmgSpriteColors(1, ART_DMG_SCHEMES[k].Obp1);
}

static void Frame(void *User)
{
    if (bios_Frame(ART_DMG_SCHEME_COUNT, Apply))
        return;                     /* still booting */
    /* ...the game... */
}

int main(void)
{
    rc_Init("my game");
    rc_Run(Frame, NULL);
    return 0;
}
```

A color game passes `bios_Frame(0, NULL)`: it has no scheme to pick, since it names its own colors.

| | |
|---|---|
| **The logo** | The Zentec wordmark, one 8x8 tile a letter, fading in over 30 frames, held for 90 and out over 30: 150 frames, two and a half seconds. **Placeholder art** - draw the real one in `tools/arted.py` and paste its tiles over `TILES[]` in `bios.c`. |
| **The picker** | Hold **A + B + C** and press **Up** or **Down** to cycle the schemes. The logo redraws in each one as you go, and a row of four blocks under it shows the whole ramp. The hold does not run down while you are picking, so there is no hurry. DMG games only. |
| **Skipping** | **Start** ends it at once, keeping the scheme the player is on. |
| **Handing over** | It ends with `rc_Reset()`, so the game gets a clean console at frame 0. A reset keeps the colors that were pushed, because they are the player's and not the game's. |
| **Both machines** | The same sequence serves a DMG game and a color one. It asks `rc_Dmg()` and writes shade selectors or colors to suit, so there is nothing to compile two ways. |

## Changing it

The logo is `TILES[]` and `WORD[]` in `bios.c`, drawn into the background map by `Setup()`; the fade is
`Paint()`, which a DMG game takes in four steps because four shades is all it has. `FADE`, `HOLD` and the
positions are `#define`s at the top. Nothing else in the SDK depends on any of it - a console that wants a
different logo, a different combination or no picker at all replaces this folder.
