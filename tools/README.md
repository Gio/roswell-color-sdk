# tools

The tools for the game's art and audio. Each editor works on a project folder: the folder holds the project's
JSON files (the source), and the editor exports C from them. Python tools need only the standard library
(tkinter for the editors).

| Tool | What it does |
| --- | --- |
| `arted.py` | The art editor, its checks and its export to C |
| `auded.py` | The audio editor (music and sound effects), its checks and its export to C |

## Where things go

By default both projects live in `assets/` at the project root (the folder above `tools/`). Their files have
different names, so they share the folder. Each thing has its own JSON file. The art export writes one C file for
each kind of thing, and the audio export one for each song, sound effect and wave, under `data/`. The headers go
to `inc/`:

| Folder | What is in it |
| --- | --- |
| `assets/` | The source. Art: `art.json`, and one file per thing in `palettes/`, `schemes/` (a DMG project's own), `fonts/`, `tiles/`, `sprites/`, `metatiles/` and `scenes/`. Audio: `audio.json`, and one file per thing in `waves/`, `instruments/`, `music/` and `sounds/` |
| `data/art/` | The art, one file for each kind: `palettes.c`, `fonts.c`, `tiles.c`, `sprites.c`, `metatiles.c`, `scenes.c`, and `art.c` (the `ART_METATILES` and `ART_SCENES` tables). A DMG project writes `schemes.c` (the `ART_DMG_SCHEMES` table) where a color one writes `palettes.c`. `art.h` goes to `inc/` |
| `data/audio/` | The audio: `music/<name>.c` (a song each), `sounds/<name>.c` (a sound effect each), `waves/<name>.c` (a wave each), `audio.c` (the `AUD_SONGS` and `AUD_SFXS` tables) and `audio_driver.c` (plays a song and sound effects together) |
| `inc/` | The headers: `art.h`, which declares all of the art, and `audio.h`, which declares the music, the sound effects, the waves and the driver |

Instruments are not exported: their settings go into every note that uses them.

The C files include their header by name (`#include "art.h"`, `#include "audio.h"`), so `inc/` must be on the
include path; the Makefile's `-Iinc` does that.

## Running the editors

    py tools/arted.py
    py tools/auded.py

With no folder, each opens `assets/`. If it has no project yet, they make the folder if needed and put a blank
project in it. To work on another folder, give it on the command line (it is made too if it does not exist),
or use File > Open folder (Ctrl+O) in the editor:

    py tools/arted.py D:\games\mygame\art
    py tools/auded.py D:\games\mygame\audio

The other commands take the folder too, and default to `assets/` without it:

    py tools/arted.py new [art dir] [C dir] [--dmg] py tools/auded.py new [audio dir] [C dir]
    py tools/arted.py check [art dir]                py tools/auded.py check [audio dir]
    py tools/arted.py export [art dir] [C dir]       py tools/auded.py export [audio dir] [C dir]
                                                     py tools/auded.py wav [audio dir] <tune> <file>

**Where the C goes.** Each project remembers its export folder in its `art.json` or `audio.json`
(`"export"`, relative to the project, so they can move together), and where its header goes in `"include"`
(`inc` beside its folder; change it in the JSON). A new art project exports to `data/art` beside its folder; a
new audio project exports to `data/audio` beside its folder, and writes `music/`, `sounds/` and `waves/` in it.
A C dir given to `new` is used instead. File > Export folder in the editor changes it. A C dir given to
`export` is used for that run only.

## Art: `arted.py`

Palettes, DMG color schemes, fonts, tile sets, sprites, metatiles and scenes, each in its own file.

- A tile set (`tiles/<name>.json`) is a named list of 8x8 tiles. Each sprite and metatile names the tile set
  it is drawn from, and its parts or cells give tile numbers in that set. Several sprites and metatiles can
  share one set. A tile set that something uses cannot be deleted, and renaming it updates its users.
- A **metatile** (`metatiles/<name>.json`) is a 16x16 background block: four cells (top-left, top-right,
  bottom-left, bottom-right), each a tile of its tile set and an attribute (palette, flips, priority). More than
  one set of four cells makes it an animation, `speed` ticks (1/60 s) a frame. It is art only: the library has no
  call that stamps one, so a game copies its `Cells` into a layer with `rc_map_set()`.
- A **scene** (`scenes/<id>.json`) is a whole background screen: a map of up to 32x32 cells and the tiles it
  uses, up to 256 of them, which are the scene's own and not a tile set's. Load the tiles into a bank, bind it,
  and `rc_map_load()` the `.Map`. `ART_SCENES[]` lists the scenes in the order `art.json` gives.
- In C: `ART_PAL_<NAME>`, `ART_FONT_<NAME>_*`, `ART_TILES_<NAME>` (with `_COUNT`), `ART_SPRITE_<NAME>`,
  `ART_MT_<NAME>` and `ART_SCENE_<ID>`. A sprite or metatile also points at its tile set (`.Tiles`,
  `.TileCount`). `#include "art.h"`; the Makefile's `-Iinc` finds it.
- The export is one C file for each kind (`fonts.c`, `scenes.c`, ...), holding every thing of that kind, and all
  of them are written even when empty, so a build can list them. A game that links any scene links all of them.
  Export removes the one a project's kind leaves out (`schemes.c` in a color project, `palettes.c` in a DMG one)
  if an earlier export wrote it.
- A metatile's **ID** is its place in the Metatiles list, from 0 (at most 256, so it fits a byte). The export
  names it `ART_MTID_<NAME>` and indexes `ART_METATILES[]` by it: `ART_METATILES[ART_MTID_WATER]`, with
  `ART_METATILE_COUNT` of them. Move up / Move down reorder the list; New and Duplicate add at the end so no
  existing ID changes, while Delete and Move renumber the ones they pass, so export and rebuild after them.
- The New menu makes a palette, font, tile set, sprite, metatile, tile or scene; File > Save writes the
  project; File > Export C writes the C. Help > Keys lists the controls.
- The palette a font, tile set or scene is shown in can be one of the project's or one of the three DMG
  color schemes, which the editor supplies and no project holds: **DMG greenscale** (the DMG's own screen,
  where a DMG game boots), **DMG grayscale** and **DMG inverted**. A DMG game writes shade selectors and
  never a color, so those three are how its art really looks; they cannot be edited or exported.
- A color scene or metatile can mix background palettes: a cell's palette number (0-7, the Palette spinner
  by the brush) picks the colors it is shown in. The "Palettes shown as" row of the scene and metatile editors
  says what each number shows: a palette or scheme of the project, or "(as preview)". A game binds the real ones
  with `rc_bg_palette()`, so this is a note for the editor (kept as `bg_palettes` in the scene's or tile set's
  file, never exported). A metatile uses its tile set's.
- A **DMG project** (`"dmg": true` in `art.json`, File > DMG project in the editor) holds art for a DMG game.
  The editor holds it to one 256-tile slot of each layer group, so a tile set, a font or a scene holds up to
  256 tiles; it offers the DMG schemes first, grays out the cell attributes a DMG cell cannot hold, and offers
  sprite palettes 0 and 1 only, both shown as shades 1, 2, 3 (a DMG game sets what they hold while it runs).
  `check` reports every attribute and tile count the art could not use as a DMG game, and the export writes
  no palettes, since a DMG game names no color (they stay in the project as the editor's preview). What it
  writes instead is `schemes.c`: `ART_DMG_SCHEMES`, the colors each scheme's shades stand for, for the
  console to push with `rc_dmg_bg_colors()` and `rc_dmg_sprite_colors()`. The library holds none of them.
- A **scheme** is three ramps of four colors: the background's, sprite palette 0's and sprite palette 1's.
  The first three — **DMG greenscale**, **DMG grayscale** and **DMG inverted** — are the editor's own: every
  DMG project has them, they are in none of its files, and they cannot be renamed, recolored or deleted, so
  `ART_DMG_GREENSCALE` means the same thing everywhere. New > Scheme adds one of the project's own after
  them (`schemes/<name>.json`), and Duplicate on a locked one is how you start from it. The order in the
  Schemes pane is the export order, and `ART_<NAME>` is a scheme's place in the table.
  `arted.py new <art dir> --dmg` makes one, and File > DMG project turns an existing project into one or back: none of
  the art changes, only what the editor allows, reports and exports.
- File > Import files and File > Import folder add art from elsewhere: things' JSON files, a whole art project,
  or a folder of JSON files. A name that is taken becomes `name_2`, `name_3`, ... (a thing identical to the one
  already there is used instead), and what the imported things name follows. A sprite or metatile from an art
  project brings its tile set, and a font, tile set or scene its preview palette. `arted.py import <art dir>
  <source>...` does the same from the command line and saves.
- `check` lists anything that would stop the export. `check`, `new`, `export` and `import` need no display.
- The file layout is described at the top of `arted.py`.

## Audio: `auded.py`

Songs, sound effects, instruments and waves for the console's 4 channels (CH1 pulse with sweep, CH2 pulse,
CH3 wave, CH4 noise).

- A song (`music/<name>.json`) loops; a sound effect (`sounds/<name>.json`) plays once.
- An instrument (`instruments/<name>.json`) is a channel's settings: duty or wave, volume, envelope, length,
  sweep, noise width. A note names its instrument.
- A wave (`waves/<name>.json`) is the shape the wave channel (CH3) plays: 32 samples of 0..15, repeated at the
  note's pitch. The pulse and noise channels have fixed shapes, so only CH3 instruments use a wave.
- In C: `AUD_SONG_<NAME>`, `AUD_SFX_<NAME>` and `AUD_WAVE_<NAME>`, with the lists `AUD_SONGS` and `AUD_SFXS`.

- Songs and sound effects are grids of notes, a row at a time, typed on the keyboard like a piano
  (Help > Keys). Space plays from the cursor. What you hear is what the console plays: the preview is
  checked against the console sample for sample.
- `check` lists problems and `wav` writes a song or sound effect to a .wav. None of the commands need a
  display.
- In the game, `#include "audio.h"` (from `inc/`), call `aud_Update()` once a frame,
  `aud_MusicPlay(&AUD_SONG_TITLE)` for a song and `aud_SfxPlay(&AUD_SFX_BLIP)` for a sound effect. A sound
  effect takes the channels it uses from the song until it ends (the exported `audio.h` lists it all).
- The file layout is described at the top of `auded.py`.
