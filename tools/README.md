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
each kind of thing, and so does the audio export, under `data/`. The headers go
to `inc/`:

| Folder | What is in it |
| --- | --- |
| `assets/` | The source. Art: `art.json`, and one file per thing in `palettes/`, `schemes/` (a DMG project's own), `fonts/`, `tiles/`, `sprites/`, `metatiles/` and `scenes/`. Audio: `audio.json`, and one file per thing in `waves/`, `instruments/`, `music/` and `sounds/` |
| `data/art/` | The art, one file for each kind: `palettes.c`, `fonts.c`, `tiles.c`, `sprites.c`, `metatiles.c`, `scenes.c`, and `art.c` (the `ART_METATILES` and `ART_SCENES` tables). A DMG project writes `schemes.c` (the `ART_DMG_SCHEMES` table) where a color one writes `palettes.c`. `art.h` goes to `inc/` |
| `data/audio/` | The audio, one file for each kind: `waves.c`, `music.c` (the songs), `sounds.c` (the sound effects), `audio.c` (the `AUD_SONGS` and `AUD_SFXS` tables) and `audio_driver.c` (plays a song and sound effects together). `audio.h` goes to `inc/` |
| `inc/` | The headers: `art.h`, which declares all of the art, and `audio.h`, which declares the music, the sound effects, the waves and the driver |

Instruments are not exported: their settings go into every note that uses them.

The C files include their header by name (`#include "art.h"`, `#include "audio.h"`), so `inc/` must be on the
game's include path (`-Iinc`).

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
new audio project exports to `data/audio` beside its folder.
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
  call that stamps one, so a game copies its `Cells` into a layer with `rc_MapSet()`.
- A **scene** (`scenes/<id>.json`) is a whole background screen: a map of up to 32x32 cells and the tiles it
  uses, up to 256 of them, which are the scene's own and not a tile set's. Load the tiles into a bank, bind it,
  and `rc_MapLoad()` the `.Map`. `ART_SCENES[]` lists the scenes in the order `art.json` gives.
- In C: `ART_PAL_<NAME>`, `ART_FONT_<NAME>_*`, `ART_TILES_<NAME>` (with `_COUNT`), `ART_SPRITE_<NAME>`,
  `ART_MT_<NAME>` and `ART_SCENE_<ID>`. A sprite or metatile also points at its tile set (`.Tiles`,
  `.TileCount`). `#include "art.h"`; the game's `-Iinc` finds it.
- The export is one C file for each kind (`fonts.c`, `scenes.c`, ...), holding every thing of that kind, and all
  of them are written even when empty, so a build can list them. A game that links any scene links all of them.
  Export removes the one a project's kind leaves out (`schemes.c` in a color project, `palettes.c` in a DMG one)
  if an earlier export wrote it.
- A metatile's **ID** is its place in the Metatiles list, from 0 (at most 256, so it fits a byte). The export
  names it `ART_MTID_<NAME>` and indexes `ART_METATILES[]` by it: `ART_METATILES[ART_MTID_WATER]`, with
  `ART_METATILE_COUNT` of them. Move up / Move down reorder the list; New and Duplicate add at the end so no
  existing ID changes, while Delete and Move renumber the ones they pass, so export and rebuild after them.
- The New menu makes a palette, scheme, font, tile set, sprite, metatile, tile or scene; File > Save writes the
  project; File > Export C writes the C. Help > Keys lists the controls.
- The palette a font, tile set or scene is shown in can be one of the project's or one of the three DMG
  color schemes, which the editor supplies and no project holds: **DMG greenscale** (the DMG's own screen,
  where a DMG game boots), **DMG grayscale** and **DMG inverted**. A DMG game writes shade selectors and
  never a color, so those three are how its art really looks; they cannot be edited or exported.
- A color scene or metatile can mix background palettes: a cell's palette number (0-7, the Palette spinner
  by the brush) picks the colors it is shown in. The "Palettes shown as" row of the scene and metatile editors
  says what each number shows: a palette or scheme of the project, or "(as preview)". A game binds the real ones
  with `rc_BgPalette()`, so this is a note for the editor (kept as `bg_palettes` in the scene's or tile set's
  file, never exported). A metatile uses its tile set's.
- A **DMG project** (`"dmg": true` in `art.json`, File > DMG project in the editor) holds art for a DMG game.
  The editor holds it to one 256-tile slot of each layer group, so a tile set, a font or a scene holds up to
  256 tiles; it offers the DMG schemes first, grays out the cell attributes a DMG cell cannot hold, and offers
  sprite palettes 0 and 1 only, both shown as shades 1, 2, 3 (a DMG game sets what they hold while it runs).
  `check` reports every attribute and tile count the art could not use as a DMG game, and the export writes
  no palettes, since a DMG game names no color (they stay in the project as the editor's preview). What it
  writes instead is `schemes.c`: `ART_DMG_SCHEMES`, the colors each scheme's shades stand for, for the
  console to push with `bios__DmgBgColors()` and `bios__DmgSpriteColors()`. The library holds none of them.
- A **scheme** is three ramps of four colors: the background's, sprite palette 0's and sprite palette 1's.
  The first three — **DMG greenscale**, **DMG grayscale** and **DMG inverted** — are the editor's own: every
  DMG project has them, they are in none of its files, and they cannot be renamed, recolored or deleted, so
  `ART_DMG_GREENSCALE` means the same thing everywhere. New > Scheme adds one of the project's own after
  them (`schemes/<name>.json`), and Duplicate on a locked one is how you start from it. The order in the
  Schemes pane is the export order, and `ART_DMG_<NAME>` is a scheme's place in the table.
  `arted.py new [art dir] --dmg` makes one, and File > DMG project turns an existing project into one or back: none of
  the art changes, only what the editor allows, reports and exports.
- File > Import files and File > Import folder add art from elsewhere, after what the project has: things' JSON
  files, a whole art project, or a folder of JSON files (searched all the way down; a file's folder, such as
  `palettes/` or `tiles/`, or else its fields say what it is). A name that is taken, as it comes out in C,
  becomes `name_2`, `name_3`, ... (a thing identical to the one already there is used instead), and what the
  imported things name follows. A sprite or metatile from an art project brings its tile set, and a font, tile
  set or scene its preview palette. In the editor an import is one undo step. `arted.py import <art dir>
  <source>...` does the same from the command line and saves.
- `check` lists anything that would stop the export. `check`, `new`, `export` and `import` need no display.

### The art project's files

All JSON, one file per thing. The lists in `art.json` give the order of everything, and the export keeps it.

| File | What it holds |
| --- | --- |
| `art.json` | `"palettes"`, `"schemes"` (only if it has any), `"fonts"`, `"tiles"`, `"sprites"` and `"metatiles"`: lists of names. `"scenes"`: a list of IDs, in `ART_SCENES` order. `"export"`: the C folder. `"include"`: the `art.h` folder. `"dmg": true` in a DMG project, left out of a color one |
| `palettes/<p>.json` | `"name"`, `"colors"`: 4 `"#rrggbb"`, shade 0..3. Exported as `rc_Color`, 5 bits a channel, so close colors may come out the same |
| `schemes/<s>.json` | `"name"`, and `"bg"`, `"obp0"` and `"obp1"`: 4 `"#rrggbb"` each, shade 0..3 |
| `fonts/<f>.json` | `"name"`, `"preview"`, `"size": [w, h]`, `"chars"`, `"fallback"`, `"tiles": [tile]` |
| `tiles/<t>.json` | `"name"`, `"desc"`, `"preview"`, `"bg_palettes"` (optional), `"tiles": [tile]` |
| `sprites/<s>.json` | `"name"`, `"label"` (optional), `"tiles"`: its tile set's name, `"box": [w, h, x, y]`, `"frames": [[part]]` |
| `metatiles/<m>.json` | `"name"`, `"tiles"`: its tile set's name, `"speed"`, `"frames"`: a list of 4 `[tile, attr]` cells each |
| `scenes/<id>.json` | `"id"`, `"name"`, `"when"`, `"preview"`, `"bg_palettes"` (optional), `"tiles": [tile]`, `"map"`: rows of `[tile, attr]` |

- **tile**: 8 strings of 8 digits, a pixel each, 0..3. Drawn as background, a digit is that palette color;
  drawn as a sprite, 0 is transparent and 1..3 are the sprite palette's 3 colors.
- **A font's glyphs**: a glyph is w x h tiles (1..4 each), one for each character of `chars`, in that order.
  Glyph g is tiles g\*w\*h .. g\*w\*h + w\*h - 1, row by row. `chars` are Latin-1 (U+0001..U+00FF, one byte
  each in C); a character the font lacks is drawn with the fallback's glyph.
- **part**: `[dx, dy, tile, attr]`, an 8x8 hardware sprite at (dx, dy) from the draw origin, showing that tile
  of the sprite's tile set. Earlier parts are drawn on top. `box` is the bounding box, with x and y from the
  origin.
- **A metatile's frame**: its cells top-left, top-right, bottom-left and bottom-right, each a `[tile, attr]` of
  its tile set. `speed` is ticks (1/60 s) a frame.
- **attr**: the palette number in bits 0..2, 0x20 flip X, 0x40 flip Y, 0x80 priority (map) or behind (sprite).
  Tile numbers run 0..511 across both slots, and the export sets the slot 1 bit (0x08) itself. In a DMG
  project a cell's attr is 0, a part's holds palette 0 or 1 with the flips and behind, and tile numbers run
  0..255.
- **preview**: the palette the editor shows the art in (a sprite or metatile is shown in its tile set's): one of
  the project's palettes, one of its schemes, or `"DMG greenscale"`, `"DMG grayscale"` or `"DMG inverted"`. A
  scheme is shown through its `bg` ramp, and a sprite through `obp0` or `obp1`. The export ignores it.
- **bg_palettes**: in a color project, up to 8 names, one for each background palette number a cell can hold,
  left out when empty; `""` or a missing entry is the preview. The export ignores it.

### `art.h`

`art.h` declares everything the export writes, kind by kind, in the order the lists in `art.json` give. Its
types are `art_Scheme` (DMG only), `art_Part`, `art_Frame`, `art_Sprite`, `art_Metatile` and `art_Scene`.

**Palettes**, in a color project. `ART_PAL_<NAME>[4]` is a background palette: 4 colors, shade 0..3.
`ART_PAL_<NAME>_SPR[4 * 3]` is 4 sprite palettes: sprite palette k holds the 4 colors other than color k, in
order. Load all 4 into sprite palettes 0..3, or 4..7.

**DMG schemes**, in a DMG project, which has no palettes. A DMG game names no color: it writes shade
selectors, and a color scheme turns them into colors, so `rc_BgPalette()`, `rc_SpritePalette()` and
`rc_PaletteLoad()` do nothing for it. `ART_DMG_SCHEMES[ART_DMG_SCHEME_COUNT]` is the schemes. Each
`art_Scheme` holds its `Name` and three ramps of `RC_DMG_SHADES` colors, shade 0 first: `Bg` for the
background, and `Obp0` and `Obp1` for sprite palettes 0 and 1. `ART_DMG_<NAME>` is a scheme's place in the
table: `ART_DMG_GREENSCALE`, `ART_DMG_GRAYSCALE` and `ART_DMG_INVERTED` are 0..2, and the project's own follow.
The console pushes one with `bios__DmgBgColors()` and `bios__DmgSpriteColors()`, from the table a game names
in `bios.h` (`BIOS_SCHEMES`); which one a DMG game is shown in is the console's business, not the game's.

**Fonts**: `ART_FONT_<NAME>_W` and `_H` (a glyph's size in tiles), `_GLYPH_COUNT`, `_TILE_COUNT`,
`_TILES[_TILE_COUNT * 16]` and `_GLYPH[256]`. Glyph g is tiles g\*W\*H .. g\*W\*H + W\*H - 1 of `_TILES`, row by
row. `_GLYPH[(unsigned char)c]` is the glyph of character c, which is Latin-1 (write e-acute as `"\xe9"`); a
character the font lacks gives the fallback's glyph. `ART_FONT_W`, `ART_FONT_TILES`, `ART_FONT_GLYPH` and the
rest without a name are the first font's.

**Tile sets**: `ART_TILES_<NAME>[ART_TILES_<NAME>_COUNT * 16]`, 16 bytes a tile, ready for `rc_BankLoad()`.
Load a set into one bank; it can be bound for sprites, for the background, or both. In a color project a set
can hold more than 256 tiles: bind slot 0 to tiles 0..255 and slot 1 to tiles 256 on, and the map entries and
sprite parts that need slot 1 already carry `RC_MAP_SLOT1` or `RC_SPRITE_SLOT1`. A DMG game binds one slot,
so a DMG project's sets hold at most 256 tiles.

**Sprites**: `ART_SPRITE_<NAME>`, an `art_Sprite`: a metasprite drawn from one tile set (`.Tiles`,
`.TileCount`). Each of its `Frames` is a list of 8x8 hardware sprites (`Parts`, `Count`). A part's `Dx` and
`Dy` are its offset from the sprite's draw origin, and earlier parts are on top. `w`, `h`, `x` and `y` are the
bounding box, its top-left corner from the draw origin. A part's `Attr` holds:

- in a color project, the sprite palette 0..3 (one of the 4 an `ART_PAL_<NAME>_SPR` holds; add 4 to use
  palettes 4..7), the flips, behind, and the slot bit;
- in a DMG project, sprite palette 0 or 1 (OBP0 or OBP1), the flips and behind. A DMG game binds one slot, so
  there is no slot bit.

**Metatiles**: `ART_MT_<NAME>`, an `art_Metatile`: a 16x16 background block drawn from one tile set (`.Tiles`,
`.TileCount`). `Cells` holds 4 map entries a frame (top-left, top-right, bottom-left, bottom-right), and
`Speed` is ticks (1/60 s) a frame. `ART_MTID_<NAME>` is a metatile's ID, its place in the editor's list from
0, and `ART_METATILES[]` is indexed by it, `ART_METATILE_COUNT` of them. A level can keep its blocks as IDs and
look them up: `ART_METATILES[ART_MTID_WATER]`.

**Scenes**: `ART_SCENE_<ID>`, an `art_Scene`: its `Id`, its own tiles (`Tiles`, `TileCount`) and its `Map`.
Load the tiles into a bank, bind it, and `rc_MapLoad()` the map. `ART_SCENES[]` lists them all,
`ART_SCENE_COUNT` of them.

C has no empty arrays, so with no metatiles or no scenes, `ART_METATILES` or `ART_SCENES` is declared with one
entry, a null, and its count is 0.

## Audio: `auded.py`

Songs, sound effects, instruments and waves for the console's 4 channels (CH1 pulse with sweep, CH2 pulse,
CH3 wave, CH4 noise).

- A song (`music/<name>.json`) goes back to its loop row at its end, or stops there if it has none; a sound
  effect (`sounds/<name>.json`) plays once.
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
  effect takes the channels it uses from the song until it ends (see [`audio.h`](#audioh) below).
- Export removes the C files an earlier export wrote that this one does not, in the C folder and in its
  `music/`, `sounds/` and `waves/` folders, which an older layout used; such a folder goes too once it is empty.
  Only files an export wrote are removed.

### The audio project's files

All JSON, one file per thing. The lists in `audio.json` give the order of everything, and the export keeps it.

| File | What it holds |
| --- | --- |
| `audio.json` | `"waves"`, `"instruments"`, `"music"` and `"sounds"`: lists of names. `"export"`: the C folder. `"include"`: the `audio.h` folder |
| `waves/<name>.json` | `"name"`, `"samples"`: 32 hex digits, a sample each. They are read in either case and saved in capitals |
| `instruments/<name>.json` | an instrument (below) |
| `music/<name>.json` | `"name"`, `"speed"`, `"loop"`, `"rows": [row]`: a song |
| `sounds/<name>.json` | `"name"`, `"speed"`, `"rows": [row]`: a sound effect |

- **instrument**: `"name"`, `"type"` (`"pulse"`, `"wave"` or `"noise"`), then the fields of its type:
  - pulse: `"duty"` 12, 25, 50 or 75; `"volume"` 0..15; `"env_dir"` `"down"` or `"up"`; `"env_pace"` 0..7;
    `"length"` 0..64; `"sweep_pace"` 0..7, `"sweep_dir"` `"up"` or `"down"` and `"sweep_shift"` 0..7 (the
    sweep works on CH1 only).
  - wave: `"wave"` (a wave's name), `"level"` 100, 50, 25 or 0, `"length"` 0..256.
  - noise: `"width"` 15 or 7, `"volume"`, `"env_dir"`, `"env_pace"`, `"length"` 0..64.

  These are the console's `rc_Voice` fields ([USAGE.md section 10](../USAGE.md#10-audio)). A length of 0 plays
  until stopped, and n plays n/256 s; an `env_pace` of n changes the volume by 1 every n/64 s; a `sweep_pace`
  of n changes the period by period >> `sweep_shift` every n/128 s.
- **speed**: the frames a row lasts (60 frames = 1 s), 1..60, and it may have a fraction: row r starts on frame
  round(r \* speed). At 4 rows a beat that is 900 / speed BPM.
- **loop**: the row a song goes back to at its end, or `null` to stop there.
- **row**: 4 cells, for CH1 (pulse with sweep), CH2 (pulse), CH3 (wave) and CH4 (noise).
- **cell**:
  - `""`: nothing new; the channel keeps doing what it was doing.
  - `"off"`: stop the channel.
  - `"C-4 lead 12"`: play a note: the note's name, the instrument (optional: the channel's last one) and the
    volume 0..15 (optional: the instrument's). A-4 is 440 Hz, and a sharp is `"C#4"`. CH1 and CH2 play
    C-2..B-7, CH3 C-1..B-6 and CH4 C-0..B-7. On CH3 the volume picks the wave level (0 mute, 1..5 25%, 6..11
    50%, 12..15 100%). On CH4 the note picks the noise clock: the note's frequency x 128, the nearest the
    console has.
  - `"~C-4"`: slide: change the pitch of the note playing without restarting it (CH1..CH3).

### `audio.h`

`audio.h` declares the waves, the songs, the sound effects and the driver.

**Waves**: `AUD_WAVE_<NAME>[RC_WAVE_BYTES]`, 32 samples of 4 bits, high nibble first, ready for
`rc_AudioWave()`.

**Songs and sound effects**: `AUD_SONG_<NAME>` and `AUD_SFX_<NAME>`, each an `rc_Music`
([USAGE.md section 12](../USAGE.md#12-asset-data-formats)). `AUD_SONGS[]` and `AUD_SFXS[]` list them, in the order
`audio.json` gives, with `AUD_SONG_COUNT` and `AUD_SFX_COUNT` of them. C has no empty arrays, so with none, a
list is declared with one entry, a null, and its count is 0.

**The driver** (`audio_driver.c`) plays a song and up to 4 sound effects at a time. Call `aud_Update()` once
a frame, from the frame function:

    aud_MusicPlay(&AUD_SONG_TITLE);
    aud_SfxPlay(&AUD_SFX_BLIP);
    aud_Update();                       /* once every frame */

| Function | What it does |
| --- | --- |
| `aud_MusicPlay(Song)` | Plays a song from its start, replacing the one playing; `NULL` stops it |
| `aud_MusicStop()` | Stops the song, and the channels it plays that no sound effect holds |
| `aud_MusicPlaying()` | Whether a song is playing: false once a song with no loop has ended |
| `aud_SfxPlay(Effect)` | Starts a sound effect, which takes the channels it uses |
| `aud_SfxStop()` | Stops every sound effect, and the channels they hold |
| `aud_SfxPlaying()` | Whether any sound effect is playing |
| `aud_Stop()` | Stops everything |
| `aud_Update()` | Runs one frame of the song and the sound effects |

A sound effect holds the channels its events use from the moment it starts until it ends, and the song's
events on those channels are skipped meanwhile. When it ends, those channels stop, and the song takes them
back at its next note there. A sound effect started on a channel another one holds takes it from that one. If a
sound effect changed the wave, the song's is put back before its next note on CH3.

`rc_MusicPlay()` plays a song by itself too, but then sound effects are not kept apart from it, so use one or
the other.
