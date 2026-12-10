# bios

The Roswell Color **boot sequence**: the console's logo, and the picker a player uses to choose what a DMG
game's shades look like.

It is a folder of C source, not part of `librc.a`, and a game compiles it in:

```
emcc -std=c99 -DRC_DMG -Iinc/rcsdk game.c bios/bios.c lib/rcsdk/librc.a ...
```

The source, `bios.c`, lives here; its header is `inc/rcsdk/bios.h`. The whole of it is yours to change.

Build it with the same flags as the rest of the game. `-DRC_DMG` belongs on the command line, not in one
file, the way `rc_dev.h` says of every file of a program: built without it the boot sequence still works,
but a debug build reports that its shade calls do nothing outside a DMG build.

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
| **Save size** | The size of the game's save RAM is declared in `bios.h`, as a cartridge header declares its RAM: uncomment one of the six `BIOS_SAVE_SIZE` lines, 4 KB to 128 KB, and pass it to `rc_SaveOpen()`. It ships set to 8 KB. |
| **Both machines** | The same sequence serves a DMG game and a color one. It asks `rc_Dmg()` and writes shade selectors or colors to suit, so there is nothing to compile two ways. |

## Changing it

The logo is `TILES[]` and `WORD[]` in `bios.c`, drawn into the background map by `setup()`; the fade is
`paint()`, which a DMG game takes in four steps because four shades is all it has. `FADE`, `HOLD` and the
positions are `#define`s at the top. Nothing else in the SDK depends on any of it - a console that wants a
different logo, a different combination or no picker at all replaces this folder.
