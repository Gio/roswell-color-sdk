#!/usr/bin/env python3
"""arted: a folder of game art (an art project) - the editor, and the export to Roswell Color C data.

The art project is the source of the game's art: this edits, checks and exports it. By default it is the
project's assets/ folder (the folder above tools/), and it exports to data/art/. Standard library only
(tkinter for the editor).

    python tools/arted.py [art dir]                        the editor
    python tools/arted.py export [art dir] [C out dir]     export to C       default C out dir: the project's
    python tools/arted.py check [art dir]                  list the problems that would stop an export
    python tools/arted.py new [art dir] [C out dir]        make a blank art project there (--dmg: a DMG one)
    python tools/arted.py import <art dir> <source>...     add art from elsewhere to it, and save

The art dir defaults to assets/. The editor opens the art project in that folder; a folder that does not
exist yet is made, with a blank art project in it. File > Open folder switches to another (typed, or
picked with Browse). Each project keeps where it exports to in art.json, relative to the project: "export"
for the C files (a new one exports to data/art beside it) and "include" for art.h (inc beside it).
File > Export folder changes the first; a C out dir given to `export` is used for that run only.
File > Save writes the project and File > Export C writes the C, the way `export` does.
Help > Keys lists the mouse and keyboard controls. export, check and import need no display or Tk.

File > Import files / Import folder (and `import`) add art from elsewhere to the project, after what it has. A
source is a thing's JSON file, an art project's folder (all of it), or a folder of things' JSON files (searched
all the way down; a file's folder - palettes/, tiles/, ... - or else its fields say what it is). A thing whose name
is taken (as it comes out in C) is renamed name_2, name_3, ..., unless it is the same as the one there, which is
used instead; what the imported things name (a sprite's or metatile's tile set, a preview palette) follows the
renames. A sprite or metatile from inside an art project brings its tile set along, and a font, tile set or
scene its preview palette. In the editor an import is one undo step.

A DMG project ("dmg": true in art.json, File > DMG project in the editor) holds art for a DMG game, which
reaches one 256-tile slot of each layer group, has no cell attributes, and has two sprite palettes that both
start at shades 1, 2, 3. The editor holds its art to that, shows it in a DMG color scheme, and `check` reports
anything the art could not do as a DMG game. Its palettes are not exported, since a DMG game names no
color; they stay in the project as the editor's preview of the art. What it exports instead is the schemes,
as ART_DMG_SCHEMES: the colors a shade stands for, for the console to push with rc_dmg_bg_colors() and
rc_dmg_sprite_colors(). Three of those schemes are the editor's own, the same in every project and in none
of its files; a project can add schemes of its own after them (schemes/<s>.json, New > Scheme), and those are
the ones it can change. The files are laid out the same either way: the flag is a budget, not a format, so a
project can be made one and turned back.

The layout of an art project (all JSON, one file per thing; the lists in art.json give the order):
  art.json             {"palettes", "schemes" (only if it has any), "fonts", "tiles", "sprites",
                        "metatiles": [names], "scenes": [ids, in ART_SCENES order], "export": the C folder, "include": the art.h folder,
                        "dmg": true in a DMG project (left out of a color one)}
  palettes/<p>.json    {"name", "colors": 4 x "#rrggbb", shade 0..3}
                       Exported as rc_color (5 bits a channel), so close colors may come out the same.
  schemes/<s>.json     {"name", "bg", "obp0", "obp1": each 4 x "#rrggbb", shade 0..3}
                       A DMG color scheme of the project's own, exported after the three the editor
                       holds, which are in every project and in none of its files.
  fonts/<f>.json       {"name", "preview", "size": [w, h], "chars", "fallback", "tiles": [tile]}
                       A glyph is w x h tiles (1..4 each), one glyph per character of chars, in that order.
                       Glyph g is tiles g*w*h .. g*w*h + w*h - 1, row by row. chars are Latin-1 (U+0001..U+00FF,
                       one byte each in C); a character the font lacks is drawn with the fallback's glyph.
                       Exported as ART_FONT_<NAME>_*; ART_FONT_TILES, ART_FONT_GLYPH, ... name the first font.
  tiles/<t>.json       {"name", "desc", "preview", "bg_palettes"?, "tiles": [tile]}: a tile set, for sprites,
                       metatiles or both.
  sprites/<s>.json     {"name", "label"?, "tiles": tile set name, "box": [w, h, x, y], "frames": [[part]]}
  metatiles/<m>.json   {"name", "tiles": tile set name, "speed", "frames": [[4 x [tile, attr]]]}
                       Its ID is its place in art.json's "metatiles" list, from 0 (at most 256): the editor's
                       Move up / Move down change it. The export names it ART_MTID_<NAME>.
  scenes/<id>.json     {"id", "name", "when", "preview", "bg_palettes"?, "tiles": [tile], "map": rows of [tile, attr]}

  tile      8 strings of 8 digits, a pixel each: 0..3. Drawn as background, that is the palette color;
            drawn as a sprite, 0 is transparent and 1..3 are the sprite palette's 3 colors.
  part      [dx, dy, tile, attr]: an 8x8 hardware sprite at (dx, dy) from the draw origin, showing that tile
            of the sprite's tile set. Earlier parts are drawn on top. box is the bounding box (x, y from
            the origin).
  metatile  16x16: cells TL, TR, BL, BR, each [tile, attr] of its tile set. speed: ticks a frame.
  scene     a whole background screen: a map of up to 32x32 [tile, attr] cells and the tiles it uses, up to 256,
            which are its own and not a tile set's. The export lists the scenes in ART_SCENES, in art.json order.
  attr      palette number in bits 0..2, 0x20 flip X, 0x40 flip Y, 0x80 priority (map) / behind (sprite).
            Tile numbers run 0..511 across both slots; the export sets the slot 1 bit (0x08) itself.
            In a DMG project a cell's attr is 0 and a part's holds palette 0 or 1 with the flips and behind,
            and tile numbers run 0..255: the one slot a DMG game binds.
  preview   the palette the editor shows this art in (sprites and metatiles: their tile set's): one of the
            project's palettes, one of its schemes, or one of the three the editor holds - "DMG greenscale",
            "DMG grayscale" or "DMG inverted", which no project's files hold. A scheme is shown through its
            bg ramp, and a sprite through obp0 or obp1. The export ignores it.
  bg_palettes  (a scene or tile set, in a color project; left out when empty) up to 8 names, one for each
            background palette number 0..7 a cell can hold: the palette or scheme the editor shows the cells
            with that number in. "" or a missing entry is the preview. A game binds what each number really
            holds with rc_bg_palette(), so this is a note of that for the editor; the export ignores it.
            A metatile is shown through its tile set's.

The export: art.h in the include folder, and in the C folder one file for each kind of thing, with every thing
of that kind in it in the order art.json lists them: palettes.c, fonts.c, tiles.c, sprites.c, metatiles.c,
scenes.c, and art.c (the ART_METATILES and ART_SCENES tables). A DMG project writes schemes.c where a color
one writes palettes.c: the ART_DMG_SCHEMES table, the colors its shades stand for, which the library does not
hold. Every file is written, even with nothing in it yet, so a build can list them. The one a project's kind
leaves out (schemes.c in a color project, palettes.c in a DMG one) is removed if an earlier export wrote it.

Sprite palettes: palette k of ART_PAL_<NAME>_SPR is the 4 shades minus shade k, so a sprite tile's
value v in a part with palette k shows shade SUBSETS[k][v - 1]. A DMG project exports no palettes at all.
"""
import copy
import functools
import json
import os
import re
import sys
import time
import traceback
import types
from pathlib import Path

try:
    import tkinter as tk
    from tkinter import colorchooser, filedialog, messagebox, ttk
    from tkinter import font as tkfont
except ImportError:     # no Tk (a bare Linux Python): export and check still work, the editor does not
    tk = ttk = types.SimpleNamespace(Frame=object, Canvas=object, Entry=object)

FLIP_X, FLIP_Y, SLOT1, PRIORITY = 0x20, 0x40, 0x08, 0x80
SUBSETS = [[s for s in range(4) if s != k] for k in range(4)]
MAX_SPRITE_TILES = MAX_BG_TILES = 512   # RC_MAX_SPRITE_TILES, RC_MAX_BG_TILES
MAX_SCENE_TILES = 256                 # a scene's tiles fit one slot, next to the font and the rest
DMG_SLOT_TILES = 256                    # RC_DMG_MAX_BG_TILES, RC_DMG_MAX_SPRITE_TILES: a DMG game's one slot
DMG_SPRITE_ATTR = 0x01 | FLIP_X | FLIP_Y | PRIORITY   # what a DMG sprite part's attr holds: OBP0 or OBP1, and these
MAX_PARTS = 40                          # RC_MAX_SPRITES
BG_SLOTS = 8                            # RC_BG_PALETTES: the background palette numbers a map cell can name
AS_PREVIEW = '(as preview)'             # what a background slot shows when it names no palette of its own
FONT_MAX_SIZE = 4                       # a glyph is up to 4x4 tiles
FONT_MAX_TILES = 512                    # a font fits one bank
OLD_FONT_CHARS = ''.join(map(chr, range(0x20, 0x80)))   # fonts saved before "chars": ASCII 0x20..0x7F
NEW_FONT_CHARS = ''.join(map(chr, range(0x20, 0x7f)))   # a new font: printable ASCII
GRAYS = ('#ffffff', '#aaaaaa', '#555555', '#000000')    # a new palette, light to dark
OFF = ('#8bac0f',) * 4                                  # a dark screen: every shade the console's own green
# The three DMG color schemes the editor holds, shade 0 first, as the console resolves a shade to a color.
# A DMG game writes shade selectors and never a color, and the library holds no scheme at all, so these are
# the editor's: every DMG project has them in front of its own, exports them as ART_DMG_SCHEMES, and cannot
# change them. The names hold a space, which NAME_RE keeps out of a palette's or a project scheme's, so
# nothing in a project can take one.
SCHEMES = {'DMG greenscale': ('#9cbd08', '#8cad08', '#316331', '#083908'),
           'DMG grayscale': ('#ffffff', '#a5a5a5', '#525252', '#000000'),
           'DMG inverted': ('#000000', '#008484', '#ffde00', '#ffffff')}
DMG_BOOT = 'DMG greenscale'                             # the scheme a DMG game boots in: its default preview
RAMPS = ('bg', 'obp0', 'obp1')      # a scheme's three ramps, in the order a console pushes them
# What a project's own scheme may not be called: the three the editor holds, and the names the export
# already uses. A scheme comes out as ART_<NAME>, so a prefix another kind owns is out too.
TAKEN_PREFIXES = ('PAL_', 'FONT_', 'TILES_', 'SPRITE_', 'MT_', 'MTID_', 'SCENE_')
MAX_METATILES = 256                     # a metatile's ID is its place in the list, and a game keeps it in a byte
NAME_RE = re.compile(r'^[A-Za-z][A-Za-z0-9_]*$')
GENERATED = 'GENERATED by tools/arted.py'
OLD_GENERATED = ('GENERATED by tools/artc.py', 'GENERATED by tools/art.py')   # what earlier versions wrote


# ================================================================ tiles
def tile_from_rows(rows):
    return bytearray(int(c) for r in rows for c in r)


def tile_rows(t):
    return [''.join(str(v) for v in t[y * 8:y * 8 + 8]) for y in range(8)]


def blank_tile():
    return bytearray(64)


def tpx(t, attr, x, y):
    """Pixel (x, y) of tile t drawn with attr's flips."""
    return t[((7 - y if attr & FLIP_Y else y) << 3) | (7 - x if attr & FLIP_X else x)]


def flip_x(t):
    return bytearray(t[(i & ~7) | (7 - (i & 7))] for i in range(64))


def flip_y(t):
    return bytearray(t[((7 - (i >> 3)) << 3) | (i & 7)] for i in range(64))


def rotate(t):
    """A quarter turn clockwise."""
    return bytearray(t[(7 - (i & 7)) * 8 + (i >> 3)] for i in range(64))


def flood(t, x, y, v, w=8, h=8):
    """Fills the 4-connected area of the color at (x, y) of w x h pixels t with v. Returns whether anything
    changed."""
    old = t[y * w + x]
    if old == v:
        return False
    todo = [(x, y)]
    while todo:
        x, y = todo.pop()
        if 0 <= x < w and 0 <= y < h and t[y * w + x] == old:
            t[y * w + x] = v
            todo += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    return True


def grid_flip_x(p, w, h):
    return bytearray(p[y * w + w - 1 - x] for y in range(h) for x in range(w))


def grid_flip_y(p, w, h):
    return bytearray(p[(h - 1 - y) * w + x] for y in range(h) for x in range(w))


def grid_rotate(p, n):
    """A quarter turn clockwise of n x n pixels."""
    return bytearray(p[(n - 1 - x) * n + y] for y in range(n) for x in range(n))


def grid_paste(p, w, h, src, sw, sh):
    """p with src (sw x sh) laid over its top-left corner."""
    out = bytearray(p)
    for y in range(min(h, sh)):
        out[y * w:y * w + min(w, sw)] = src[y * sw:y * sw + min(w, sw)]
    return out


def encode(t):
    """Roswell Color tile bytes: per row, low bit plane then high bit plane, bit 7 = leftmost pixel."""
    b = []
    for y in range(8):
        lo = hi = 0
        for x in range(8):
            v = t[y * 8 + x]
            lo |= (v & 1) << (7 - x)
            hi |= ((v >> 1) & 1) << (7 - x)
        b += [lo, hi]
    return b


# ================================================================ fonts
def default_fallback(chars):
    return '?' if '?' in chars else ' ' if ' ' in chars else chars[:1]


def glyph_of(f, ch):
    """The glyph a font draws ch with: its own, else the fallback's, else glyph 0."""
    g = f['chars'].find(ch)
    if g < 0:
        g = f['chars'].find(f.get('fallback') or '\0')
    return max(g, 0)


def glyph_tile(f, g, x, y):
    """(tile number, pixel index in it) of pixel (x, y) of glyph g."""
    w = f['size'][0]
    return g * w * f['size'][1] + (y >> 3) * w + (x >> 3), (y & 7) * 8 + (x & 7)


def glyph_get(f, g):
    """Glyph g's pixels, w*8 x h*8, row by row."""
    w, h = f['size']
    out = bytearray()
    for y in range(h * 8):
        for x in range(w * 8):
            t, i = glyph_tile(f, g, x, y)
            out.append(f['tiles'][t][i])
    return out


def glyph_put(f, g, px):
    w, h = f['size']
    for y in range(h * 8):
        for x in range(w * 8):
            t, i = glyph_tile(f, g, x, y)
            f['tiles'][t][i] = px[y * w * 8 + x]


def font_resize(f, w, h):
    """Makes every glyph w x h tiles, keeping its top-left pixels (cut or padded with 0)."""
    ow, oh = f['size']
    old = [glyph_get(f, g) for g in range(len(f['chars']))]
    f['size'] = [w, h]
    f['tiles'][:] = [blank_tile() for _ in range(len(f['chars']) * w * h)]
    for g, px in enumerate(old):
        new = bytearray(w * 8 * h * 8)
        for y in range(min(oh, h) * 8):
            for x in range(min(ow, w) * 8):
                new[y * w * 8 + x] = px[y * ow * 8 + x]
        glyph_put(f, g, new)


def font_set_chars(f, chars):
    """Gives the font these characters; each glyph stays with its character, new ones are blank.
    Returns how many glyphs with pixels were dropped."""
    n = f['size'][0] * f['size'][1]
    old = {ch: f['tiles'][g * n:(g + 1) * n] for g, ch in enumerate(f['chars'])}
    lost = sum(1 for ch, ts in old.items() if ch not in chars and any(any(t) for t in ts))
    f['tiles'][:] = [t for ch in chars for t in (old.get(ch) or [blank_tile() for _ in range(n)])]
    f['chars'] = chars
    if f.get('fallback') not in chars or not f.get('fallback'):
        f['fallback'] = default_fallback(chars)
    return lost


def chars_problem(chars):
    """Why a font cannot have these characters, or None."""
    if not isinstance(chars, str) or not chars:
        return 'A font needs at least one character.'
    bad = sorted({c for c in chars if not 1 <= ord(c) <= 255})
    if bad:
        return ('Only Latin-1 characters (U+0001..U+00FF) fit one byte in C, so %s cannot be in a font.'
                % ' '.join('U+%04X' % ord(c) for c in bad[:8]))
    dup = sorted({c for c in chars if chars.count(c) > 1})
    if dup:
        return 'Each character can be in a font once; these are there twice: %s' % chars_text(''.join(dup))
    return None


def chars_text(chars):
    """chars as typed in the editor: \\ for a backslash, \\xNN for anything that does not show."""
    return ''.join('\\\\' if c == '\\' else c if c.isprintable() else '\\x%02x' % ord(c) for c in chars)


def fallback_text(ch):
    """The fallback as the one-character field shows it. A space goes as \\x20: an entry that looks
    empty but holds a character is how you end up typing a second one by mistake."""
    return '\\x20' if ch == ' ' else chars_text(ch)


def parse_chars(text):
    """chars_text back to characters: (chars, None), or (None, why not)."""
    out = []
    for m in re.finditer(r'\\x([0-9a-fA-F]{2})|\\\\|\\(.?)|(.)', text, re.S):
        if m.group(1):
            out.append(chr(int(m.group(1), 16)))
        elif m.group(3) is not None:
            out.append(m.group(3))
        elif m.group(2) is not None:
            return None, 'Write a backslash as \\\\, and a character that does not show as \\x and 2 hex digits.'
        else:
            out.append('\\')
    chars = ''.join(out)
    return (None, chars_problem(chars)) if chars_problem(chars) else (chars, None)


def char_name(ch):
    """A character for a C comment, in ASCII."""
    o = ord(ch)
    return ('space' if ch == ' ' else 'backslash' if ch == '\\' else 'DEL' if o == 0x7f else
            "'%s'" % ch if 0x20 < o < 0x7f else '0x%02X' % o)


def blank_font(name, preview):
    """1x1 tiles for printable ASCII, all blank."""
    return {'name': name, 'preview': preview, 'size': [1, 1], 'chars': NEW_FONT_CHARS,
            'fallback': default_fallback(NEW_FONT_CHARS), 'tiles': [blank_tile() for _ in NEW_FONT_CHARS]}


def font_label(f, i):
    """What tile i of font f is, for the export's comments."""
    n = f['size'][0] * f['size'][1]
    return char_name(f['chars'][i // n]) + (' %d/%d' % (i % n + 1, n) if n > 1 else '')


# ================================================================ colors
def parse_hex(h):
    return [int(h[i:i + 2], 16) for i in (1, 3, 5)]


def to_hex(c):
    return '#' + ''.join('%02x' % v for v in c)


def rgb15(c):
    """An 8-bit RGB color as rc_color: red in bits 0..4, green 5..9, blue 10..14."""
    r, g, b = (int(v * 31 / 255 + 0.5) for v in c)
    return r | (g << 5) | (b << 10)


@functools.lru_cache(maxsize=None)
def shown(h):
    """The color the console shows for "#rrggbb", as "#rrggbb" (each channel cut to 5 bits)."""
    q = rgb15(parse_hex(h))
    return to_hex([(v << 3) | (v >> 2) for v in (q & 31, (q >> 5) & 31, (q >> 10) & 31)])


def cid(s):
    """C identifier part from a name: offPink -> OFF_PINK."""
    s = re.sub(r'([a-z0-9])([A-Z])', r'\1_\2', s)
    return re.sub(r'^_|_$', '', re.sub(r'[^A-Za-z0-9]+', '_', s)).upper()


TAKEN_CIDS = {cid(n) for n in SCHEMES} | {'DMG_SCHEMES', 'DMG_SCHEME_COUNT', 'SCENES',
                                                  'METATILES', 'METATILE_COUNT'}


# ================================================================ JSON layout
def has_obj(v):
    return isinstance(v, dict) or (isinstance(v, list) and any(has_obj(x) for x in v))


def fmt(v, ind=0):
    """The JSON layout: a container goes on one line when it holds no objects and fits
    in 160 columns, so a save rewrites only what changed."""
    c = dumps(v)
    if not isinstance(v, (list, dict)) or not v or (not has_obj(v) and ind + len(c) <= 160):
        return c
    pad, end = ' ' * (ind + 2), '\n' + ' ' * ind
    if isinstance(v, list):
        return '[\n' + ',\n'.join(pad + fmt(x, ind + 2) for x in v) + end + ']'
    return '{\n' + ',\n'.join(pad + dumps(k) + ': ' + fmt(x, ind + 2) for k, x in v.items()) + end + '}'


def dumps(v):
    """Compact JSON, UTF-8, with the characters that do not show (DEL, the C1 controls, no-break and soft
    hyphen) written as \\uNNNN, like the C0 controls already are."""
    return re.sub('[\x7f-\xa0\xad]', lambda m: '\\u%04x' % ord(m.group()),
                  json.dumps(v, separators=(',', ':'), ensure_ascii=False))


def write_text(path, text):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists() and path.read_text(encoding='utf-8') == text:
        return False
    tmp = path.with_name(path.name + '.tmp')
    tmp.write_text(text, encoding='utf-8', newline='\n')
    os.replace(tmp, path)
    return True


# ================================================================ paths
PROJECT_DIR = Path(__file__).resolve().parent.parent   # the game project: the folder above tools/
DEFAULT_ART = PROJECT_DIR / 'assets'                   # the art project when no folder is given


def default_export(root):
    """Where a project in root exports to when its art.json does not say: data/art beside root."""
    return Path(root).parent / 'data' / 'art'


def default_include(root):
    """Where a project in root writes art.h when its art.json does not say: inc beside root."""
    return Path(root).parent / 'inc'


def rel_path(path, start):
    """path relative to start, with / between parts (absolute when they are on different drives)."""
    try:
        return Path(os.path.relpath(Path(path).resolve(), Path(start).resolve())).as_posix()
    except ValueError:
        return Path(path).resolve().as_posix()


def source_name(root, out):
    """How the generated C names the project it came from: its path from the folder it shares with out."""
    root, out = Path(root).resolve(), Path(out).resolve()
    try:
        common = Path(os.path.commonpath([root, out]))
    except ValueError:
        return root.name
    return root.name if root == common else rel_path(root, common)


# ================================================================ the project
# kind: (Project list, folder (and art.json list), the key that names one). In this order: what a thing names
# (a preview palette, a tile set) comes before it.
THINGS = {'palette': ('palettes', 'palettes', 'name'), 'scheme': ('schemes', 'schemes', 'name'),
          'font': ('fonts', 'fonts', 'name'),
          'tileset': ('tilesets', 'tiles', 'name'), 'sprite': ('sprites', 'sprites', 'name'),
          'metatile': ('metatiles', 'metatiles', 'name'), 'scene': ('scenes', 'scenes', 'id')}
KIND_NAMES = {'palette': 'palette', 'scheme': 'scheme', 'font': 'font', 'tileset': 'tile set',
              'sprite': 'sprite', 'metatile': 'metatile', 'scene': 'scene'}


def prepare(kind, d):
    """A thing's JSON value d as the project keeps it in memory (tiles as bytearrays, defaults filled in)."""
    if kind == 'font':
        d['tiles'] = [tile_from_rows(t) for t in d['tiles']]
        d.setdefault('size', [1, 1])
        d.setdefault('chars', OLD_FONT_CHARS)
        d.setdefault('fallback', default_fallback(d['chars']))
    elif kind == 'tileset':
        d['tiles'] = [tile_from_rows(t) for t in d.get('tiles', [])]
        d.setdefault('desc', '')
    elif kind == 'scene':
        d['tiles'] = [tile_from_rows(t) for t in d['tiles']]
    return d


class Project:
    """All of assets/ in memory. Tiles are bytearrays of 64 pixels; map cells, metatile cells and sprite
    parts are lists, so the editor can change them in place."""

    def __init__(self, root):
        self.root = Path(root)
        self.files = set()
        self.load()

    @classmethod
    def create(cls, root, out=None, dmg=False):
        """Writes a blank art project to root (made if missing), which must not have one yet: the grayscale
        and off palettes and a blank font, no tile sets, sprites, metatiles or scenes. out is where it
        exports the C to (default: default_export); art.h goes to default_include. dmg makes it a DMG
        project, whose font is shown in the scheme a DMG game boots in. Returns it."""
        root = Path(root)
        if (root / 'art.json').exists():
            raise FileExistsError('%s already has an art project (art.json)' % root)
        p = cls.__new__(cls)
        p.root, p.files = root, set()
        p.settings = {'export': rel_path(out or default_export(root), root),
                      'include': rel_path(default_include(root), root)}
        if dmg:
            p.settings['dmg'] = True
        p.palettes = [{'name': 'grayscale', 'colors': list(GRAYS)}, {'name': 'off', 'colors': list(OFF)}]
        p.fonts = [blank_font('main', DMG_BOOT if dmg else 'grayscale')]
        p.schemes = []      # the three the editor holds are always there; these would be the project's own
        p.tilesets, p.sprites, p.metatiles, p.scenes = [], [], [], []
        p.save()
        return p

    def _read(self, rel):
        self.files.add(rel)
        with open(self.root / rel, encoding='utf-8') as f:
            return json.load(f)

    def load(self):
        self.files = set()
        idx = self._read('art.json')
        self.settings = {'export': idx.get('export') or rel_path(default_export(self.root), self.root),
                         'include': idx.get('include') or rel_path(default_include(self.root), self.root)}
        if idx.get('dmg'):
            self.settings['dmg'] = True
        for kind, (attr, folder, _) in THINGS.items():
            setattr(self, attr, [prepare(kind, self._read('%s/%s.json' % (folder, n))) for n in idx.get(folder, [])])

    # ---- saving
    def documents(self):
        """(relative path, JSON value) for every file of the project."""
        idx = {'palettes': [p['name'] for p in self.palettes]}
        if self.schemes:            # a project without its own schemes keeps the key out of art.json
            idx['schemes'] = [x['name'] for x in self.schemes]
        idx.update({'fonts': [f['name'] for f in self.fonts],
                    'tiles': [t['name'] for t in self.tilesets], 'sprites': [s['name'] for s in self.sprites],
                    'metatiles': [m['name'] for m in self.metatiles], 'scenes': [p['id'] for p in self.scenes],
                    'export': self.settings['export'], 'include': self.settings['include']})
        if self.dmg:
            idx['dmg'] = True       # a color project's art.json is left as it was
        yield 'art.json', idx
        for p in self.palettes:
            yield 'palettes/%s.json' % p['name'], p
        for x in self.schemes:
            yield 'schemes/%s.json' % x['name'], {'name': x['name'], 'bg': x['bg'],
                                                  'obp0': x['obp0'], 'obp1': x['obp1']}
        for f in self.fonts:
            d = {k: f[k] for k in ('name', 'preview', 'size', 'chars', 'fallback') if k in f}
            d.update((k, v) for k, v in f.items() if k not in d and k != 'tiles')
            d['tiles'] = [tile_rows(t) for t in f['tiles']]
            yield 'fonts/%s.json' % f['name'], d
        for t in self.tilesets:
            d = {k: t[k] for k in ('name', 'desc', 'preview') if k in t}
            d.update((k, v) for k, v in t.items() if k not in d and k != 'tiles')
            d['tiles'] = [tile_rows(x) for x in t['tiles']]
            yield 'tiles/%s.json' % t['name'], d
        for s in self.sprites:
            yield 'sprites/%s.json' % s['name'], s
        for m in self.metatiles:
            yield 'metatiles/%s.json' % m['name'], m
        for p in self.scenes:
            d = dict(p)
            d['tiles'] = [tile_rows(t) for t in p['tiles']]
            yield 'scenes/%s.json' % p['id'], d

    def save(self):
        """Writes every file whose text changed. A thing that was renamed or deleted has
        its old file removed (only files this project loaded or saved, nothing else in the folder)."""
        written, now = 0, set()
        for rel, v in self.documents():
            written += write_text(self.root / rel, fmt(v) + '\n')
            now.add(rel)
        lower = {rel.lower(): rel for rel in now}
        for old in sorted(self.files - now):
            f = self.root / old
            if not f.exists():
                continue
            new = lower.get(old.lower())
            if new and os.path.samefile(f, self.root / new):
                os.replace(f, self.root / new)  # renamed in case only, on a case-blind file system
            else:
                f.unlink()
                if f.parent != self.root and not any(f.parent.iterdir()):
                    f.parent.rmdir()        # a kind's folder that has nothing left
            written += 1
        self.files = now
        return written

    def export_dir(self):
        """Where the C goes: the folder art.json names, relative to the project."""
        return Path(os.path.normpath(self.root / self.settings['export']))

    def include_dir(self):
        """Where art.h goes: the folder art.json names, relative to the project."""
        return Path(os.path.normpath(self.root / self.settings['include']))

    # ---- lookups
    @property
    def dmg(self):
        """True when this is a DMG project: art for a DMG game, which the editor holds to one 256-tile
        slot per layer group, cells with no attributes and two sprite palettes, and shows in a DMG scheme."""
        return bool(self.settings.get('dmg'))

    def locked_schemes(self):
        """The three schemes the editor holds. Every DMG project has them, in front of its own, and no
        project can change or remove them, so they mean the same thing everywhere."""
        return [{'name': n, 'bg': list(r), 'obp0': list(r), 'obp1': list(r)} for n, r in SCHEMES.items()]

    def all_schemes(self):
        """Every scheme a DMG game could be shown in: the three the editor holds, then the project's own
        in its order, which is the order they are exported and numbered in."""
        return self.locked_schemes() + self.schemes

    def scheme(self, name):
        """The project's own scheme with this name, or None. The locked three are not in here."""
        return next((x for x in self.schemes if x['name'] == name), None)

    def palette(self, name):
        """The palette a preview names: one of the project's, a DMG scheme (its background ramp), or one
        of the project's schemes. The first palette when the name is none of those, so a preview that
        named a palette that is gone still shows something."""
        if name in SCHEMES:
            return {'name': name, 'colors': list(SCHEMES[name])}
        for p in self.palettes:
            if p['name'] == name:
                return p
        x = self.scheme(name)
        if x is not None:
            return {'name': name, 'colors': list(x['bg'])}
        if self.dmg:
            return {'name': DMG_BOOT, 'colors': list(SCHEMES[DMG_BOOT])}
        return self.palettes[0] if self.palettes else {'name': '?', 'colors': list(GRAYS)}

    def ramp(self, name, which=0):
        """The colors a preview resolves to: ramp 0 is what the background is shown in, 1 and 2 what
        sprite palettes 0 and 1 are. A palette is one ramp, so for one all three are the same."""
        x = self.scheme(name)
        if x is not None:
            return list(x[RAMPS[which if 0 <= which < len(RAMPS) else 0]])
        return list(self.palette(name)['colors'])

    def palette_names(self):
        """What a preview can name, in the order the editor offers them: a DMG project's art is shown
        in a scheme first, a color game's in the project's own palettes."""
        names = [p['name'] for p in self.palettes]
        schemes = list(SCHEMES) + [x['name'] for x in self.schemes]
        return schemes + names if self.dmg else names + schemes

    def tileset(self, name):
        """The tile set with this name, or None."""
        return next((t for t in self.tilesets if t['name'] == name), None)

    def tile_set_users(self, ts):
        """The sprites and metatiles drawn from tile set ts."""
        return [x for x in self.sprites + self.metatiles if x.get('tiles') == ts['name']]

    def set_tiles(self, x):
        """The tiles a sprite or metatile is drawn from ([] when its tile set is missing)."""
        ts = self.tileset(x.get('tiles'))
        return ts['tiles'] if ts else []

    def set_preview(self, x):
        """The palette a sprite or metatile is shown in: its tile set's."""
        ts = self.tileset(x.get('tiles'))
        return ts.get('preview', '') if ts else ''


# ================================================================ tile references
def tile_users(proj, owner, kind):
    """Every place a tile set's tiles are used, as (cell list, index of the tile number in it, label).
    owner/kind: (tile set, scene or font, 'tiles')."""
    out = []
    if any(owner is t for t in proj.tilesets):
        for x in proj.tile_set_users(owner):
            k = 2 if 'box' in x else 0     # a sprite part is [dx, dy, tile, attr], a metatile cell [tile, attr]
            for i, fr in enumerate(x['frames']):
                out += [(c, k, '%s[%d]' % (x['name'], i)) for c in fr]
    elif 'map' in owner:
        for y, row in enumerate(owner['map']):
            out += [(c, 0, 'row %d' % y) for c in row]
    return out


def tile_docs(proj, owner):
    """What a change to owner's tiles may change, for undo: owner, and for a tile set the sprites and
    metatiles drawn from it (their tile numbers move when tiles are deleted or merged)."""
    return [owner] + (proj.tile_set_users(owner) if any(owner is t for t in proj.tilesets) else [])


def tile_uses(proj, owner, kind, t):
    return [lab for cell, k, lab in tile_users(proj, owner, kind) if cell[k] == t]


def delete_tiles(proj, owner, kind, doomed):
    """Removes the given tile numbers (none may be in use) and renumbers every reference after them."""
    doomed = set(doomed)
    keep = [i for i in range(len(owner[kind])) if i not in doomed]
    new = {old: n for n, old in enumerate(keep)}
    for cell, k, _ in tile_users(proj, owner, kind):
        cell[k] = new[cell[k]]
    owner[kind][:] = [owner[kind][i] for i in keep]


def unused_tiles(proj, owner, kind):
    used = {cell[k] for cell, k, _ in tile_users(proj, owner, kind)}
    return [i for i in range(len(owner[kind])) if i not in used]


def find_copies(tiles):
    """{tile: (earlier tile, flips)} for every tile that is a copy or a mirror image of an earlier one:
    tile == the earlier tile drawn with those flips."""
    seen, out = {}, {}
    for i, t in enumerate(tiles):
        fx = flip_x(t)
        for v, f in ((t, 0), (fx, FLIP_X), (flip_y(t), FLIP_Y), (flip_y(fx), FLIP_X | FLIP_Y)):
            j = seen.get(bytes(v))
            if j is not None:
                out[i] = (j, f)
                break
        else:
            seen[bytes(t)] = i
    return out


def merge_copies(proj, owner, kind, copies):
    """Points everything that uses a copy (from find_copies) at the original, with the flips that make
    it look the same, and removes the copies."""
    for cell, k, _ in tile_users(proj, owner, kind):
        if cell[k] in copies:
            j, f = copies[cell[k]]
            cell[k], cell[k + 1] = j, cell[k + 1] ^ f
    delete_tiles(proj, owner, kind, list(copies))


# ================================================================ import
REQUIRED = {'palette': ('name', 'colors'), 'scheme': ('name',) + RAMPS, 'font': ('name', 'tiles'),
            'tileset': ('name', 'tiles'),
            'sprite': ('name', 'tiles', 'box', 'frames'), 'metatile': ('name', 'tiles', 'speed', 'frames'),
            'scene': ('id', 'tiles', 'map')}
FOLDER_KINDS = {folder: kind for kind, (_, folder, _) in THINGS.items()}


def unique_name(items, key, base):
    """base, or base_2, base_3, ... : the first that no item's key comes out as in C."""
    taken = {cid(x[key]) for x in items}
    name, k = base, 2
    while cid(name) in taken:
        name, k = '%s_%d' % (base, k), k + 1
    return name


def thing_kind(path, d):
    """What a thing's JSON file holds: its folder says (palettes/, fonts/, tiles/, ...), else its fields. None
    when neither does."""
    kind = FOLDER_KINDS.get(Path(path).parent.name)
    if kind:
        return kind
    for field, kind in (('colors', 'palette'), ('map', 'scene'), ('box', 'sprite'), ('frames', 'metatile'),
                        ('chars', 'font'), ('fallback', 'font'), ('size', 'font'), ('tiles', 'tileset')):
        if field in d:
            return kind
    return None


def read_thing(path):
    """(kind, the thing ready for a project) from a thing's JSON file. Raises ValueError saying what is wrong."""
    try:
        with open(path, encoding='utf-8') as f:
            d = json.load(f)
    except (OSError, ValueError) as ex:
        raise ValueError('could not be read: %s' % ex)
    if not isinstance(d, dict):
        raise ValueError('is not a JSON object')
    kind = thing_kind(path, d)
    if kind is None:
        raise ValueError('is not a palette, font, tile set, sprite, metatile or scene')
    missing = [k for k in REQUIRED[kind] if k not in d]
    if missing:
        raise ValueError('looks like a %s, but has no %s' % (KIND_NAMES[kind], ', '.join(missing)))
    key = THINGS[kind][2]
    if not isinstance(d[key], str) or not d[key]:
        raise ValueError('its %s is not a name' % key)
    try:
        return kind, prepare(kind, d)
    except (ValueError, TypeError, KeyError) as ex:
        raise ValueError('has broken tiles: %s' % ex)


def art_root(path):
    """The art project path belongs to: path itself, or the folder above or two above, whichever first has an
    art.json. None if none has."""
    p = Path(path).resolve()
    for d in (p, p.parent, p.parent.parent):
        if (d / 'art.json').is_file():
            return d
    return None


def plan_import(sources):
    """Reads what importing sources would add, without changing any project. A source is a thing's JSON file, an
    art project's folder (or its art.json), or a folder of things' JSON files (searched all the way down). A
    sprite or metatile from inside an art project brings its tile set, and a font, tile set or scene its
    preview palette. Returns (things, problems): things is [(kind, thing, group, where)], where group says
    which things name each other (an art project, or the folder the files came from)."""
    things, problems, seen, projects = [], [], set(), {}

    def project(root):
        if root not in projects:
            try:
                projects[root] = Project(root)
            except (OSError, ValueError, KeyError, TypeError) as ex:
                projects[root] = None
                problems.append('%s: the art project could not be read, so nothing it names comes along: %s' % (root, ex))
        return projects[root]

    def add(kind, d, group, where):
        k = (group, kind, cid(d[THINGS[kind][2]]))
        if k not in seen:
            seen.add(k)
            things.append((kind, d, group, where))

    for src in map(Path, sources):
        if src.is_file() and src.name == 'art.json':
            src = src.parent
        if src.is_dir() and (src / 'art.json').is_file():
            p = project(src.resolve())
            for kind, (attr, _, _) in THINGS.items() if p else ():
                for d in getattr(p, attr):
                    add(kind, copy.deepcopy(d), str(src.resolve()), src)
        elif src.is_dir():
            root = art_root(src)
            files = sorted(f for f in src.rglob('*.json') if f.name != 'art.json')
            if not files:
                problems.append('%s: no JSON files in it' % src)
            for f in files:
                try:
                    kind, d = read_thing(f)
                except ValueError as ex:
                    problems.append('%s: %s' % (f, ex))
                    continue
                add(kind, d, str(root or src.resolve()), f)
        elif src.is_file():
            try:
                kind, d = read_thing(src)
            except ValueError as ex:
                problems.append('%s: %s' % (src, ex))
                continue
            root = art_root(src.parent)
            add(kind, d, str(root or src.resolve().parent), src)
        else:
            problems.append('%s: no such file or folder' % src)
    # what they name, from the art project they came from (things grows as this goes, so names of names come too)
    for kind, d, group, where in things:
        if kind in ('sprite', 'metatile'):
            refs = [('tileset', d.get('tiles'))]
        else:   # the preview and the background slots each name a palette or a scheme
            names = [d.get('preview')] + (d['bg_palettes'] if isinstance(d.get('bg_palettes'), list) else [])
            refs = [(rk, n) for n in names for rk in ('palette', 'scheme')]
        for rkind, rname in refs:   # whichever of the two is there comes along
            if not isinstance(rname, str) or (group, rkind, cid(rname)) in seen:
                continue
            root = Path(group)
            p = project(root) if (root / 'art.json').is_file() else None
            found = next((x for x in getattr(p, THINGS[rkind][0]) if x[THINGS[rkind][2]] == rname), None) if p else None
            if found is not None:
                add(rkind, copy.deepcopy(found), group, root)
    if not things and not problems:
        problems.append('nothing to import')
    return things, problems


def merge_import(proj, things):
    """Adds things (from plan_import) to proj, after what it has. A thing whose name is taken (as it comes out
    in C) is renamed name_2, name_3, ..., unless it is the same as the thing there (or as one an earlier import
    named so), which is used instead. What
    the things name follows. Returns (added [(kind, name, name it had)], reused [(kind, name)], problems)."""
    added, reused, problems, names = [], [], [], {}
    for kind, (attr, _, key) in THINGS.items():     # what a thing names is merged before it
        items = getattr(proj, attr)
        for k, d, group, where in things:
            if k != kind:
                continue
            def renamed(n, rkinds):
                return next((names[(group, rk, n)] for rk in rkinds if (group, rk, n) in names), n)
            if kind in ('sprite', 'metatile'):
                if isinstance(d.get('tiles'), str):
                    d['tiles'] = renamed(d['tiles'], ('tileset',))
            else:
                if isinstance(d.get('preview'), str):
                    d['preview'] = renamed(d['preview'], ('palette', 'scheme'))
                if isinstance(d.get('bg_palettes'), list):
                    d['bg_palettes'] = [renamed(n, ('palette', 'scheme')) if isinstance(n, str) else n
                                        for n in d['bg_palettes']]
            old = d[key]
            # the same thing already here, by its name or a name an earlier import gave it (name_2, ...)
            same = re.compile(re.escape(cid(old)) + r'(_\d+)?')
            there = next((x for x in items if same.fullmatch(cid(x[key])) and dict(d, **{key: x[key]}) == x), None)
            if there is not None:
                names[(group, kind, old)] = there[key]
                reused.append((kind, there[key]))
                continue
            d[key] = unique_name(items, key, old)
            items.append(d)
            names[(group, kind, old)] = d[key]
            added.append((kind, d[key], old))
            if kind in ('sprite', 'metatile') and proj.tileset(d['tiles']) is None:
                problems.append('%s %s: its tile set %s is not in the project; import it too, or pick another' %
                                (KIND_NAMES[kind], d[key], d['tiles']))
    return added, reused, problems


def import_report(added, reused, problems):
    """What an import did, as lines."""
    out = ['Added %s %s%s' % (KIND_NAMES[k], n, ' (was %s: that name was taken)' % old if n != old else '')
           for k, n, old in added]
    out += ['Used the %s %s already here (the same as the one imported)' % (KIND_NAMES[k], n) for k, n in reused]
    return out + ['Problem: ' + p for p in problems]


# ================================================================ checks
def tile_limit(proj, what):
    """How many tiles a tile set ('set'), a font ('font') or a scene ('scene') may hold. A DMG game
    binds one 256-tile slot of a layer group where a color game binds two, so all three fit one slot."""
    if proj.dmg:
        return DMG_SLOT_TILES
    return {'set': max(MAX_SPRITE_TILES, MAX_BG_TILES), 'font': FONT_MAX_TILES, 'scene': MAX_SCENE_TILES}[what]


def rename_previews(proj, old, new):
    """Points everything that shows art in the palette or scheme old (a preview, or a background slot) at new."""
    for d in proj.fonts + proj.tilesets + proj.scenes:
        if d.get('preview') == old:
            d['preview'] = new
        if isinstance(d.get('bg_palettes'), list):
            d['bg_palettes'] = [new if n == old else n for n in d['bg_palettes']]


def pal_hi(proj, hi):
    """hi, or 1 in a DMG project, whose sprites have OBP0 and OBP1 and nothing more. 1, 3 and 7 hold all
    the bits below them, so this is the mask as well as the highest number."""
    return 1 if proj.dmg else hi


def check(proj):
    """Everything that would make the export wrong or not compile, as a list of messages."""
    bad = []
    err = bad.append

    def tiles_ok(where, tiles, limit):
        if len(tiles) > limit:
            err('%s: %d tiles, over the %d limit' % (where, len(tiles), limit))
        for i, t in enumerate(tiles):
            if len(t) != 64 or any(v > 3 for v in t):
                err('%s: tile %d is not 8x8 pixels of 0..3' % (where, i))

    def ref_ok(where, tile, attr, count, sprite=False):
        if not (isinstance(tile, int) and 0 <= tile < count):
            err('%s: tile %r is not in its tile set (0..%d)' % (where, tile, count - 1))
        if not (isinstance(attr, int) and 0 <= attr <= 255) or attr & (SLOT1 | 0x10):
            err('%s: attr %r: only the palette (0..7), 0x20 flip X, 0x40 flip Y and 0x80 are allowed' % (where, attr))
        elif proj.dmg and sprite and attr & ~DMG_SPRITE_ATTR:
            err('%s: attr %s: a DMG sprite keeps palette 0 or 1, 0x20 flip X, 0x40 flip Y and 0x80 behind'
                % (where, hx(attr)))
        elif proj.dmg and not sprite and attr:
            err('%s: attr %s: a DMG cell is the tile alone, with no palette, flip or priority' % (where, hx(attr)))

    def names_ok(where, names):
        seen = set()
        for n in names:
            if not isinstance(n, str) or not NAME_RE.match(n):
                err('%s: name %r must be letters, digits and _ and start with a letter' % (where, n))
            elif cid(n) in seen:
                err('%s: two names come out as %s in C' % (where, cid(n)))
            seen.add(cid(n))

    def colors_ok(where, what, cols):
        if not (isinstance(cols, list) and len(cols) == 4 and
                all(isinstance(c, str) and re.match(r'^#[0-9a-fA-F]{6}$', c) for c in cols)):
            err('%s: %s needs 4 colors written #rrggbb' % (where, what))

    names_ok('palettes', [p['name'] for p in proj.palettes])
    for p in proj.palettes:
        colors_ok('palette %s' % p['name'], 'colors', p.get('colors'))
    names_ok('schemes', [x['name'] for x in proj.schemes])
    for x in proj.schemes:
        w = 'scheme %s' % x['name']
        name = cid(x['name'])
        if name in TAKEN_CIDS or name.startswith(TAKEN_PREFIXES):
            err('%s: the export already uses ART_%s; pick another name' % (w, name))
        for r in RAMPS:
            colors_ok(w, r, x.get(r))
    if not proj.fonts:
        err('fonts: needs at least one font')
    names_ok('fonts', [f['name'] for f in proj.fonts])
    for f in proj.fonts:
        F, size, chars = 'font %s' % f['name'], f.get('size'), f.get('chars')
        if not (isinstance(size, list) and len(size) == 2 and
                all(isinstance(v, int) and 1 <= v <= FONT_MAX_SIZE for v in size)):
            err('%s: size must be [w, h] in tiles, each 1..%d' % (F, FONT_MAX_SIZE))
            continue
        if chars_problem(chars):
            err('%s: %s' % (F, chars_problem(chars)))
            continue
        if not (isinstance(f.get('fallback'), str) and len(f['fallback']) == 1 and f['fallback'] in chars):
            err('%s: the fallback must be one of its characters' % F)
        n = len(chars) * size[0] * size[1]
        if len(f['tiles']) != n:
            err('%s: %d characters of %dx%d tiles need %d tiles, it has %d' % (F, len(chars), size[0], size[1], n, len(f['tiles'])))
        tiles_ok(F, f['tiles'], tile_limit(proj, 'font'))
    names_ok('tile sets', [t['name'] for t in proj.tilesets])
    for t in proj.tilesets:
        w = 'tile set %s' % t['name']
        tiles_ok(w, t['tiles'], tile_limit(proj, 'set'))
        if not t['tiles']:
            err(w + ': has no tiles')

    def set_of(w, x):
        ts = proj.tileset(x.get('tiles'))
        if ts is None:
            err('%s: tile set %r does not exist' % (w, x.get('tiles')))
            return None
        return ts['tiles']

    names_ok('sprites', [s['name'] for s in proj.sprites])
    for s in proj.sprites:
        w = 'sprite %s' % s['name']
        tiles = set_of(w, s)
        if not 1 <= len(s['frames']) <= 255:
            err('%s: needs 1..255 frames' % w)
        bw, bh, bx, by = s['box']
        if not (0 <= bw <= 255 and 0 <= bh <= 255 and -128 <= bx <= 127 and -128 <= by <= 127):
            err('%s: box %r out of range (w, h 0..255; x, y -128..127)' % (w, s['box']))
        for i, fr in enumerate(s['frames']):
            if len(fr) > MAX_PARTS:
                err('%s[%d]: %d parts, over the %d hardware sprites' % (w, i, len(fr), MAX_PARTS))
            for p in fr:
                if not (-128 <= p[0] <= 127 and -128 <= p[1] <= 127):
                    err('%s[%d]: part offset %d,%d out of -128..127' % (w, i, p[0], p[1]))
                if tiles is not None:
                    ref_ok('%s[%d]' % (w, i), p[2], p[3], len(tiles), True)
    names_ok('metatiles', [m['name'] for m in proj.metatiles])
    if len(proj.metatiles) > MAX_METATILES:
        err('metatiles: %d of them, over the %d an ID byte can name' % (len(proj.metatiles), MAX_METATILES))
    for m in proj.metatiles:
        w = 'metatile %s' % m['name']
        tiles = set_of(w, m)
        if not 1 <= len(m['frames']) <= 255:
            err('%s: needs 1..255 frames' % w)
        if not 1 <= m['speed'] <= 255:
            err('%s: speed must be 1..255' % w)
        for i, fr in enumerate(m['frames']):
            if len(fr) != 4:
                err('%s[%d]: needs 4 cells' % (w, i))
            for c in fr:
                if tiles is not None:
                    ref_ok('%s[%d]' % (w, i), c[0], c[1], len(tiles))
    names_ok('scenes', [p['id'] for p in proj.scenes])
    for p in proj.scenes:
        w = 'scene ' + p['id']
        tiles_ok(w, p['tiles'], tile_limit(proj, 'scene'))
        if not p['tiles']:
            err(w + ': has no tiles')
        widths = {len(r) for r in p['map']}
        if len(widths) != 1 or not p['map'] or not 1 <= len(p['map'][0]) <= 32 or len(p['map']) > 32:
            err(w + ': map rows must all be the same width, up to 32x32')
        for y, row in enumerate(p['map']):
            for c in row:
                ref_ok('%s row %d' % (w, y), c[0], c[1], len(p['tiles']))
    return bad


# ================================================================ export C
def hx(v, n=2):
    return '0x' + ('%X' % v).rjust(n, '0')


def slotted(tile, attr):
    return (tile, attr) if tile < 256 else (tile - 256, attr | SLOT1)


def tiles_c(name, tiles, label=None, static=False):
    s = '%sconst uint8_t %s[%d] = {\n' % ('static ' if static else '', name, len(tiles) * 16)
    for i, t in enumerate(tiles):
        s += '    ' + ','.join(hx(b) for b in encode(t)) + ', /* %d%s */\n' % (i, ' ' + label(i) if label else '')
    return s + '};\n'


def entry_c(c):
    t, a = slotted(c[0], c[1])
    return '{%d,%s}' % (t, hx(a))


ART_H_PALETTES = ''' * PALETTES: ART_PAL_<NAME>
 *   ART_PAL_<NAME>[4]       background palette, 4 colors (shade 0 .. 3).
 *   ART_PAL_<NAME>_SPR[4*3] 4 sprite palettes. Sprite palette k holds the 4 colors minus color k,
 *                           in order. Load all 4 into sprite palettes 0..3 (or 4..7).
 *'''
ART_H_NO_PALETTES = ''' * PALETTES: none, in a DMG project. A DMG game names no color: it writes shade selectors
 *   and a color scheme turns them into colors, so rc_bg_palette(), rc_sprite_palette() and
 *   rc_palette_load() do nothing for it. The project's palettes are the editor's preview of the art.
 *
 * DMG SCHEMES (art_Scheme): ART_DMG_SCHEMES[ART_DMG_SCHEME_COUNT], the colors a shade stands for: a
 *   ramp of 4 for the background and one for each sprite palette, shade 0 first. ART_DMG_<NAME> is a
 *   scheme's place in the table. Push one with rc_dmg_bg_colors() and rc_dmg_sprite_colors(); which
 *   one a DMG game is shown in is the console's business, not the game's.
 *'''
ART_H_TOP = '''/* art.h - the game art as Roswell Color data.
 * %s from %s/. Do not edit: change %s/ and export again.
 *
 * Each kind of thing is one C file in the export folder (palettes.c or, in a DMG project, schemes.c;
 * fonts.c, tiles.c, sprites.c, metatiles.c, scenes.c; and art.c, the tables); this header declares
 * them all.
 *
%s
 * FONTS: ART_FONT_<NAME>_*. A glyph is _W x _H tiles, stored together row by row: glyph g is tiles
 *   g*W*H .. g*W*H + W*H - 1 of _TILES. _GLYPH[(unsigned char)c] is the glyph of character c, which is
 *   Latin-1 (write e-acute as "\\xe9"); a character the font lacks gives its fallback glyph.
 *   ART_FONT_TILES, ART_FONT_GLYPH, ART_FONT_W and the rest without a name are the first font.
 *
 * TILE SETS: ART_TILES_<NAME>[ART_TILES_<NAME>_COUNT * 16]
 *   const uint8_t data, 16 bytes per tile, ready for rc_bank_load(). Load a set into one bank. A set
 *   over 256 tiles: bind slot 0 to tiles 0..255 and slot 1 to tiles 256.., and the map entries and
 *   sprite parts that need slot 1 already carry RC_MAP_SLOT1 / RC_SPRITE_SLOT1. A set can be bound for
 *   sprites, for the background, or both.
 *
 * SPRITES (art_Sprite): ART_SPRITE_<NAME>, a metasprite drawn from one tile set (.Tiles). Each frame is
 *   a list of 8x8 hardware sprites (Parts). Dx/Dy is a part's offset from the sprite's draw origin.
 *   Attr holds the palette 0..3 (one of the 4 sprite palettes above) and the flip and slot bits; to use
 *   palettes 4..7 add 4. Earlier parts are on top.
 *
 * METATILES (art_Metatile): ART_MT_<NAME>, 16x16 background tiles drawn from one tile set (.Tiles).
 *   Cells holds 4 map entries per frame (top-left, top-right, bottom-left, bottom-right); Speed is
 *   frames per animation frame at 60 Hz.
 *   ID: ART_MTID_<NAME> is the metatile's place in the editor's list, from 0, and ART_METATILES[] is
 *   indexed by it (ART_METATILE_COUNT of them, at most 256, so an ID fits a byte). A level can keep
 *   its blocks as IDs and look them up: ART_METATILES[ART_MTID_WATER]. The editor numbers them by order,
 *   so moving or deleting one renumbers the ones after it: export again and rebuild when you do.
 *
 * SCENES (art_Scene): ART_SCENE_<ID>, a tile set and a map each. Load the tiles into a bank, bind it,
 *   rc_map_load() the map. ART_SCENES lists them all, in art.json order (ART_SCENE_COUNT of them).
 */
#ifndef ART_H
#define ART_H

#include <stdint.h>
#include "rc_dev.h"

typedef struct art_Part { int8_t Dx, Dy; uint8_t Tile, Attr; } art_Part;
typedef struct art_Frame { const art_Part *Parts; uint8_t Count; } art_Frame;
typedef struct art_Sprite {
    const art_Frame *Frames;
    uint8_t FrameCount;
    uint8_t w, h;           /* bounding box size in pixels */
    int8_t x, y;            /* bounding box top-left, from the draw origin */
    const uint8_t *Tiles;   /* its tile set: ART_TILES_<SET> */
    uint16_t TileCount;
} art_Sprite;
typedef struct art_Metatile {
    const rc_map_entry *Cells;
    uint8_t FrameCount;
    uint8_t Speed;
    const uint8_t *Tiles;   /* its tile set: ART_TILES_<SET> */
    uint16_t TileCount;
} art_Metatile;
typedef struct art_Scene {
    const char *Id;
    const uint8_t *Tiles;
    uint16_t TileCount;
    rc_map_data Map;
} art_Scene;
'''

# The export's files, in the export folder, and what each holds. A DMG project writes schemes.c where a color
# one writes palettes.c.
EXPORT_FILES = (('palettes.c', 'the palettes.'), ('schemes.c', 'the DMG color schemes: the colors a shade stands for.'),
                ('fonts.c', 'the fonts: glyph tiles, and a table from character to glyph.'),
                ('tiles.c', 'the tile sets.'), ('sprites.c', 'the sprites.'), ('metatiles.c', 'the metatiles.'),
                ('scenes.c', 'the scenes: tiles and a map each.'), ('art.c', 'the tables of the art.'))


def c_string(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def c_comment(s):
    return str(s).replace('*/', '* /').replace('/*', '/ *')


def proper(symbol):
    """The C name of something that is not exported constant data, from its UPPER_SNAKE_CASE symbol:
    the module prefix stays lowercase, the rest is ProperCase. ART_SCENE_OLD_MILL -> art_SceneOldMill."""
    head, *words = symbol.split('_')
    return head.lower() + '_' + ''.join(w.capitalize() for w in words)


def export_files(proj, src='assets'):
    """The C export: ({path in the export folder: text}, the text of art.h)."""
    H = [ART_H_TOP % (GENERATED, src, src, ART_H_NO_PALETTES if proj.dmg else ART_H_PALETTES)]
    parts = {}      # file -> what goes in it, one chunk for each thing

    def source(what, rel):
        """The comment that opens a thing's chunk: what it is, and the source file it came from."""
        return '/* %s (%s/%s) */\n' % (c_comment(what), src, rel)

    def put(name, chunk):
        parts.setdefault(name, []).append(chunk)

    H.append('/* ---- palettes ---- */')
    if proj.dmg:        # a DMG game writes shade selectors, and the console turns those into colors
        H.append("/* None: a DMG game names no color. Its project's palettes stay in the editor. */")
        H += ['', '/* ---- DMG schemes ---- */',
              'typedef struct art_Scheme {',
              '    const char *Name;',
              '    rc_color Bg[RC_DMG_SHADES];     /* the background\'s ramp, shade 0 first */',
              '    rc_color Obp0[RC_DMG_SHADES];   /* sprite palette 0\'s */',
              '    rc_color Obp1[RC_DMG_SHADES];   /* sprite palette 1\'s */',
              '} art_Scheme;',
              '#define ART_DMG_SCHEME_COUNT %d' % len(proj.all_schemes())]
        H += ['#define %-22s %d' % ('ART_' + cid(x['name']), i) for i, x in enumerate(proj.all_schemes())]
        H.append('extern const art_Scheme ART_DMG_SCHEMES[ART_DMG_SCHEME_COUNT];')
        c = '/* The first %d are the editor\'s own, which no project changes; the rest are the project\'s. */\n' \
            % len(SCHEMES)
        c += 'const art_Scheme ART_DMG_SCHEMES[ART_DMG_SCHEME_COUNT] = {\n'
        for x in proj.all_schemes():
            rows = ',\n'.join('        { %s }' % ', '.join(hx(rgb15(parse_hex(h)), 4) for h in x[r])
                              for r in RAMPS)
            c += '    {   "%s",%s/* %s */\n%s },\n' % (
                x['name'], ' ' * max(1, 24 - len(x['name'])), ' '.join(x['bg']), rows)
        put('schemes.c', c + '};\n')
    for p in [] if proj.dmg else proj.palettes:
        n, cols = 'ART_PAL_' + cid(p['name']), [rgb15(parse_hex(h)) for h in p['colors']]
        H += ['extern const rc_color %s[4];       /* %s */' % (n, ' '.join(h.lower() for h in p['colors'])),
              'extern const rc_color %s_SPR[4 * 3];' % n]
        c = source('Palette %s.' % p['name'], 'palettes/%s.json' % p['name'])
        c += 'const rc_color %s[4] = { %s };\n' % (n, ', '.join(hx(v, 4) for v in cols))
        c += 'const rc_color %s_SPR[4 * 3] = {\n' % n + '\n'.join(
            '    %s, /* %d: shades %s */' % (', '.join(hx(cols[i], 4) for i in s), k, ','.join(map(str, s)))
            for k, s in enumerate(SUBSETS)) + '\n};\n'
        put('palettes.c', c)

    H += ['', '/* ---- fonts ---- */']
    for f in proj.fonts:
        P, (w, h), chars = 'ART_FONT_' + cid(f['name']), f['size'], f['chars']
        H += ['#define %s_W %d' % (P, w), '#define %s_H %d' % (P, h),
              '#define %s_GLYPH_COUNT %d' % (P, len(chars)), '#define %s_TILE_COUNT %d' % (P, len(f['tiles'])),
              'extern const uint8_t %s_TILES[%s_TILE_COUNT * 16];' % (P, P),
              'extern const uint8_t %s_GLYPH[256]; /* missing characters: %s */' % (P, c_comment(char_name(f['fallback'])))]
        c = source('Font %s: glyph tiles, and a table from character to glyph.' % f['name'], 'fonts/%s.json' % f['name'])
        c += tiles_c(P + '_TILES', f['tiles'], lambda i, f=f: font_label(f, i))
        c += 'const uint8_t %s_GLYPH[256] = {\n' % P + '\n'.join(
            '    ' + ','.join('%d' % glyph_of(f, chr(b)) for b in range(r, r + 16)) + ', /* %s */' % hx(r)
            for r in range(0, 256, 16)) + '\n};\n'
        put('fonts.c', c)
    if proj.fonts:
        P = 'ART_FONT_' + cid(proj.fonts[0]['name'])
        H.append('/* the first font */')
        H += ['#define ART_FONT_%s %s_%s' % (k, P, k) for k in ('W', 'H', 'GLYPH_COUNT', 'TILE_COUNT', 'TILES', 'GLYPH')]

    H += ['', '/* ---- tile sets ---- */']
    for t in proj.tilesets:
        P, nt = 'ART_TILES_' + cid(t['name']), len(t['tiles'])
        desc = t.get('desc') or 'Tile set %s.' % t['name']
        H += ['#define %s_COUNT %d%s' % (P, nt, '   /* %s */' % c_comment(t['desc']) if t.get('desc') else ''),
              'extern const uint8_t %s[%s_COUNT * 16];' % (P, P)]
        put('tiles.c', source(desc, 'tiles/%s.json' % t['name']) + tiles_c(P, t['tiles']))

    H += ['', '/* ---- sprites ---- */']
    for s in proj.sprites:
        n, ts = 'ART_SPRITE_' + cid(s['name']), 'ART_TILES_' + cid(s['tiles'])
        l = proper(n)
        c = source('Sprite %s%s, drawn from tile set %s.' % (s['name'], ' (%s)' % s['label'] if s.get('label') else '', s['tiles']),
                   'sprites/%s.json' % s['name'])
        for i, fr in enumerate(s['frames']):
            if fr:
                c += 'static const art_Part %sParts%d[%d] = { %s };\n' % (l, i, len(fr), ', '.join(
                    '{%d,%d,%d,%s}' % ((p[0], p[1]) + (slotted(p[2], p[3])[0], hx(slotted(p[2], p[3])[1]))) for p in fr))
        c += 'static const art_Frame %sFrames[%d] = { %s };\n' % (l, len(s['frames']), ', '.join(
            '{ %sParts%d, %d }' % (l, i, len(fr)) if fr else '{ 0, 0 }' for i, fr in enumerate(s['frames'])))
        bw, bh, bx, by = s['box']
        c += 'const art_Sprite %s = { %sFrames, %d, %d, %d, %d, %d, %s, %s_COUNT };\n' % (
            n, l, len(s['frames']), bw, bh, bx, by, ts, ts)
        put('sprites.c', c)
        splits = sum(len(fr) - len({(p[0], p[1]) for p in fr}) for fr in s['frames'])
        nfr = len(s['frames'])
        H.append('extern const art_Sprite %s; /* %dx%d, %d frame%s, tiles %s%s%s */' % (
            n, bw, bh, nfr, 's' if nfr > 1 else '', s['tiles'], ', ' + c_comment(s['label']) if s.get('label') else '',
            ', %d split cell%s' % (splits, 's' if splits > 1 else '') if splits else ''))

    H += ['', '/* ---- metatiles ---- */', '#define ART_METATILE_COUNT %d' % len(proj.metatiles)]
    for i, m in enumerate(proj.metatiles):
        H.append('#define %-28s %d' % ('ART_MTID_' + cid(m['name']), i))
    for m in proj.metatiles:
        n, ts = 'ART_MT_' + cid(m['name']), 'ART_TILES_' + cid(m['tiles'])
        l = proper(n) + 'Cells'
        c = source('Metatile %s, drawn from tile set %s.' % (m['name'], m['tiles']), 'metatiles/%s.json' % m['name'])
        c += 'static const rc_map_entry %s[%d] = { %s };\n' % (l, len(m['frames']) * 4, ',  '.join(
            ','.join(entry_c(e) for e in fr) for fr in m['frames']))
        c += 'const art_Metatile %s = { %s, %d, %d, %s, %s_COUNT };\n' % (n, l, len(m['frames']), m['speed'], ts, ts)
        put('metatiles.c', c)
        nfr = len(m['frames'])
        H.append('extern const art_Metatile %s; /* tiles %s%s */' % (n, m['tiles'], ', %d frames' % nfr if nfr > 1 else ''))
    if proj.metatiles:
        H.append('extern const art_Metatile *const ART_METATILES[ART_METATILE_COUNT]; '
                 '/* by ID: ART_METATILES[ART_MTID_WATER] */')
    else:
        H.append('extern const art_Metatile *const ART_METATILES[1]; /* no metatiles yet: ART_METATILE_COUNT is 0 */')

    H += ['', '/* ---- scenes ---- */', '#define ART_SCENE_COUNT %d' % len(proj.scenes)]
    for p in proj.scenes:
        n = 'ART_SCENE_' + cid(p['id'])
        l, mh, mw = proper(n), len(p['map']), len(p['map'][0])
        what = c_comment('%s, %s' % (p['name'], p['when']) if p.get('when') else p['name'])
        c = source('Scene %s: %s.' % (p['id'], what), 'scenes/%s.json' % p['id'])
        c += tiles_c(l + 'Tiles', p['tiles'], static=True)
        c += 'static const rc_map_entry %sMap[%d * %d] = {\n' % (l, mw, mh) + ',\n'.join(
            '    ' + ','.join(entry_c(e) for e in row) for row in p['map']) + '\n};\n'
        c += 'const art_Scene %s = { %s, %sTiles, %d, { %sMap, %d, %d } };\n' % (n, c_string(p['id']), l, len(p['tiles']), l, mw, mh)
        put('scenes.c', c)
        H.append('extern const art_Scene %s; /* %s: %d tiles */' % (n, what, len(p['tiles'])))
    c = ''
    if proj.metatiles:
        c += 'const art_Metatile *const ART_METATILES[ART_METATILE_COUNT] = {\n' + ',\n'.join(
            '    &ART_MT_%s /* %d */' % (cid(m['name']), i) for i, m in enumerate(proj.metatiles)) + '\n};\n\n'
    else:   # C has no empty arrays
        c += 'const art_Metatile *const ART_METATILES[1] = { 0 };\n\n'
    if proj.scenes:
        c += 'const art_Scene *const ART_SCENES[ART_SCENE_COUNT] = {\n' + ',\n'.join(
            '    &ART_SCENE_' + cid(p['id']) for p in proj.scenes) + '\n};\n'
        H.append('extern const art_Scene *const ART_SCENES[ART_SCENE_COUNT]; /* in art.json order */')
    else:   # C has no empty arrays
        c += 'const art_Scene *const ART_SCENES[1] = { 0 };\n'
        H.append('extern const art_Scene *const ART_SCENES[1]; /* no scenes yet: ART_SCENE_COUNT is 0 */')
    put('art.c', c.rstrip('\n') + '\n')
    files = {}
    for name, what in EXPORT_FILES:
        if name == ('palettes.c' if proj.dmg else 'schemes.c'):
            continue        # a DMG project has schemes and no palettes, a color project the other way round
        chunks = parts.get(name) or ['/* none yet */\n']
        files[name] = ('/* %s - %s\n * %s from %s/. Do not edit: change it and export again. */\n'
                       '#include "art.h"\n\n' % (name, what, GENERATED, src)) + '\n'.join(chunks)
    H += ['', '#endif /* ART_H */', '']
    return files, '\n'.join(H)


def generated(f):
    """Whether the file f was written by an export (this tool's, or an earlier version's)."""
    top = f.read_text(encoding='utf-8', errors='replace')[:400]
    return any(m in top for m in (GENERATED,) + OLD_GENERATED)


def export(proj, out=None, inc=None):
    """Checks the project, then writes the C files to out and art.h to inc (defaults: the project's
    folders). Returns (problems, files written, stale files removed); with problems nothing is written."""
    bad = check(proj)
    if bad:
        return bad, [], []
    out = Path(out) if out else proj.export_dir()
    inc = Path(inc) if inc else proj.include_dir()
    files, header = export_files(proj, source_name(proj.root, out))
    written = [f for f, text in files.items() if write_text(out / f, text)]
    if write_text(inc / 'art.h', header):
        written.append(rel_path(inc / 'art.h', out))
    removed, keep = [], (inc / 'art.h').resolve()
    # a file an earlier export wrote and this one does not (palettes.c in a project that turned DMG, or the
    # other way round) is removed
    for f in sorted(out.glob('*.[ch]')) if out.is_dir() else []:
        if f.name not in files and f.resolve() != keep and generated(f):
            f.unlink()
            removed.append(f.name)
    return [], written, removed


CHK = ('#a9a9a9', '#cfcfcf')    # transparent pixels
EMPTY = '#3a3a40'               # around and between the art
MISSING = '#ff00ff'             # a tile number that has no tile
GRID = '#6a6a78'
SEL = '#4da3ff'
USE = '#ffc42e'
BOX = '#ffe066'
ORIGIN = '#ff5a5a'
DIM = '#6a6a74'
TEXT_INPUTS = {'Entry', 'TEntry', 'Spinbox', 'TSpinbox', 'TCombobox', 'Listbox', 'Text', 'Treeview'}

KEYS = """Everywhere
  Ctrl+S  save                  Ctrl+E  export C (to the folder File > Export folder sets)
  Ctrl+Z  undo                  Ctrl+Y  redo
  0 1 2 3  pick the left-click color
  The New menu makes a palette, font, tile set, sprite, metatile, tile or scene; Save writes it.

Getting around
  the list on the left  up / down walk it, right / left fold a group open and shut, Delete removes
                        the font, tile set, sprite, metatile or scene it highlights (click it first,
                        so that the keys go to the list)
  the Palettes list     up / down walk it, Home / End jump to its ends, Delete removes the palette
  anywhere else         up / down and Page Up / Page Down scroll the open list, Home / End jump to
                        its ends, where the arrow keys are not already used for something

Pixel editor (the big 8x8 tile)
  left click / drag    paint the left color (marked L)
  right click / drag   paint the right color (marked R)
  click a color swatch with the left or right button to choose it

Fonts
  click a glyph to paint it in the big editor (all of its tiles at once)
  Characters: the font's characters, a glyph each, in order; \\xNN types one you cannot type.
              Editing it keeps each glyph with its character; new ones start blank.
  Glyph size: w x h tiles a glyph; changing it keeps each glyph's top-left pixels

Scenes and metatiles
  Place tiles mode:  left click / drag puts the brush (the selected tile, with its flips and
                     palette) in a cell; right click picks a cell up into the brush
  Paint pixels mode: paint straight onto the scene, into the cell's tile (every cell using
                     that tile changes; "Give the cell its own tile" first to change one cell)
  X / Y  flip the brush    T / P  Place tiles / Paint pixels mode

Sprites
  click a part to select it, drag to move it
  arrow keys nudge the selected part (Shift: 8 pixels)   X / Y flip it   Delete removes it
  "Add" puts the tile selected in the tile sheet in as a new part, on top"""


# ================================================================ drawing
def pal_cols(proj, name, which=0):
    """The colors a preview shows art in: ramp 0 for the background, 1 and 2 for the sprite palettes
    (the same ramp three times, unless the preview names a scheme of the project's own)."""
    return [shown(h) for h in proj.ramp(name, which)]


def spr_cols(base, k):
    """Colors of a sprite tile's values 0..3 in sprite palette k: 0 is transparent (None)."""
    return [None] + [base[s] for s in SUBSETS[k & 3]]


def sprite_palettes(proj, name):
    """The colors a sprite part shows, by its palette number. A DMG game has two, OBP0 and OBP1, each
    with a ramp of its own and both starting at shades 1, 2, 3 - what they hold after that is the game's to
    set while it runs, so the editor shows the ramp as it starts. A color game has the four subsets of one
    palette, each dropping the shade it is numbered for."""
    if proj.dmg:
        return [spr_cols(pal_cols(proj, name, 1 + k), 0) for k in range(2)]
    base = pal_cols(proj, name)
    return [spr_cols(base, k) for k in range(4)]


def contrast(c):
    r, g, b = (int(c[i:i + 2], 16) for i in (1, 3, 5))
    return '#000000' if r * 299 + g * 587 + b * 114 > 140000 else '#ffffff'


def bg_slots(doc):
    """What each of the 8 background palette slots of a scene or tile set shows, as stored: a palette or
    scheme name, or '' for the document's preview. Always 8 entries, whatever the file holds."""
    given = doc.get('bg_palettes')
    given = given if isinstance(given, list) else []
    return [given[k] if k < len(given) and isinstance(given[k], str) else '' for k in range(BG_SLOTS)]


def bg_ramps(proj, doc):
    """The 4 colors for each of the 8 background palette numbers, as the editor shows a cell: slot n is
    the palette doc['bg_palettes'][n] names, or the preview when it names none. The game binds what each
    slot really holds with rc_bg_palette(), so this is the author's note of it. A DMG cell has no palette."""
    prev = doc.get('preview', '')
    if proj.dmg:
        return [pal_cols(proj, prev)] * BG_SLOTS
    return [pal_cols(proj, n or prev) for n in bg_slots(doc)]


def cell_cols(cols, attr):
    """The ramp a cell with this attr is shown in. cols is one ramp (4 colors, which every cell shares) or
    the 8 background ramps from bg_ramps(), of which the cell's palette bits pick one."""
    return cols[attr & 7] if cols and isinstance(cols[0], list) else cols


def tile_px(tile, attr, cols):
    out = []
    for y in range(8):
        for x in range(8):
            c = cols[tpx(tile, attr, x, y)]
            out.append(CHK[(x + y) & 1] if c is None else c)
    return out


def cell_px(c, tiles, cols):
    if c[0] == -1:     # no cell: the edge of a gallery sheet
        return [EMPTY] * 64
    return tile_px(tiles[c[0]], c[1], cell_cols(cols, c[1])) if 0 <= c[0] < len(tiles) else [MISSING] * 64


def render_map(rows, tiles, cols):
    h = len(rows)
    w = len(rows[0]) if h else 0
    W = w * 8
    px = [EMPTY] * (W * h * 8)
    for cy, row in enumerate(rows):
        for cx, c in enumerate(row):
            cp = cell_px(c, tiles, cols)
            for y in range(8):
                o = (cy * 8 + y) * W + cx * 8
                px[o:o + 8] = cp[y * 8:y * 8 + 8]
    return W, h * 8, px


def sprite_bounds(s, frames=None):
    """(x0, y0, x1, y1) around the box and every part, from the draw origin."""
    bw, bh, bx, by = s['box']
    x0, y0, x1, y1 = bx, by, bx + bw, by + bh
    for fr in (s['frames'] if frames is None else frames):
        for p in fr:
            x0, y0, x1, y1 = min(x0, p[0]), min(y0, p[1]), max(x1, p[0] + 8), max(y1, p[1] + 8)
    return x0, y0, max(x1, x0 + 8), max(y1, y0 + 8)


def render_sprite(frame, tiles, pals, x0, y0, w, h):
    """pals: the colors for each sprite palette number, from sprite_palettes()."""
    px = [CHK[(((x0 + x) >> 2) + ((y0 + y) >> 2)) & 1] for y in range(h) for x in range(w)]
    for p in reversed(frame):  # earlier parts are on top
        if not 0 <= p[2] < len(tiles):
            continue
        cols, tile, ox, oy = pals[p[3] & (len(pals) - 1)], tiles[p[2]], p[0] - x0, p[1] - y0
        for y in range(8):
            if 0 <= oy + y < h:
                for x in range(8):
                    if 0 <= ox + x < w:
                        c = cols[tpx(tile, p[3], x, y)]
                        if c is not None:
                            px[(oy + y) * w + ox + x] = c
    return px


def line(a, b):
    """The points from a to b, for strokes that move faster than the mouse reports."""
    (x0, y0), (x1, y1) = a, b
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x1 > x0 else -1), (1 if y1 > y0 else -1)
    err, out = dx + dy, []
    while True:
        out.append((x0, y0))
        if (x0, y0) == (x1, y1):
            return out
        e2 = 2 * err
        if e2 >= dy:
            err += dy
            x0 += sx
        if e2 <= dx:
            err += dx
            y0 += sy


class ZImage:
    """A PhotoImage of w x h art pixels shown z times bigger, which can be updated a block at a time."""

    def __init__(self, w, h, z, px):
        self.w, self.h, self.z = w, h, z
        small = tk.PhotoImage(width=max(w, 1), height=max(h, 1))
        if w and h:
            small.put(' '.join('{%s}' % ' '.join(px[y * w:(y + 1) * w]) for y in range(h)))
        self.img = small.zoom(z) if z > 1 else small

    def put(self, x, y, w, h, px):
        z, rows = self.z, []
        for j in range(h):
            row = '{%s}' % ' '.join(c for c in px[j * w:(j + 1) * w] for _ in range(z))
            rows += [row] * z
        self.img.put(' '.join(rows), to=(x * z, y * z))


# ================================================================ small widgets
def get_int(var, lo, hi, default):
    try:
        v = int(str(var.get()).strip())
    except (ValueError, tk.TclError):
        return default
    return max(lo, min(hi, v))


def spin(master, var, lo, hi, on_change, width=4):
    s = ttk.Spinbox(master, from_=lo, to=hi, textvariable=var, width=width, command=on_change)
    s.bind('<Return>', lambda e: on_change())
    s.bind('<FocusOut>', lambda e: on_change())
    return s


def scrolled(master, bg=EMPTY):
    """A frame holding a canvas that scrolls up and down, and the canvas. The canvas is marked
    scrolls, which is what the arrow keys scroll when the open editor does not use them itself."""
    f = ttk.Frame(master)
    cv = tk.Canvas(f, highlightthickness=0, bg=bg)
    cv.scrolls = True
    vs = ttk.Scrollbar(f, orient='vertical', command=cv.yview)
    cv.configure(yscrollcommand=vs.set)
    cv.grid(row=0, column=0, sticky='nsew')
    vs.grid(row=0, column=1, sticky='ns')
    f.rowconfigure(0, weight=1)
    f.columnconfigure(0, weight=1)

    def wheel(e):
        d = -1 if (e.num == 4 or getattr(e, 'delta', 0) > 0) else 1
        cv.yview_scroll(d * 2, 'units')
    for ev in ('<MouseWheel>', '<Button-4>', '<Button-5>'):
        cv.bind(ev, wheel)
    return f, cv


class Field(ttk.Entry):
    """An entry that applies its text on Return or when it loses focus. apply(text) returns an error
    message, or None when the change was made."""

    def __init__(self, master, value, apply, width=16):
        self.var = tk.StringVar(value=value)
        super().__init__(master, textvariable=self.var, width=width)
        self.value, self.apply = value, apply
        self.bind('<Return>', self.commit)
        self.bind('<FocusOut>', self.commit)
        self.bind('<Escape>', lambda e: self.var.set(self.value))

    def set_value(self, v):
        self.value = v
        self.var.set(v)

    def commit(self, e=None):
        v = self.var.get()
        if v == self.value:
            return
        err = self.apply(v)
        if err:
            self.var.set(self.value)
            messagebox.showerror('Not changed', err)
        else:
            self.value = self.var.get()


# ================================================================ undo
class History:
    """Undo by snapshots. Before a change, checkpoint() copies the documents it touches (a font, a tile
    set, a sprite, a metatile, a scene, the palettes, or a list of them); undo puts the copies back in place."""
    LIMIT = 400

    def __init__(self, app):
        self.app, self.undo, self.redo, self.last = app, [], [], 0.0

    def _snap(self, objs):
        proj = self.app.proj
        shallow = (proj.scenes, proj.tilesets, proj.sprites, proj.metatiles, proj.fonts)
        return [(o, list(o) if any(o is s for s in shallow) else copy.deepcopy(o)) for o in objs]

    def checkpoint(self, *objs, merge=None):
        """merge: a key; checkpoints with the same key less than 1.5 s apart are one undo step."""
        now = time.monotonic()
        if merge is not None and self.undo and self.undo[-1][0] == merge and now - self.last < 1.5:
            self.last = now
            self.app.changed()
            return
        self.undo.append((merge, self._snap(objs)))
        del self.undo[:-self.LIMIT]
        self.redo.clear()
        self.last = now
        self.app.changed()

    def step(self, src, dst):
        if not src:
            return False
        _, snaps = src.pop()
        dst.append((None, self._snap([o for o, _ in snaps])))
        for o, c in snaps:
            if isinstance(o, dict):
                o.clear()
                o.update(c)
            else:
                o[:] = c
        self.last = 0.0
        return True

    def clear(self):
        self.undo.clear()
        self.redo.clear()


# ================================================================ tiles: sheet, pixel editor, panel
class TileSheet(ttk.Frame):
    """A tile set as a scrolling grid; click selects a tile."""

    def __init__(self, master, app, cols, zoom, rows, on_select):
        super().__init__(master)
        self.app, self.cols, self.z, self.on_select = app, cols, app.z(zoom), on_select
        f, self.cv = scrolled(self)
        f.pack(fill='both', expand=True)
        self.cv.configure(width=cols * 8 * self.z, height=rows * 8 * self.z)
        self.owner, self.kind, self.cols4, self.sel, self.zi = None, None, [EMPTY] * 4, -1, None
        self.cv.bind('<Button-1>', self.click)

    def tiles(self):
        return self.owner[self.kind] if self.owner is not None else []

    def set(self, owner, kind, cols4):
        self.owner, self.kind, self.cols4 = owner, kind, cols4
        self.redraw()

    def redraw(self):
        ts, c, z = self.tiles(), self.cols, self.z
        rows = max(1, -(-len(ts) // c))
        W, H = c * 8, rows * 8
        px = [EMPTY] * (W * H)
        for i, t in enumerate(ts):
            ox, oy, tp = (i % c) * 8, (i // c) * 8, tile_px(t, 0, self.cols4)
            for y in range(8):
                o = (oy + y) * W + ox
                px[o:o + 8] = tp[y * 8:y * 8 + 8]
        self.zi = ZImage(W, H, z, px)
        cv = self.cv
        cv.delete('all')
        cv.create_image(0, 0, anchor='nw', image=self.zi.img)
        for k in range(1, c):
            cv.create_line(k * 8 * z, 0, k * 8 * z, H * z, fill=EMPTY)
        for k in range(1, rows):
            cv.create_line(0, k * 8 * z, W * z, k * 8 * z, fill=EMPTY)
        cv.configure(scrollregion=(0, 0, W * z, H * z))
        self.draw_sel()

    def draw_sel(self):
        self.cv.delete('sel')
        if 0 <= self.sel < len(self.tiles()):
            z8 = 8 * self.z
            x, y = (self.sel % self.cols) * z8, (self.sel // self.cols) * z8
            self.cv.create_rectangle(x, y, x + z8, y + z8, outline=SEL, width=max(2, self.app.z(2)), tags='sel')

    def update_tile(self, i):
        ts = self.tiles()
        if self.zi and 0 <= i < len(ts):
            self.zi.put((i % self.cols) * 8, (i // self.cols) * 8, 8, 8, tile_px(ts[i], 0, self.cols4))

    def select(self, i, notify=True):
        n = len(self.tiles())
        self.sel = max(0, min(i, n - 1)) if n else -1
        self.draw_sel()
        self.see()
        if notify and self.on_select:
            self.on_select(self.sel)

    def see(self):
        if self.sel < 0:
            return
        z8 = 8 * self.z
        y, total = (self.sel // self.cols) * z8, max(1, -(-len(self.tiles()) // self.cols)) * z8
        top, h = self.cv.canvasy(0), self.cv.winfo_height()
        if h > 1 and (y < top or y + z8 > top + h):
            self.cv.yview_moveto(max(0.0, (y - h / 2 + z8 / 2) / total))

    def click(self, e):
        self.cv.focus_set()
        z8 = 8 * self.z
        x, y = int(self.cv.canvasx(e.x)) // z8, int(self.cv.canvasy(e.y)) // z8
        i = y * self.cols + x
        if 0 <= x < self.cols and 0 <= i < len(self.tiles()):
            self.select(i)


class PixelEditor(ttk.Frame):
    """Paints one tile of a tile set, big."""

    def __init__(self, master, app, on_change):
        super().__init__(master)
        self.app, self.on_change = app, on_change
        self.owner = self.kind = None
        self.index, self.cols, self.pending = -1, [EMPTY] * 4, False
        z = self.z = app.z(20)
        self.cv = tk.Canvas(self, width=8 * z, height=8 * z, highlightthickness=0, bg=EMPTY, cursor='pencil')
        self.cv.grid(row=0, column=0, sticky='nw')
        side = ttk.Frame(self)
        side.grid(row=0, column=1, sticky='nw', padx=(app.z(8), 0))
        self.sw = []
        for i in range(4):
            c = tk.Canvas(side, width=app.z(56), height=app.z(26), highlightthickness=0, cursor='hand2')
            c.grid(row=i, column=0, pady=1)
            c.bind('<Button-1>', lambda e, i=i: self.choose(0, i))
            c.bind('<Button-3>', lambda e, i=i: self.choose(1, i))
            self.sw.append(c)
        self.tool = tk.StringVar(value='pencil')
        ttk.Radiobutton(side, text='Pencil', variable=self.tool, value='pencil').grid(row=4, column=0, sticky='w', pady=(app.z(8), 0))
        ttk.Radiobutton(side, text='Fill', variable=self.tool, value='fill').grid(row=5, column=0, sticky='w')
        ops = ttk.Frame(self)
        ops.grid(row=1, column=0, columnspan=2, sticky='w', pady=(app.z(4), 0))
        acts = (('Flip ↔', lambda: self.transform(lambda p: grid_flip_x(p, *self.size()))),
                ('Flip ↕', lambda: self.transform(lambda p: grid_flip_y(p, *self.size()))),
                ('Rotate ↻', self.rotate), ('Clear', lambda: self.transform(lambda p: bytearray(len(p)))),
                ('Copy', self.copy), ('Paste', self.paste))
        for k, (txt, fn) in enumerate(acts):
            ttk.Button(ops, text=txt, width=8, command=fn).grid(row=k // 3, column=k % 3, padx=1, pady=1)
        for b, n in ((0, 1), (1, 3)):
            self.cv.bind('<ButtonPress-%d>' % n, lambda e, b=b: self.press(e, b))
            self.cv.bind('<B%d-Motion>' % n, lambda e, b=b: self.stroke(e, b))

    def set(self, owner, kind, index, cols):
        self.owner, self.kind, self.index, self.cols = owner, kind, index, cols
        self.redraw()

    # ---- what is painted: a tile here; GlyphPixels paints a font's glyph
    def size(self):
        return 8, 8

    def pixels(self):
        """The pixels, size() row by row (here the tile itself), or None."""
        if self.owner is None:
            return None
        ts = self.owner[self.kind]
        return ts[self.index] if 0 <= self.index < len(ts) else None

    def store(self, px):
        t = self.pixels()
        if t is not px:
            t[:] = px

    def redraw(self):
        cv, z, p = self.cv, self.z, self.pixels()
        w, h = self.size()
        cv.delete('all')
        cv.configure(width=w * z, height=h * z)
        if p is not None:
            for y in range(h):
                for x in range(w):
                    c = self.cols[p[y * w + x]]
                    cv.create_rectangle(x * z, y * z, (x + 1) * z, (y + 1) * z, outline='',
                                        fill=CHK[(x + y) & 1] if c is None else c)
            for k in range(1, w):
                cv.create_line(k * z, 0, k * z, h * z, fill=GRID, width=1 if k & 7 else 3)
            for k in range(1, h):
                cv.create_line(0, k * z, w * z, k * z, fill=GRID, width=1 if k & 7 else 3)
        self.draw_swatches()

    def draw_swatches(self):
        pen = self.app.pen
        for i, cv in enumerate(self.sw):
            cv.delete('all')
            w, h, col = int(cv['width']), int(cv['height']), self.cols[i]
            if col is None:
                q = max(4, h // 3)
                for y in range(0, h, q):
                    for x in range(0, w, q):
                        cv.create_rectangle(x, y, x + q, y + q, outline='', fill=CHK[(x // q + y // q) & 1])
                fg, name = '#000000', '%d clear' % i
            else:
                cv.create_rectangle(0, 0, w, h, outline='', fill=col)
                fg, name = contrast(col), str(i)
            marks = ' '.join(m for m, k in (('L', 0), ('R', 1)) if pen[k] == i)
            cv.create_text(self.app.z(5), h // 2, anchor='w', text=name, fill=fg)
            cv.create_text(w - self.app.z(5), h // 2, anchor='e', text=marks, fill=fg, font=self.app.bold)
            if pen[0] == i:
                cv.create_rectangle(1, 1, w - 1, h - 1, outline=SEL, width=2)

    def choose(self, b, i):
        self.app.pen[b] = i
        self.draw_swatches()

    def press(self, e, b):
        self.cv.focus_set()
        self.pending = True
        self.stroke(e, b)

    def stroke(self, e, b):
        p, (w, h) = self.pixels(), self.size()
        x, y = e.x // self.z, e.y // self.z
        if p is None or not (0 <= x < w and 0 <= y < h):
            return
        v = self.app.pen[b]
        if p[y * w + x] == v:
            return
        if self.pending:
            self.app.hist.checkpoint(self.owner)
            self.pending = False
        if self.tool.get() == 'fill':
            flood(p, x, y, v, w, h)
        else:
            p[y * w + x] = v
        self.store(p)
        self.on_change(self.index)

    def transform(self, f):
        p = self.pixels()
        if p is None:
            return
        new = f(p)
        if new != p:
            self.app.hist.checkpoint(self.owner)
            self.store(bytearray(new))
            self.on_change(self.index)

    def rotate(self):
        w, h = self.size()
        if w != h:
            self.app.status('Only a square glyph can be rotated')
            return
        self.transform(lambda p: grid_rotate(p, w))

    def copy(self):
        p = self.pixels()
        if p is not None:
            self.app.clip = self.size() + (bytearray(p),)
            self.app.status('Copied %dx%d pixels' % self.size())

    def paste(self):
        """Pastes the copied pixels over the top-left corner: a tile into a bigger glyph, a glyph into a tile."""
        if self.app.clip is not None:
            cw, ch, cp = self.app.clip
            self.transform(lambda p: grid_paste(p, *self.size(), cp, cw, ch))


class GlyphPixels(PixelEditor):
    """Paints a font's glyph g: w x h tiles at once."""
    ZOOM = {1: 20, 2: 12, 3: 9, 4: 7}

    def set_glyph(self, font, g, cols):
        self.z = self.app.z(self.ZOOM.get(max(font['size']), 7))
        self.set(font, 'tiles', g, cols)

    def size(self):
        w, h = self.owner['size'] if self.owner is not None else (1, 1)
        return w * 8, h * 8

    def pixels(self):
        f = self.owner
        return glyph_get(f, self.index) if f is not None and 0 <= self.index < len(f['chars']) else None

    def store(self, px):
        glyph_put(self.owner, self.index, px)


class TilePanel(ttk.Frame):
    """A tile set: the sheet, what the selected tile is used by, tile operations and the pixel editor.
    The host editor provides tile_colors(), tile_selected(i), pixels_changed(t), tiles_changed() and
    recolor()."""

    def __init__(self, master, app, host, owner, kind, palette_doc, cols=16, zoom=3, rows=8, side='bottom',
                 ops=True):
        super().__init__(master)
        self.app, self.host, self.owner, self.kind, self.doc, self.ops = app, host, owner, kind, palette_doc, ops
        top = ttk.Frame(self)
        top.grid(row=0, column=0, sticky='ew')
        self.count = ttk.Label(top, font=app.bold)
        self.count.pack(side='left')
        if palette_doc is not None:
            self.pal = ttk.Combobox(top, state='readonly', width=14, values=app.proj.palette_names())
            self.pal.set(app.proj.palette(palette_doc.get('preview', ''))['name'])
            self.pal.bind('<<ComboboxSelected>>', self.palette_chosen)
            self.pal.pack(side='right')
            ttk.Label(top, text='shown in palette ').pack(side='right')
        self.sheet = TileSheet(self, app, cols, zoom, rows, self.selected)
        self.sheet.grid(row=1, column=0, sticky='nsew', pady=app.z(4))
        self.usage = ttk.Label(self, foreground=DIM, wraplength=cols * 8 * self.sheet.z, justify='left')
        self.usage.grid(row=2, column=0, sticky='w')
        if ops:
            f = ttk.Frame(self)
            f.grid(row=3, column=0, sticky='w', pady=(app.z(4), 0))
            for k, (txt, fn) in enumerate((('New', self.op_new), ('Duplicate', self.op_dup), ('Delete', self.op_del),
                                           ('Merge copies', self.op_merge), ('Remove unused', self.op_unused))):
                ttk.Button(f, text=txt, command=fn).grid(row=0, column=k, padx=1)
        self.pix = PixelEditor(self, app, self.pixels)
        if side == 'right':
            self.pix.grid(row=1, column=1, rowspan=3, sticky='nw', padx=(app.z(14), 0), pady=app.z(4))
        else:
            self.pix.grid(row=4, column=0, sticky='w', pady=(app.z(10), 0))
        self.rowconfigure(1, weight=1)
        self.sheet.set(owner, kind, host.tile_colors())
        self.update_count()

    def tiles(self):
        return self.owner[self.kind]

    @property
    def sel(self):
        return self.sheet.sel

    def select(self, i):
        self.sheet.select(i)

    def update_count(self):
        self.count.config(text='%d tiles' % len(self.tiles()))

    def selected(self, i):
        self.pix.set(self.owner, self.kind, i, self.host.tile_colors())
        self.show_usage(i)
        self.host.tile_selected(i)

    def show_usage(self, i):
        if i < 0:
            txt = 'no tiles'
        else:
            uses = tile_uses(self.app.proj, self.owner, self.kind, i)
            names = sorted(set(uses))
            txt = 'tile %d: ' % i + ('not used' if not uses else 'used %d time%s, by %s%s' % (
                len(uses), '' if len(uses) == 1 else 's', ', '.join(names[:5]), ' …' if len(names) > 5 else ''))
        self.usage.config(text=txt)

    def pixels(self, t):
        self.sheet.update_tile(t)
        if self.pix.index == t:
            self.pix.redraw()
        self.host.pixels_changed(t)

    def recolor(self):
        cols = self.host.tile_colors()
        self.sheet.cols4 = self.pix.cols = cols
        self.sheet.redraw()
        self.pix.redraw()

    def reload(self, select=None):
        self.update_count()
        self.sheet.redraw()
        self.sheet.select(self.sheet.sel if select is None else select)

    def palette_chosen(self, e=None):
        name = self.pal.get()
        if name != self.doc.get('preview'):
            self.app.hist.checkpoint(self.doc)
            self.doc['preview'] = name
            self.host.recolor()

    # ---- tile operations
    def changed(self, select):
        self.reload(select)
        self.host.tiles_changed()

    def op_new(self):
        self.app.hist.checkpoint(self.owner)
        self.tiles().append(blank_tile())
        self.changed(len(self.tiles()) - 1)

    def op_dup(self):
        ts, i = self.tiles(), self.sel
        if 0 <= i < len(ts):
            self.app.hist.checkpoint(self.owner)
            ts.append(bytearray(ts[i]))
            self.changed(len(ts) - 1)

    def op_del(self):
        ts, i = self.tiles(), self.sel
        if not 0 <= i < len(ts):
            return
        uses = tile_uses(self.app.proj, self.owner, self.kind, i)
        if uses:
            messagebox.showinfo('Tile in use', 'Tile %d is used %d times (%s). Put another tile in those places first.'
                                % (i, len(uses), ', '.join(sorted(set(uses))[:6])))
            return
        self.app.hist.checkpoint(*tile_docs(self.app.proj, self.owner))
        delete_tiles(self.app.proj, self.owner, self.kind, [i])
        self.changed(min(i, len(ts) - 1))

    def op_merge(self):
        copies = find_copies(self.tiles())
        if not copies:
            messagebox.showinfo('Merge copies', 'No tile in this set is a copy or a mirror image of another.')
            return
        if not messagebox.askyesno('Merge copies', '%d tile%s copies or mirror images of others. Point everything that '
                                   'uses them at the originals, flipped to look the same, and remove them?'
                                   % (len(copies), ' is a' if len(copies) == 1 else 's are')):
            return
        self.app.hist.checkpoint(*tile_docs(self.app.proj, self.owner))
        merge_copies(self.app.proj, self.owner, self.kind, copies)
        self.changed(self.sel)
        self.app.status('Merged %d tiles' % len(copies))

    def op_unused(self):
        un = unused_tiles(self.app.proj, self.owner, self.kind)
        if not un:
            messagebox.showinfo('Remove unused', 'Every tile in this set is used.')
            return
        if messagebox.askyesno('Remove unused', 'Remove the %d tile%s nothing uses?' % (len(un), '' if len(un) == 1 else 's')):
            self.app.hist.checkpoint(*tile_docs(self.app.proj, self.owner))
            delete_tiles(self.app.proj, self.owner, self.kind, un)
            self.changed(self.sel)


# ================================================================ editors
class Editor(ttk.Frame):
    def __init__(self, master, app, loc):
        super().__init__(master)
        self.app, self.loc, self.st, self.timers = app, loc, app.state.setdefault(loc, {}), set()

    def later(self, ms, fn):
        def run():
            self.timers.discard(tid)
            fn()
        tid = self.after(ms, run)
        self.timers.add(tid)

    def close(self):
        for t in list(self.timers):
            self.after_cancel(t)
        self.timers.clear()

    def on_key(self, e):
        return False

    def delete_selected(self):
        """Delete on the tree, when it highlights a group rather than one thing: the editor removes
        what it has selected. Returns whether it did."""
        return False

    def scroller(self):
        """The view the arrow keys scroll: the first one scrolled() made in this editor, or None."""
        def find(w):
            if getattr(w, 'scrolls', False):
                return w
            for c in w.winfo_children():
                got = find(c)
                if got is not None:
                    return got
            return None
        return find(self)

    def pen_changed(self):
        panel = getattr(self, 'panel', None)
        if panel:
            panel.pix.draw_swatches()

    def heading(self, parent, text):
        return ttk.Label(parent, text=text, font=self.app.bold)


class ItemOps:
    """New / duplicate / delete / move / rename for a list of named things (fonts, tile sets, sprites,
    metatiles, scenes). valid(name) returns why a name cannot be used, or None; keep is how many
    items must be left; in_use(item) returns why it cannot be deleted, or None; refs(item) lists the
    documents that name it, which a rename updates through renamed(item, old name). ids says the list's
    order is the things' IDs: New and Duplicate then add at the end, so no existing ID changes, and Delete
    says that the ones after it will."""

    def __init__(self, app, items, docs, key, loc_of, back, make, what, valid=None, keep=0,
                 in_use=None, refs=None, renamed=None, ids=False):
        self.app, self.items, self.docs, self.key, self.loc_of, self.back, self.make, self.what = \
            app, items, docs, key, loc_of, back, make, what
        self.ids = ids
        self.valid, self.keep = valid or (lambda name: None), keep
        self.in_use = in_use or (lambda item: None)
        self.refs, self.renamed = refs or (lambda item: []), renamed or (lambda item, old: None)

    def unique(self, base):
        return unique_name(self.items, self.key, base)

    def buttons(self, parent, i):
        f = ttk.Frame(parent)
        for txt, fn in (('New', lambda: self.new(None if self.ids else i + 1)), ('Duplicate', lambda: self.dup(i)),
                        ('Delete', lambda: self.delete(i)),
                        ('Move up', lambda: self.move(i, -1)), ('Move down', lambda: self.move(i, 1))):
            ttk.Button(f, text=txt, command=fn).pack(side='left', padx=1)
        return f

    def new(self, at=None):
        at = len(self.items) if at is None else at
        self.app.hist.checkpoint(*self.docs)
        self.items.insert(at, self.make(self.unique('new_' + self.what)))
        self.app.goto(self.loc_of(at))

    def dup(self, i):
        item = copy.deepcopy(self.items[i])
        item[self.key] = self.unique(self.items[i][self.key] + '_copy')
        at = len(self.items) if self.ids else i + 1
        self.app.hist.checkpoint(*self.docs)
        self.items.insert(at, item)
        self.app.goto(self.loc_of(at))

    def delete(self, i):
        if len(self.items) <= self.keep:
            messagebox.showinfo('Delete', 'The last %s cannot be deleted.' % self.what)
            return
        why = self.in_use(self.items[i])
        if why:
            messagebox.showinfo('Delete', why)
            return
        shift = ' The %d after it get the ID one less.' % (len(self.items) - 1 - i) if self.ids and i < len(self.items) - 1 else ''
        if messagebox.askyesno('Delete', 'Delete %s %s?%s (Edit > Undo brings it back.)' % (
                self.what, self.items[i][self.key], shift)):
            self.app.hist.checkpoint(*self.docs)
            del self.items[i]
            self.app.goto(self.back)

    def move(self, i, d):
        j = i + d
        if 0 <= j < len(self.items):
            self.app.hist.checkpoint(*self.docs)
            self.items[i], self.items[j] = self.items[j], self.items[i]
            self.app.goto(self.loc_of(j))

    def rename(self, i, v, extra=()):
        v = v.strip()
        if not NAME_RE.match(v):
            return 'A name is letters, digits and _, and starts with a letter.'
        if any(cid(x[self.key]) == cid(v) for j, x in enumerate(self.items) if j != i):
            return 'Another %s already has that name (or one that is the same in C).' % self.what
        if self.valid(v):
            return self.valid(v)
        item = self.items[i]
        refs = self.refs(item)
        self.app.hist.checkpoint(*self.docs, item, *extra, *refs)   # the item too: a list snapshot is shallow
        old = item[self.key]
        item[self.key] = v
        self.renamed(item, old)
        self.app.rebuild_tree()
        return None


def first_palette(proj):
    """What a new thing is shown in: in a DMG project the scheme a DMG game boots in, otherwise the
    project's first palette."""
    if proj.dmg:
        return DMG_BOOT
    return proj.palettes[0]['name'] if proj.palettes else ''


def blank_tileset(name, preview):
    return {'name': name, 'desc': '', 'preview': preview, 'tiles': [blank_tile()]}


def tileset_ops(app):
    proj = app.proj

    def in_use(ts):
        users = proj.tile_set_users(ts)
        if users:
            return 'Tile set %s is used by %s. Give them another tile set first.' % (
                ts['name'], ', '.join(x['name'] for x in users[:6]) + (' …' if len(users) > 6 else ''))
        return None

    def renamed(ts, old):
        for x in proj.sprites + proj.metatiles:
            if x.get('tiles') == old:
                x['tiles'] = ts['name']
    return ItemOps(app, proj.tilesets, [proj.tilesets], 'name', lambda j: 'tiles/%d' % j, 'tiles',
                   lambda name: blank_tileset(name, first_palette(proj)), 'tile set', in_use=in_use,
                   refs=lambda ts: proj.tile_set_users(ts), renamed=renamed)


def current_tileset(app):
    """The tile set a new sprite or metatile uses: the open one's (or the open tile set), else the first;
    made if there is none."""
    proj, p = app.proj, (app.loc or '').split('/')
    name = None
    if len(p) == 2 and p[1].isdigit():
        k = int(p[1])
        if p[0] == 'tiles' and k < len(proj.tilesets):
            name = proj.tilesets[k]['name']
        elif p[0] == 'sprite' and k < len(proj.sprites):
            name = proj.sprites[k]['tiles']
        elif p[0] == 'mt' and k < len(proj.metatiles):
            name = proj.metatiles[k]['tiles']
    if proj.tileset(name) is None:
        name = proj.tilesets[0]['name'] if proj.tilesets else None
    if name is None:
        proj.tilesets.append(blank_tileset('tiles', first_palette(proj)))
        name = 'tiles'
    return name


def sprite_ops(app):
    proj = app.proj

    def make(name):
        return {'name': name, 'tiles': current_tileset(app), 'box': [16, 16, 0, 0], 'frames': [[]]}
    return ItemOps(app, proj.sprites, [proj.sprites, proj.tilesets], 'name', lambda j: 'sprite/%d' % j, 'sprites',
                   make, 'sprite')


def metatile_ops(app):
    proj = app.proj

    def make(name):
        return {'name': name, 'tiles': current_tileset(app), 'speed': 30, 'frames': [[[0, 0], [0, 0], [0, 0], [0, 0]]]}
    return ItemOps(app, proj.metatiles, [proj.metatiles, proj.tilesets], 'name', lambda j: 'mt/%d' % j, 'mts',
                   make, 'metatile', ids=True)


def scene_ops(app):
    def make(name):
        return {'id': name, 'name': name, 'when': '', 'preview': first_palette(app.proj), 'tiles': [blank_tile()],
                'map': [[[0, 0] for _ in range(20)] for _ in range(10)]}
    return ItemOps(app, app.proj.scenes, [app.proj.scenes], 'id', lambda j: 'scene/%d' % j, 'scenes', make, 'scene')


def tile_set_chooser(parent, app, x, loc):
    """A 'tiles' combobox for a sprite or metatile x: picking another tile set reopens loc with it."""
    f = ttk.Frame(parent)
    ttk.Label(f, text='tiles').pack(side='left')
    cb = ttk.Combobox(f, state='readonly', width=14, values=[t['name'] for t in app.proj.tilesets])
    cb.set(x.get('tiles', ''))

    def chosen(e=None):
        if cb.get() != x.get('tiles'):
            app.hist.checkpoint(x)
            x['tiles'] = cb.get()
            app.goto(loc)
    cb.bind('<<ComboboxSelected>>', chosen)
    cb.pack(side='left', padx=2)
    return f


def font_ops(app):
    proj = app.proj

    def make(name):
        return blank_font(name, proj.fonts[0]['preview'] if proj.fonts else first_palette(proj))
    return ItemOps(app, proj.fonts, [proj.fonts], 'name', lambda j: 'font/%d' % j, 'fonts', make, 'font', keep=1)


# The ops for a tree node that stands for one thing ("font/3"), by the part before the number: what
# Delete on the tree deletes. The Palettes group holds no nodes, so a palette goes through its editor.
TREE_OPS = {'font': font_ops, 'tiles': tileset_ops, 'sprite': sprite_ops, 'mt': metatile_ops, 'scene': scene_ops}


# ---------------------------------------------------------------- palettes
def unique_palette_name(proj, base):
    taken = {cid(p['name']) for p in proj.palettes}
    name, k = base, 2
    while cid(name) in taken:
        name, k = '%s%d' % (base, k), k + 1
    return name


def new_palette(proj):
    return {'name': unique_palette_name(proj, 'palette'), 'colors': list(GRAYS)}


class PaletteEditor(Editor):
    def __init__(self, master, app, loc):
        super().__init__(master, app, loc)
        z = app.z
        self.i = max(0, min(self.st.get('i', 0), len(app.proj.palettes) - 1))
        left = ttk.Frame(self)
        left.grid(row=0, column=0, sticky='ns')
        self.heading(left, 'Palettes').pack(anchor='w')
        self.rh = z(28)
        self.lcv = tk.Canvas(left, width=z(210), highlightthickness=0, bg=app.bg, cursor='hand2', takefocus=True)
        self.lcv.pack(anchor='w', pady=z(4))
        self.lcv.bind('<Button-1>', self.list_click)
        bf = ttk.Frame(left)
        bf.pack(anchor='w')
        for k, (txt, fn) in enumerate((('New', self.new), ('Duplicate', self.dup), ('Delete', self.delete),
                                       ('Move up', lambda: self.move(-1)), ('Move down', lambda: self.move(1)))):
            ttk.Button(bf, text=txt, command=fn).grid(row=k // 3, column=k % 3, padx=1, pady=1, sticky='ew')
        ttk.Label(left, foreground=DIM, wraplength=z(210), justify='left', text=(
            'The order here is the export order. Colors are saved as #rrggbb; the console has 5 bits a channel, '
            'so each swatch shows the color as the console will.')).pack(anchor='w', pady=z(10))

        right = ttk.Frame(self)
        right.grid(row=0, column=1, sticky='nsew', padx=(z(20), 0))
        self.columnconfigure(1, weight=1)
        head = ttk.Frame(right)
        head.pack(fill='x')
        self.heading(head, 'Name').pack(side='left')
        self.name = Field(head, '', self.rename, width=16)
        self.name.pack(side='left', padx=z(6))
        self.cname = ttk.Label(head, foreground=DIM)
        self.cname.pack(side='left')
        sw = ttk.Frame(right)
        sw.pack(anchor='w', pady=z(12))
        self.cells = []
        for c in range(4):
            f = ttk.Frame(sw)
            f.grid(row=0, column=c, padx=(0, z(14)), sticky='n')
            self.heading(f, 'Color %d' % c).pack(anchor='w')
            cv = tk.Canvas(f, width=z(112), height=z(64), highlightthickness=1, highlightbackground=GRID, cursor='hand2')
            cv.pack(anchor='w', pady=2)
            cv.bind('<Button-1>', lambda e, c=c: self.pick(c))
            hexf = Field(f, '', lambda v, c=c: self.set_hex(c, v), width=9)
            hexf.pack(anchor='w')
            rgb = ttk.Frame(f)
            rgb.pack(anchor='w', pady=2)
            vs = []
            for k, ch in enumerate('RGB'):
                v = tk.StringVar()
                ttk.Label(rgb, text=ch).grid(row=0, column=k * 2)
                spin(rgb, v, 0, 31, lambda c=c: self.set_5bit(c), width=3).grid(row=0, column=k * 2 + 1, padx=(1, 4))
                vs.append(v)
            info = ttk.Label(f, foreground=DIM, justify='left')
            info.pack(anchor='w')
            self.cells.append((cv, hexf, vs, info))
        self.heading(right, 'Sprite palettes (ART_PAL_<NAME>_SPR): color 0 is transparent').pack(anchor='w', pady=(z(6), 2))
        self.spr = tk.Canvas(right, highlightthickness=0, bg=app.bg, width=z(420), height=4 * z(24))
        self.spr.pack(anchor='w')
        pv = ttk.Frame(right)
        pv.pack(anchor='w', pady=(z(14), 2))
        self.heading(pv, 'Preview').pack(side='left')
        ids = [p['id'] for p in app.proj.scenes]
        self.scene = ttk.Combobox(pv, state='readonly', values=ids, width=18)
        if ids:
            self.scene.set(self.st.get('scene', ids[0]) if self.st.get('scene') in ids else ids[0])
        self.scene.bind('<<ComboboxSelected>>', lambda e: (self.st.update(scene=self.scene.get()), self.draw_preview()))
        self.scene.pack(side='left', padx=z(6))
        self.pcv = tk.Canvas(right, highlightthickness=0, bg=EMPTY)
        self.pcv.pack(anchor='w', pady=z(4))
        self.uses = ttk.Label(right, foreground=DIM, wraplength=z(640), justify='left')
        self.uses.pack(anchor='w')
        self.select(self.i)

    def pal(self):
        return self.app.proj.palettes[self.i]

    def list_click(self, e):
        """A click in the list picks that palette, and takes the focus off the name and color
        fields so that the arrow keys and Delete go to the list."""
        self.lcv.focus_set()
        self.select(int(self.lcv.canvasy(e.y)) // self.rh)

    def on_key(self, e):
        """Up / Down walk the list, Home / End jump to its ends, Delete removes the palette."""
        if e.keysym in ('Up', 'Down'):
            self.select(self.i + (-1 if e.keysym == 'Up' else 1))
        elif e.keysym == 'Home':
            self.select(0)
        elif e.keysym == 'End':
            self.select(len(self.app.proj.palettes) - 1)
        elif e.keysym in ('Delete', 'BackSpace'):
            self.delete()
        else:
            return False
        return True

    def delete_selected(self):
        self.delete()
        return True

    def select(self, k):
        pals = self.app.proj.palettes
        if not 0 <= k < len(pals):
            return
        self.i = self.st['i'] = k
        self.name.set_value(pals[k]['name'])
        self.refresh()

    def refresh(self):
        pal, z = self.pal(), self.app.z
        self.cname.config(text='ART_PAL_%s' % cid(pal['name']))
        cv, rh, sw = self.lcv, self.rh, z(20)
        cv.delete('all')
        for k, p in enumerate(self.app.proj.palettes):
            y = k * rh
            if k == self.i:
                cv.create_rectangle(0, y, int(cv['width']), y + rh, fill=SEL, outline='')
            for c in range(4):
                cv.create_rectangle(z(4) + c * sw, y + z(4), z(4) + (c + 1) * sw, y + rh - z(4), fill=shown(p['colors'][c]), outline='')
            cv.create_text(z(12) + 4 * sw, y + rh // 2, anchor='w', text=p['name'], fill='#ffffff' if k == self.i else '#000000')
        cv.configure(height=max(rh * len(self.app.proj.palettes), rh))
        for c, (ccv, hexf, vs, info) in enumerate(self.cells):
            h = pal['colors'][c].lower()
            s = shown(h)
            ccv.delete('all')
            ccv.create_rectangle(0, 0, z(120), z(70), fill=s, outline='')
            hexf.set_value(h)
            q = rgb15(parse_hex(h))
            for k, v in enumerate((q & 31, (q >> 5) & 31, (q >> 10) & 31)):
                vs[k].set(str(v))
            info.config(text='rc_color %s\nshown as %s' % (hx(q, 4), s))
        cv = self.spr
        cv.delete('all')
        cols = [shown(h) for h in pal['colors']]
        for k, sub in enumerate(SUBSETS):
            y = k * z(24)
            cv.create_text(0, y + z(11), anchor='w', text='palette %d' % k)
            for j in range(4):
                x = z(70) + j * z(48)
                if j == 0:
                    for q in range(4):
                        cv.create_rectangle(x + (q % 2) * z(20), y + (q // 2) * z(10), x + (q % 2 + 1) * z(20), y + (q // 2 + 1) * z(10),
                                            fill=CHK[(q + q // 2) & 1], outline='')
                else:
                    cv.create_rectangle(x, y, x + z(40), y + z(20), fill=cols[sub[j - 1]], outline='')
            cv.create_text(z(70) + 4 * z(48), y + z(11), anchor='w', fill=DIM, text='colors %s' % ', '.join(map(str, sub)))
        self.draw_preview()
        name, proj = pal['name'], self.app.proj
        users = ['font ' + f['name'] for f in proj.fonts if f.get('preview') == name] + \
            ['tile set ' + t['name'] for t in proj.tilesets if t.get('preview') == name]
        np = sum(1 for p in proj.scenes if p.get('preview') == name)
        if np:
            users.append('%d scene%s' % (np, '' if np == 1 else 's'))
        self.uses.config(text='The editor shows %s in this palette.' % ', '.join(users) if users else
                         'Nothing is shown in this palette in the editor.')

    def draw_preview(self):
        ids = [p['id'] for p in self.app.proj.scenes]
        if self.scene.get() not in ids:
            return
        p = self.app.proj.scenes[ids.index(self.scene.get())]
        W, H, px = render_map(p['map'], p['tiles'], [shown(h) for h in self.pal()['colors']])
        z = self.app.z(2)
        self.pzi = ZImage(W, H, z, px)
        self.pcv.delete('all')
        self.pcv.create_image(0, 0, anchor='nw', image=self.pzi.img)
        self.pcv.configure(width=W * z, height=H * z)

    def set_color(self, c, h):
        pal = self.pal()
        if pal['colors'][c].lower() != h:
            self.app.hist.checkpoint(self.app.proj.palettes, merge=('color', self.i, c))
            pal['colors'][c] = h
        self.refresh()

    def set_hex(self, c, v):
        v = v.strip().lower()
        v = v if v.startswith('#') else '#' + v
        if not re.match(r'^#[0-9a-f]{6}$', v):
            return 'Write the color as #rrggbb, for example #9bbc0f.'
        self.set_color(c, v)
        return None

    def set_5bit(self, c):
        vs = self.cells[c][2]
        h = to_hex([(v << 3) | (v >> 2) for v in (get_int(x, 0, 31, 0) for x in vs)])
        if shown(self.pal()['colors'][c]) != h:
            self.set_color(c, h)

    def pick(self, c):
        r = colorchooser.askcolor(color=self.pal()['colors'][c], title='Color %d of %s' % (c, self.pal()['name']))
        if r and r[1]:
            self.set_color(c, r[1].lower())

    def unique(self, base):
        return unique_palette_name(self.app.proj, base)

    def rename(self, v):
        v, proj = v.strip(), self.app.proj
        if not NAME_RE.match(v):
            return 'A name is letters, digits and _, and starts with a letter.'
        if any(cid(p['name']) == cid(v) for k, p in enumerate(proj.palettes) if k != self.i):
            return 'Another palette already has that name (or one that is the same in C).'
        old = self.pal()['name']
        self.app.hist.checkpoint(proj.palettes, *proj.fonts, *proj.tilesets, *proj.scenes)
        rename_previews(proj, old, v)
        self.pal()['name'] = v
        self.refresh()
        return None

    def add(self, pal):
        self.app.hist.checkpoint(self.app.proj.palettes)
        self.app.proj.palettes.insert(self.i + 1, pal)
        self.app.rebuild_tree()
        self.select(self.i + 1)

    def new(self):
        self.add(new_palette(self.app.proj))

    def dup(self):
        self.add({'name': self.unique(self.pal()['name'] + 'Copy'), 'colors': list(self.pal()['colors'])})

    def delete(self):
        pals = self.app.proj.palettes
        if len(pals) < 2:
            messagebox.showinfo('Delete palette', 'The last palette cannot be deleted.')
            return
        if messagebox.askyesno('Delete palette', 'Delete palette %s? Art shown in it will be shown in %s.'
                               % (self.pal()['name'], pals[0 if self.i else 1]['name'])):
            self.app.hist.checkpoint(pals)
            del pals[self.i]
            self.app.rebuild_tree()
            self.select(min(self.i, len(pals) - 1))

    def move(self, d):
        pals, j = self.app.proj.palettes, self.i + d
        if 0 <= j < len(pals):
            self.app.hist.checkpoint(pals)
            pals[self.i], pals[j] = pals[j], pals[self.i]
            self.select(j)


# ---------------------------------------------------------------- schemes
def unique_scheme_name(proj, base):
    taken = {cid(x['name']) for x in proj.schemes} | TAKEN_CIDS
    name, k = base, 2
    while cid(name) in taken:
        name, k = '%s%d' % (base, k), k + 1
    return name


def new_scheme(proj):
    """A new scheme starts as the screen a DMG game boots on, for the project to take somewhere else."""
    r = list(SCHEMES[DMG_BOOT])
    return {'name': unique_scheme_name(proj, 'scheme'), 'bg': list(r), 'obp0': list(r), 'obp1': list(r)}


class SchemeEditor(Editor):
    """The schemes a DMG game can be shown in: the three the editor holds, then the project's own. A
    scheme is three ramps of four colors - the background's, OBP0's and OBP1's - and the console pushes
    one of them with rc_dmg_bg_colors() and rc_dmg_sprite_colors()."""

    def __init__(self, master, app, loc):
        super().__init__(master, app, loc)
        z, self.n_locked = app.z, len(SCHEMES)
        self.i = max(0, min(self.st.get('i', 0), self.count() - 1))
        self.cell = tuple(self.st.get('cell', (0, 0)))      # the swatch being edited: (ramp, shade)
        self.sw = z(56)
        left = ttk.Frame(self)
        left.grid(row=0, column=0, sticky='ns')
        self.heading(left, 'Schemes').pack(anchor='w')
        self.rh = z(28)
        self.lcv = tk.Canvas(left, width=z(236), highlightthickness=0, bg=app.bg, cursor='hand2', takefocus=True)
        self.lcv.pack(anchor='w', pady=z(4))
        self.lcv.bind('<Button-1>', self.list_click)
        bf = ttk.Frame(left)
        bf.pack(anchor='w')
        for k, (txt, fn) in enumerate((('New', self.new), ('Duplicate', self.dup), ('Delete', self.delete),
                                       ('Move up', lambda: self.move(-1)), ('Move down', lambda: self.move(1)))):
            ttk.Button(bf, text=txt, command=fn).grid(row=k // 3, column=k % 3, padx=1, pady=1, sticky='ew')
        ttk.Label(left, foreground=DIM, wraplength=z(236), justify='left', text=(
            "A scheme is what a DMG game's shades look like. The first three are the editor's own and are "
            "the same in every project; duplicate one to make a scheme you can change. The order here is "
            "the export order, and ART_<NAME> is a scheme's place in ART_DMG_SCHEMES.")).pack(anchor='w', pady=z(10))

        right = ttk.Frame(self)
        right.grid(row=0, column=1, sticky='nsew', padx=(z(20), 0))
        self.columnconfigure(1, weight=1)
        head = ttk.Frame(right)
        head.pack(fill='x')
        self.heading(head, 'Name').pack(side='left')
        self.name = Field(head, '', self.rename, width=16)
        self.name.pack(side='left', padx=z(6))
        self.cname = ttk.Label(head, foreground=DIM)
        self.cname.pack(side='left')
        self.rcv = []
        for r, ramp in enumerate(RAMPS):
            f = ttk.Frame(right)
            f.pack(anchor='w', pady=(z(8), 0))
            ttk.Label(f, width=5, text=ramp).pack(side='left')
            cv = tk.Canvas(f, width=4 * self.sw + 2, height=z(40), highlightthickness=0,
                           bg=app.bg, cursor='hand2')
            cv.pack(side='left')
            cv.bind('<Button-1>', lambda e, r=r: self.swatch_click(r, e))
            ttk.Label(f, foreground=DIM, text={
                'bg': 'the background: shades 0..3',
                'obp0': 'sprite palette 0; a sprite pixel of value 0 is transparent',
                'obp1': 'sprite palette 1'}[ramp]).pack(side='left', padx=z(8))
            self.rcv.append(cv)

        ed = ttk.Frame(right)
        ed.pack(anchor='w', pady=(z(14), 0))
        self.chead = self.heading(ed, 'Color')
        self.chead.grid(row=0, column=0, columnspan=4, sticky='w')
        self.ccv = tk.Canvas(ed, width=z(112), height=z(48), highlightthickness=1,
                             highlightbackground=GRID, cursor='hand2')
        self.ccv.grid(row=1, column=0, rowspan=2, padx=(0, z(10)), pady=2)
        self.ccv.bind('<Button-1>', lambda e: self.pick())
        self.hexf = Field(ed, '', self.set_hex, width=9)
        self.hexf.grid(row=1, column=1, sticky='w')
        rgb = ttk.Frame(ed)
        rgb.grid(row=2, column=1, sticky='w', pady=2)
        self.vs = []
        for k, ch in enumerate('RGB'):
            v = tk.StringVar()
            ttk.Label(rgb, text=ch).grid(row=0, column=k * 2)
            spin(rgb, v, 0, 31, self.set_5bit, width=3).grid(row=0, column=k * 2 + 1, padx=(1, 4))
            self.vs.append(v)
        self.info = ttk.Label(ed, foreground=DIM, justify='left')
        self.info.grid(row=1, column=2, rowspan=2, sticky='w', padx=z(10))

        pv = ttk.Frame(right)
        pv.pack(anchor='w', pady=(z(14), 2))
        self.heading(pv, 'Preview').pack(side='left')
        ids = [p['id'] for p in app.proj.scenes]
        self.scene = ttk.Combobox(pv, state='readonly', values=ids, width=18)
        if ids:
            self.scene.set(self.st.get('scene', ids[0]) if self.st.get('scene') in ids else ids[0])
        self.scene.bind('<<ComboboxSelected>>', lambda e: (self.st.update(scene=self.scene.get()), self.draw_preview()))
        self.scene.pack(side='left', padx=z(6))
        self.pcv = tk.Canvas(right, highlightthickness=0, bg=EMPTY)
        self.pcv.pack(anchor='w', pady=z(4))
        self.uses = ttk.Label(right, foreground=DIM, wraplength=z(640), justify='left')
        self.uses.pack(anchor='w')
        self.select(self.i)

    # ---- the list
    def rows(self):
        return self.app.proj.locked_schemes() + self.app.proj.schemes

    def count(self):
        return self.n_locked + len(self.app.proj.schemes)

    def is_locked(self, k=None):
        return (self.i if k is None else k) < self.n_locked

    def cur(self):
        """The scheme shown. For one of the project's this is the project's own dict, so editing it
        edits the project; a locked one is a copy and nothing writes to it."""
        return self.rows()[self.i]

    def list_click(self, e):
        self.lcv.focus_set()
        self.select(int(self.lcv.canvasy(e.y)) // self.rh)

    def on_key(self, e):
        if e.keysym in ('Up', 'Down'):
            self.select(self.i + (-1 if e.keysym == 'Up' else 1))
        elif e.keysym == 'Home':
            self.select(0)
        elif e.keysym == 'End':
            self.select(self.count() - 1)
        elif e.keysym in ('Delete', 'BackSpace'):
            self.delete()
        else:
            return False
        return True

    def delete_selected(self):
        self.delete()
        return True

    def select(self, k):
        if not 0 <= k < self.count():
            return
        self.i = self.st['i'] = k
        self.name.set_value(self.cur()['name'])
        self.refresh()

    def swatch_click(self, r, e):
        self.cell = (r, max(0, min(3, int(e.x) // self.sw)))
        self.st['cell'] = list(self.cell)
        self.refresh()

    # ---- drawing
    def refresh(self):
        x, z = self.cur(), self.app.z
        cv, rh = self.lcv, self.rh
        cv.delete('all')
        for k, row in enumerate(self.rows()):
            y, w = k * rh, z(56)
            if k == self.i:
                cv.create_rectangle(0, y, z(236), y + rh, fill=SEL, outline='')
            for c in range(4):
                cv.create_rectangle(z(4) + c * w // 4, y + z(4), z(4) + (c + 1) * w // 4, y + rh - z(4),
                                    fill=shown(row['bg'][c]), outline='')
            cv.create_text(z(12) + w, y + rh // 2, anchor='w', text=row['name'],
                           fill='#ffffff' if k == self.i else ('#000000' if k >= self.n_locked else DIM))
            if k < self.n_locked:
                cv.create_text(z(230), y + rh // 2, anchor='e', text='locked',
                               fill='#ffffff' if k == self.i else DIM)
        cv.configure(height=max(rh * self.count(), rh))
        self.cname.config(text='ART_%s  (%d of %d)' % (cid(x['name']), self.i, self.count()))
        for r, ramp in enumerate(RAMPS):
            c = self.rcv[r]
            c.delete('all')
            for k in range(4):
                sel = self.cell == (r, k)
                c.create_rectangle(k * self.sw + 1, 1, (k + 1) * self.sw - 1, z(39),
                                   fill=shown(x[ramp][k]), outline=SEL if sel else GRID, width=3 if sel else 1)
                c.create_text(k * self.sw + self.sw // 2, z(30), text=str(k), fill=contrast(shown(x[ramp][k])))
        h = self.color()
        q = rgb15(parse_hex(h))
        self.chead.config(text='%s shade %d%s' % (RAMPS[self.cell[0]], self.cell[1],
                                                  '' if not self.is_locked() else '  (locked)'))
        self.ccv.delete('all')
        self.ccv.create_rectangle(0, 0, z(112), z(48), fill=shown(h), outline='')
        self.hexf.set_value(h)
        for k, v in enumerate((q & 31, (q >> 5) & 31, (q >> 10) & 31)):
            self.vs[k].set(str(v))
        self.info.config(text='rc_color %s\nshown as %s' % (hx(q, 4), shown(h)))
        self.draw_preview()
        name, proj = x['name'], self.app.proj
        users = ['font ' + f['name'] for f in proj.fonts if f.get('preview') == name] + \
            ['tile set ' + t['name'] for t in proj.tilesets if t.get('preview') == name]
        np = sum(1 for p in proj.scenes if p.get('preview') == name)
        if np:
            users.append('%d scene%s' % (np, '' if np == 1 else 's'))
        self.uses.config(text=('The editor shows %s in this scheme.' % ', '.join(users) if users else
                               'Nothing is shown in this scheme in the editor.') +
                         ('' if proj.dmg else ' This is a color project, so it exports no schemes.'))

    def draw_preview(self):
        ids = [p['id'] for p in self.app.proj.scenes]
        if self.scene.get() not in ids:
            return
        p = self.app.proj.scenes[ids.index(self.scene.get())]
        W, H, px = render_map(p['map'], p['tiles'], [shown(h) for h in self.cur()['bg']])
        z = self.app.z(2)
        self.pzi = ZImage(W, H, z, px)
        self.pcv.delete('all')
        self.pcv.create_image(0, 0, anchor='nw', image=self.pzi.img)
        self.pcv.configure(width=W * z, height=H * z)

    # ---- editing
    def color(self):
        return self.cur()[RAMPS[self.cell[0]]][self.cell[1]].lower()

    def set_color(self, h):
        if self.is_locked():
            self.app.status('%s is the editor\'s own. Duplicate it to make a scheme you can change.'
                            % self.cur()['name'])
            self.refresh()
            return
        x = self.cur()
        if x[RAMPS[self.cell[0]]][self.cell[1]].lower() != h:
            self.app.hist.checkpoint(self.app.proj.schemes, merge=('scheme', self.i, self.cell))
            x[RAMPS[self.cell[0]]][self.cell[1]] = h
        self.refresh()

    def set_hex(self, v):
        v = v.strip().lower()
        v = v if v.startswith('#') else '#' + v
        if not re.match(r'^#[0-9a-f]{6}$', v):
            return 'Write the color as #rrggbb, for example #9bbc0f.'
        self.set_color(v)
        return None

    def set_5bit(self):
        h = to_hex([(v << 3) | (v >> 2) for v in (get_int(x, 0, 31, 0) for x in self.vs)])
        if shown(self.color()) != h:
            self.set_color(h)

    def pick(self):
        r = colorchooser.askcolor(color=self.color(), title='%s shade %d of %s' % (
            RAMPS[self.cell[0]], self.cell[1], self.cur()['name']))
        if r and r[1]:
            self.set_color(r[1].lower())

    def rename(self, v):
        if self.is_locked():
            return 'The editor holds this scheme, the same in every project. Duplicate it to make your own.'
        v, proj = v.strip(), self.app.proj
        if not NAME_RE.match(v):
            return 'A name is letters, digits and _, and starts with a letter.'
        if cid(v) in TAKEN_CIDS or cid(v).startswith(TAKEN_PREFIXES):
            return 'The export already uses ART_%s. Pick another name.' % cid(v)
        if any(cid(x['name']) == cid(v) for k, x in enumerate(proj.schemes) if k != self.i - self.n_locked):
            return 'Another scheme already has that name (or one that is the same in C).'
        old = self.cur()['name']
        self.app.hist.checkpoint(proj.schemes, *proj.fonts, *proj.tilesets, *proj.scenes)
        rename_previews(proj, old, v)
        self.cur()['name'] = v
        self.app.rebuild_tree()
        self.refresh()
        return None

    def add(self, x):
        proj = self.app.proj
        self.app.hist.checkpoint(proj.schemes)
        at = max(0, self.i + 1 - self.n_locked)
        proj.schemes.insert(at, x)
        self.app.rebuild_tree()
        self.select(self.n_locked + at)

    def new(self):
        self.add(new_scheme(self.app.proj))

    def dup(self):
        x = self.cur()
        base = re.sub(r'[^A-Za-z0-9_]', '', x['name'].split(' ')[-1]) or 'scheme'
        self.add({'name': unique_scheme_name(self.app.proj, base + 'Copy'),
                  'bg': list(x['bg']), 'obp0': list(x['obp0']), 'obp1': list(x['obp1'])})

    def delete(self):
        if self.is_locked():
            messagebox.showinfo('Delete scheme', 'The editor holds %s; it is in every project and cannot '
                                                 'be deleted.' % self.cur()['name'])
            return
        proj, k = self.app.proj, self.i - self.n_locked
        if messagebox.askyesno('Delete scheme', 'Delete scheme %s? Art shown in it will be shown in %s.'
                               % (proj.schemes[k]['name'], DMG_BOOT)):
            self.app.hist.checkpoint(proj.schemes)
            del proj.schemes[k]
            self.app.rebuild_tree()
            self.select(min(self.i, self.count() - 1))

    def move(self, d):
        """Moves one of the project's schemes, which changes what ART_<NAME> numbers are. The locked
        three stay in front, so their numbers never move."""
        if self.is_locked():
            return
        proj = self.app.proj
        k, j = self.i - self.n_locked, self.i - self.n_locked + d
        if 0 <= j < len(proj.schemes):
            self.app.hist.checkpoint(proj.schemes)
            proj.schemes[k], proj.schemes[j] = proj.schemes[j], proj.schemes[k]
            self.select(self.n_locked + j)


# ---------------------------------------------------------------- tile sets
class TileSetEditor(Editor):
    """A tile set: its name and description, the sprites and metatiles drawn from it, and its tiles."""

    def __init__(self, master, app, loc, i):
        super().__init__(master, app, loc)
        z, proj = app.z, app.proj
        ts = proj.tilesets[i]
        self.owner, self.kind, self.doc = ts, 'tiles', ts
        self.sprite = tk.BooleanVar(value=self.st.get('sprite', False))
        self.subpal = tk.StringVar(value=str(self.st.get('subpal', 0)))
        ops = tileset_ops(app)
        h = ttk.Frame(self)
        h.pack(fill='x')
        self.heading(h, 'Tile set').pack(side='left')
        Field(h, ts['name'], lambda v: ops.rename(i, v), width=16).pack(side='left', padx=z(8))
        ops.buttons(h, i).pack(side='right')
        f = ttk.Frame(self)
        f.pack(fill='x', pady=(z(6), 0))
        ttk.Label(f, text='Description (a comment in the C)').pack(side='left')

        def set_desc(v):
            app.hist.checkpoint(ts)
            ts['desc'] = v
            return None
        Field(f, ts.get('desc', ''), set_desc, width=50).pack(side='left', padx=z(6))
        users = proj.tile_set_users(ts)
        ttk.Label(self, foreground=DIM, text='Exported to %s/tiles.c as ART_TILES_%s. %s' % (
            proj.settings['export'], cid(ts['name']),
            'Used by %s.' % ', '.join(x['name'] for x in users) if users else 'No sprite or metatile uses it yet.'),
            wraplength=z(900), justify='left').pack(anchor='w', pady=(z(4), 0))
        v = ttk.Frame(self)
        v.pack(fill='x', pady=(z(4), z(8)))
        ttk.Checkbutton(v, text='Show as sprite tiles (value 0 transparent), in sprite palette', variable=self.sprite,
                        command=self.subpal_changed).pack(side='left')
        spin(v, self.subpal, 0, pal_hi(app.proj, 3), self.subpal_changed, width=3).pack(side='left', padx=z(4))
        self.panel = TilePanel(self, app, self, ts, 'tiles', ts, cols=16, zoom=4, rows=12, side='right')
        self.panel.pack(fill='both', expand=True, anchor='nw')
        self.panel.select(self.st.get('tile', 0))

    def tile_colors(self):
        proj, name = self.app.proj, self.doc.get('preview', '')
        if not self.sprite.get():
            return pal_cols(proj, name)
        pals = sprite_palettes(proj, name)
        return pals[get_int(self.subpal, 0, 3, 0) % len(pals)]

    def subpal_changed(self):
        self.st['subpal'] = get_int(self.subpal, 0, 3, 0)
        self.st['sprite'] = self.sprite.get()
        self.panel.recolor()

    def tile_selected(self, i):
        self.st['tile'] = i

    def pixels_changed(self, t):
        pass

    def tiles_changed(self):
        pass

    def recolor(self):
        self.panel.recolor()


FONT_SAMPLE = 'The quick brown fox, 0123456789!?'


def glyph_block(f, g, cols):
    """Glyph g as colors, w*8 x h*8, row by row."""
    w, h = f['size']
    W, out = w * 8, [EMPTY] * (w * 8 * h * 8)
    for k in range(w * h):
        t = f['tiles'][g * w * h + k] if g * w * h + k < len(f['tiles']) else None
        tp = tile_px(t, 0, cols) if t is not None else [MISSING] * 64
        ox, oy = (k % w) * 8, (k // w) * 8
        for y in range(8):
            out[(oy + y) * W + ox:(oy + y) * W + ox + 8] = tp[y * 8:y * 8 + 8]
    return out


def render_text(f, text, cols):
    """text drawn in font f the way the game would look glyphs up: (w, h, pixels)."""
    lines = text.split('\n')
    gw, gh = f['size'][0] * 8, f['size'][1] * 8
    W, H = max(1, max(len(s) for s in lines)) * gw, len(lines) * gh
    px, blocks = [EMPTY] * (W * H), {}
    for ly, s in enumerate(lines):
        for cx, ch in enumerate(s):
            g = glyph_of(f, ch)
            b = blocks.get(g) or blocks.setdefault(g, glyph_block(f, g, cols))
            for y in range(gh):
                o = (ly * gh + y) * W + cx * gw
                px[o:o + gw] = b[y * gw:(y + 1) * gw]
    return W, H, px


class GlyphSheet(ttk.Frame):
    """A font's glyphs in a scrolling grid, each under its character; click selects one."""
    GAP = 5     # art pixels above a glyph for its character

    def __init__(self, master, app, on_select):
        super().__init__(master)
        self.app, self.on_select, self.z = app, on_select, app.z(3)
        f, self.cv = scrolled(self)
        f.pack(fill='both', expand=True)
        self.cv.configure(width=16 * 9 * self.z, height=8 * (8 + self.GAP) * self.z)
        self.cv.bind('<Button-1>', self.click)
        self.cv.bind('<Motion>', self.hover)
        self.font, self.cols, self.sel, self.zi = None, [EMPTY] * 4, -1, None

    def geometry(self):
        """(glyphs a row, cell w, cell h) in art pixels."""
        w, h = self.font['size']
        return max(1, 16 // w), w * 8 + 1, h * 8 + self.GAP

    def set(self, font, cols):
        self.font, self.cols = font, cols
        self.redraw()

    def redraw(self):
        f, z = self.font, self.z
        per, cw, chh = self.geometry()
        n = len(f['chars'])
        W, H = per * cw, max(1, -(-n // per)) * chh
        self.zi = ZImage(W, H, z, [EMPTY] * (W * H))
        cv = self.cv
        cv.delete('all')
        cv.create_image(0, 0, anchor='nw', image=self.zi.img)
        for g, ch in enumerate(f['chars']):
            x, y = (g % per) * cw, (g // per) * chh
            cv.create_text((x + cw / 2) * z, (y + self.GAP / 2) * z + 1, text=chars_text(ch), fill='#d8d8e0',
                           font=('TkDefaultFont', max(7, z * 2)))
            self.update_glyph(g)
        cv.configure(scrollregion=(0, 0, W * z, H * z))
        self.draw_sel()

    def update_glyph(self, g):
        if self.zi and 0 <= g < len(self.font['chars']):
            per, cw, chh = self.geometry()
            w, h = self.font['size']
            self.zi.put((g % per) * cw, (g // per) * chh + self.GAP, w * 8, h * 8, glyph_block(self.font, g, self.cols))

    def draw_sel(self):
        self.cv.delete('sel')
        if 0 <= self.sel < len(self.font['chars']):
            per, cw, chh = self.geometry()
            z, x, y = self.z, (self.sel % per) * cw, (self.sel // per) * chh
            self.cv.create_rectangle(x * z, y * z, (x + cw - 1) * z, (y + chh) * z, outline=SEL,
                                     width=max(2, self.app.z(2)), tags='sel')

    def select(self, g):
        n = len(self.font['chars'])
        self.sel = max(0, min(g, n - 1)) if n else -1
        self.draw_sel()
        self.on_select(self.sel)

    def glyph_at(self, e):
        per, cw, chh = self.geometry()
        x, y = int(self.cv.canvasx(e.x)) // (cw * self.z), int(self.cv.canvasy(e.y)) // (chh * self.z)
        g = y * per + x
        return g if 0 <= x < per and 0 <= g < len(self.font['chars']) else None

    def click(self, e):
        self.cv.focus_set()
        g = self.glyph_at(e)
        if g is not None:
            self.select(g)

    def hover(self, e):
        g = self.glyph_at(e)
        if g is not None:
            ch = self.font['chars'][g]
            self.app.status('glyph %d: %s  (U+%04X, "\\x%02x" in C)' % (g, char_name(ch), ord(ch), ord(ch)))


class FontEditor(Editor):
    def __init__(self, master, app, loc, i):
        super().__init__(master, app, loc)
        z, st = app.z, self.st
        self.i, self.font = i, app.proj.fonts[i]
        f, ops = self.font, font_ops(app)
        h = ttk.Frame(self)
        h.pack(fill='x')
        self.heading(h, 'Font').pack(side='left')
        Field(h, f['name'], lambda v: ops.rename(i, v), width=16).pack(side='left', padx=z(8))
        ttk.Label(h, text='ART_FONT_%s_*%s' % (cid(f['name']), ', also ART_FONT_*' if i == 0 else ''),
                  foreground=DIM).pack(side='left')
        ops.buttons(h, i).pack(side='right')

        s = ttk.Frame(self)
        s.pack(fill='x', pady=(z(10), 0))
        ttk.Label(s, text='Glyph size').pack(side='left')
        self.wv, self.hv = tk.StringVar(value=str(f['size'][0])), tk.StringVar(value=str(f['size'][1]))
        spin(s, self.wv, 1, FONT_MAX_SIZE, self.size_changed, width=2).pack(side='left', padx=(z(4), 2))
        ttk.Label(s, text='x').pack(side='left')
        spin(s, self.hv, 1, FONT_MAX_SIZE, self.size_changed, width=2).pack(side='left', padx=2)
        ttk.Label(s, text='tiles').pack(side='left')
        ttk.Label(s, text='Fallback').pack(side='left', padx=(z(16), 2))
        self.fallback = Field(s, fallback_text(f['fallback']), self.set_fallback, width=5)
        self.fallback.pack(side='left')
        # one character only, so typing replaces what is there instead of adding to it
        self.fallback.bind('<FocusIn>', lambda e: self.fallback.after_idle(self.fallback.select_range, 0, 'end'))
        ttk.Button(s, text='Use glyph', width=9, command=self.fallback_from_glyph).pack(side='left', padx=(z(4), 0))
        self.pal = ttk.Combobox(s, state='readonly', width=14, values=app.proj.palette_names())
        self.pal.set(app.proj.palette(f.get('preview', ''))['name'])
        self.pal.bind('<<ComboboxSelected>>', self.palette_chosen)
        self.pal.pack(side='right')
        ttk.Label(s, text='shown in palette ').pack(side='right')

        c = ttk.Frame(self)
        c.pack(fill='x', pady=(z(6), 0))
        ttk.Label(c, text='Characters').pack(side='left')
        self.chars = Field(c, chars_text(f['chars']), self.set_chars, width=100)
        self.chars.pack(side='left', fill='x', expand=True, padx=(z(4), 0))
        ttk.Label(self, foreground=DIM, wraplength=z(1000), justify='left', text=(
            'A glyph for each character, in this order. Latin-1 only (one byte each in C); type \\xNN for one you '
            'cannot type, \\\\ for a backslash. Editing the list keeps each glyph with its character; a new one '
            'starts blank. The game finds a glyph with ART_FONT_%s_GLYPH[(unsigned char)c].' % cid(f['name']))
                  ).pack(anchor='w', pady=(2, 0))

        sf = ttk.Frame(self)
        sf.pack(fill='x', pady=(z(8), 0))
        ttk.Label(sf, text='Sample').pack(side='left')
        Field(sf, st.get('sample', FONT_SAMPLE), self.set_sample, width=50).pack(side='left', padx=z(6))
        self.scv = tk.Canvas(self, highlightthickness=0, bg=EMPTY)
        self.scv.pack(anchor='w', pady=z(6))

        body = ttk.Frame(self)
        body.pack(fill='both', expand=True)
        self.sheet = GlyphSheet(body, app, self.glyph_selected)
        self.sheet.pack(side='left', fill='y', anchor='n')
        right = ttk.Frame(body)
        right.pack(side='left', anchor='n', padx=(z(14), 0))
        self.info = ttk.Label(right, font=app.bold)
        self.info.pack(anchor='w', pady=(0, z(4)))
        self.pix = GlyphPixels(right, app, self.pixels_changed)
        self.pix.pack(anchor='w')
        self.sheet.set(f, self.colors())
        self.draw_sample()
        self.sheet.select(st.get('glyph', 0))

    def colors(self):
        return pal_cols(self.app.proj, self.font.get('preview', ''))

    def glyph_selected(self, g):
        self.st['glyph'] = g
        f, n = self.font, self.font['size'][0] * self.font['size'][1]
        if g >= 0:
            ch = f['chars'][g]
            self.info.config(text='%s   glyph %d, tile%s %d%s' % (char_name(ch), g, 's' if n > 1 else '', g * n,
                                                                  '..%d' % (g * n + n - 1) if n > 1 else ''))
        self.pix.set_glyph(f, g, self.colors())

    def pixels_changed(self, g):
        self.pix.redraw()
        self.sheet.update_glyph(g)
        self.draw_sample()

    def pen_changed(self):
        self.pix.draw_swatches()

    def set_sample(self, v):
        self.st['sample'] = v
        self.draw_sample()
        return None

    def draw_sample(self):
        W, H, px = render_text(self.font, self.st.get('sample', FONT_SAMPLE) or ' ', self.colors())
        z = self.app.z(3 if max(self.font['size']) == 1 else 2)
        self.szi = ZImage(W, H, z, px)
        self.scv.delete('all')
        self.scv.create_image(0, 0, anchor='nw', image=self.szi.img)
        self.scv.configure(width=W * z, height=H * z)

    def palette_chosen(self, e=None):
        if self.pal.get() != self.font.get('preview'):
            self.app.hist.checkpoint(self.font)
            self.font['preview'] = self.pal.get()
            self.refresh()

    def refresh(self, glyph=None):
        f = self.font
        self.wv.set(str(f['size'][0]))
        self.hv.set(str(f['size'][1]))
        self.chars.set_value(chars_text(f['chars']))
        self.fallback.set_value(fallback_text(f['fallback']))
        self.sheet.set(f, self.colors())
        self.draw_sample()
        self.sheet.select(self.sheet.sel if glyph is None else glyph)

    def size_changed(self):
        f = self.font
        w, h = get_int(self.wv, 1, FONT_MAX_SIZE, f['size'][0]), get_int(self.hv, 1, FONT_MAX_SIZE, f['size'][1])
        if [w, h] == f['size']:
            return
        cap = tile_limit(self.app.proj, 'font')
        if len(f['chars']) * w * h > cap:
            messagebox.showerror('Glyph size', '%d characters of %dx%d tiles is %d tiles; a font holds up to %d.'
                                 % (len(f['chars']), w, h, len(f['chars']) * w * h, cap))
            self.refresh()
            return
        self.app.hist.checkpoint(f)
        font_resize(f, w, h)
        self.refresh()

    def set_chars(self, v):
        f = self.font
        chars, err = parse_chars(v)
        if err:
            return err
        cap = tile_limit(self.app.proj, 'font')
        if len(chars) * f['size'][0] * f['size'][1] > cap:
            return '%d characters of %dx%d tiles would be %d tiles; a font holds up to %d.' % (
                len(chars), f['size'][0], f['size'][1], len(chars) * f['size'][0] * f['size'][1], cap)
        if chars == f['chars']:
            self.chars.set_value(chars_text(chars))
            return None
        old = f['chars'][self.sheet.sel] if self.sheet.sel >= 0 else ''
        self.app.hist.checkpoint(f)
        lost = font_set_chars(f, chars)
        self.refresh(glyph=max(0, chars.find(old)) if old else 0)
        self.app.status('%d characters%s' % (len(chars), '; removed %d drawn glyph%s (Edit > Undo brings them back)'
                                              % (lost, '' if lost == 1 else 's') if lost else ''))
        return None

    def set_fallback(self, v):
        chars, err = parse_chars(v)
        if err:
            return err
        if len(chars) != 1:
            return ('The fallback is one character, drawn for any character the font does not have; this is '
                    '%d. The field already holds the current fallback, so replace it rather than type after '
                    'it.' % len(chars))
        if chars not in self.font['chars']:
            return ('The font has no %s, so it cannot be the fallback. Pick one from Characters, or select '
                    'its glyph and press "Use glyph".' % char_name(chars))
        self.app.hist.checkpoint(self.font)
        self.font['fallback'] = chars
        self.draw_sample()
        return None

    def fallback_from_glyph(self):
        """The selected glyph becomes the fallback, so a character you cannot type needs no \\xNN."""
        g = self.sheet.sel
        if not 0 <= g < len(self.font['chars']):
            self.app.status('Select a glyph in the sheet first')
            return
        ch = self.font['chars'][g]
        if ch == self.font['fallback']:
            self.app.status('%s is already the fallback' % char_name(ch))
            return
        self.app.hist.checkpoint(self.font)
        self.font['fallback'] = ch
        self.fallback.set_value(fallback_text(ch))
        self.draw_sample()
        self.app.status('Fallback is now %s (glyph %d)' % (char_name(ch), g))


# ---------------------------------------------------------------- maps: scenes and metatiles
class CellCanvas(tk.Canvas):
    """The cells of a map (a scene, or a metatile frame as 2x2), editable with the host's brush."""

    def __init__(self, master, app, ed):
        super().__init__(master, highlightthickness=0, bg=EMPTY, cursor='crosshair')
        self.app, self.ed, self.zi, self.last, self.pending = app, ed, None, None, False
        for b, n in ((0, 1), (1, 3)):
            self.bind('<ButtonPress-%d>' % n, lambda e, b=b: self.press(e, b))
            self.bind('<B%d-Motion>' % n, lambda e, b=b: self.drag(e, b))
        self.bind('<Motion>', self.hover)
        self.bind('<Leave>', lambda e: self.app.status(''))

    def size(self):
        rows = self.ed.rows()
        return (len(rows[0]) if rows else 0), len(rows)

    def redraw(self):
        z = self.ed.zoom()
        W, H, px = render_map(self.ed.rows(), self.ed.tiles(), self.ed.cell_colors())
        self.zi = ZImage(W, H, z, px)
        self.delete('all')
        self.create_image(0, 0, anchor='nw', image=self.zi.img)
        self.configure(width=W * z, height=H * z)
        self.overlay()

    def update_tile(self, t):
        if not self.zi:
            return
        ts, cols = self.ed.tiles(), self.ed.cell_colors()
        for cy, row in enumerate(self.ed.rows()):
            for cx, c in enumerate(row):
                if c[0] == t:
                    self.zi.put(cx * 8, cy * 8, 8, 8, cell_px(c, ts, cols))

    def overlay(self):
        self.delete('ov')
        z8, (w, h), rows = 8 * self.ed.zoom(), self.size(), self.ed.rows()
        if self.ed.grid_on.get():
            for x in range(1, w):
                self.create_line(x * z8, 0, x * z8, h * z8, fill=GRID, tags='ov')
            for y in range(1, h):
                self.create_line(0, y * z8, w * z8, y * z8, fill=GRID, tags='ov')
        if self.ed.uses_on.get():
            t = self.ed.panel.sel
            for cy, row in enumerate(rows):
                for cx, c in enumerate(row):
                    if c[0] == t:
                        self.create_rectangle(cx * z8 + 1, cy * z8 + 1, (cx + 1) * z8 - 1, (cy + 1) * z8 - 1, outline=USE, tags='ov')
        cur = self.ed.cur
        if cur and 0 <= cur[0] < w and 0 <= cur[1] < h:
            self.create_rectangle(cur[0] * z8, cur[1] * z8, (cur[0] + 1) * z8, (cur[1] + 1) * z8, outline=SEL, width=2, tags='ov')

    def cell_at(self, e):
        z8, (w, h) = 8 * self.ed.zoom(), self.size()
        cx, cy = e.x // z8, e.y // z8
        return (cx, cy) if 0 <= cx < w and 0 <= cy < h else None

    def press(self, e, b):
        self.focus_set()
        self.last, self.pending = None, True
        if self.ed.mode.get() == 'tiles' and b == 1:
            pos = self.cell_at(e)
            if pos:
                self.ed.pick(*pos)
            return
        self.drag(e, b)

    def touch(self):
        if self.pending:
            self.app.hist.checkpoint(*self.ed.docs())
            self.pending = False

    def drag(self, e, b):
        rows, ts = self.ed.rows(), self.ed.tiles()
        if self.ed.mode.get() == 'tiles':
            pos = self.cell_at(e)
            if b != 0 or not pos or pos == self.last:
                return
            self.last = self.ed.cur = self.ed.st['cell'] = pos
            c, (t, a) = rows[pos[1]][pos[0]], self.ed.brush()
            if 0 <= t < len(ts) and [t, a] != c[:2]:
                self.touch()
                c[0], c[1] = t, a
                self.zi.put(pos[0] * 8, pos[1] * 8, 8, 8, cell_px(c, ts, self.ed.cell_colors()))
                self.ed.cells_changed()
            self.overlay()
            return
        z, (w, h) = self.ed.zoom(), self.size()
        p = (e.x // z, e.y // z)
        pts, self.last = (line(self.last, p) if self.last else [p]), p
        v, hit = self.app.pen[b], set()
        for x, y in pts:
            cx, cy = x // 8, y // 8
            if not (0 <= cx < w and 0 <= cy < h):
                continue
            c = rows[cy][cx]
            if not 0 <= c[0] < len(ts):
                continue
            sx, sy = (7 - x % 8 if c[1] & FLIP_X else x % 8), (7 - y % 8 if c[1] & FLIP_Y else y % 8)
            tile = ts[c[0]]
            if tile[sy * 8 + sx] != v:
                self.touch()
                tile[sy * 8 + sx] = v
                hit.add(c[0])
        for t in hit:
            self.ed.panel.pixels(t)

    def hover(self, e):
        pos = self.cell_at(e)
        if not pos:
            return
        c = self.ed.rows()[pos[1]][pos[0]]
        a = c[1]
        flips = ' '.join(n for n, f in (('flip X', FLIP_X), ('flip Y', FLIP_Y), ('priority', PRIORITY)) if a & f)
        self.app.status('cell %d,%d   tile %d   palette %d   %s' % (pos[0], pos[1], c[0], a & 7, flips))


class CellEditor(Editor):
    """Shared by the scene and metatile editors: the cells, a brush, and the tile panel."""

    def __init__(self, master, app, loc, owner, kind, palette_doc, zoom, cells_doc=None):
        super().__init__(master, app, loc)
        z, st = app.z, self.st
        self.owner, self.kind, self.doc = owner, kind, palette_doc
        self.cells_doc = owner if cells_doc is None else cells_doc
        self.mode = tk.StringVar(value=st.get('mode', 'tiles'))
        self.grid_on = tk.BooleanVar(value=st.get('grid', False))
        self.uses_on = tk.BooleanVar(value=st.get('uses', True))
        self.bfx, self.bfy, self.bpri = tk.BooleanVar(), tk.BooleanVar(), tk.BooleanVar()
        self.bpal = tk.StringVar(value='0')
        self.zoom_var = tk.StringVar(value=str(st.get('zoom', app.z(zoom))))
        self.cur = st.get('cell')
        self.header = ttk.Frame(self)
        self.header.grid(row=0, column=0, columnspan=2, sticky='ew', pady=(0, z(8)))
        self.left = ttk.Frame(self)
        self.left.grid(row=1, column=0, sticky='nsew')
        right = ttk.Frame(self)
        right.grid(row=1, column=1, sticky='ns', padx=(z(14), 0))
        self.columnconfigure(0, weight=1)
        self.rowconfigure(1, weight=1)
        bar = ttk.Frame(self.left)
        bar.pack(fill='x')
        ttk.Radiobutton(bar, text='Place tiles', variable=self.mode, value='tiles', command=self.ui_changed).pack(side='left')
        ttk.Radiobutton(bar, text='Paint pixels', variable=self.mode, value='pixels', command=self.ui_changed).pack(side='left', padx=(z(6), z(18)))
        ttk.Checkbutton(bar, text='Grid', variable=self.grid_on, command=self.ui_changed).pack(side='left')
        ttk.Checkbutton(bar, text='Show where the selected tile is used', variable=self.uses_on, command=self.ui_changed).pack(side='left', padx=z(8))
        ttk.Label(bar, text='Zoom').pack(side='left', padx=(z(10), 2))
        spin(bar, self.zoom_var, 1, 24, self.zoom_changed, width=3).pack(side='left')
        brush = ttk.Frame(self.left)
        brush.pack(fill='x', pady=z(8))
        self.heading(brush, 'Brush').pack(side='left')
        self.bcv = tk.Canvas(brush, width=8 * z(3), height=8 * z(3), highlightthickness=0, bg=EMPTY)
        self.bcv.pack(side='left', padx=z(8))
        attrs = []
        for txt, var in (('Flip X', self.bfx), ('Flip Y', self.bfy)):
            attrs.append(ttk.Checkbutton(brush, text=txt, variable=var, command=self.draw_brush))
            attrs[-1].pack(side='left')
        pal = ttk.Label(brush, text='Palette')
        pal.pack(side='left', padx=(z(8), 2))
        attrs.append(spin(brush, self.bpal, 0, 7, self.draw_brush, width=2))
        attrs[-1].pack(side='left')
        attrs.append(ttk.Checkbutton(brush, text='Priority', variable=self.bpri, command=self.draw_brush))
        attrs[-1].pack(side='left', padx=z(8))
        if app.proj.dmg:        # a DMG cell holds the tile index and nothing else
            for wdg in attrs:
                wdg.state(['disabled'])
            pal.config(foreground=DIM)
            ttk.Label(brush, text='a DMG cell is the tile alone', foreground=DIM).pack(side='left', padx=z(8))
        ttk.Button(brush, text='Give the cell its own tile', command=self.own_tile).pack(side='left', padx=z(8))
        self.slot_boxes = []
        if not app.proj.dmg:    # what each background palette number is shown as (the game binds the real ones)
            sf = ttk.Frame(self.left)
            sf.pack(fill='x', pady=(0, z(8)))
            self.heading(sf, 'Palettes shown as').grid(row=0, column=0, rowspan=2, sticky='w')
            names = bg_slots(palette_doc)
            for k in range(BG_SLOTS):
                ttk.Label(sf, text=str(k)).grid(row=k // 4, column=1 + 2 * (k % 4), padx=(z(10), 2))
                box = ttk.Combobox(sf, state='readonly', width=12, values=[AS_PREVIEW] + app.proj.palette_names())
                box.set(names[k] or AS_PREVIEW)
                box.bind('<<ComboboxSelected>>', lambda e, k=k: self.slot_chosen(k))
                box.grid(row=k // 4, column=2 + 2 * (k % 4), pady=1)
                self.slot_boxes.append(box)
        self.body = ttk.Frame(self.left)
        self.body.pack(fill='both', expand=True)
        self.panel = TilePanel(right, app, self, owner, kind, palette_doc, cols=16, zoom=3, rows=9)
        self.panel.pack(fill='both', expand=True)

    def start(self):
        self.canvas.redraw()
        self.panel.select(self.st.get('tile', 0))

    def tiles(self):
        return self.owner[self.kind]

    def docs(self):
        """What an edit here may change, for undo: the tiles' owner and the document holding the cells."""
        return [self.owner] + ([self.cells_doc] if self.cells_doc is not self.owner else [])

    def colors(self):
        return pal_cols(self.app.proj, self.doc.get('preview', ''))

    tile_colors = colors

    def cell_colors(self):
        """The 8 background ramps, one for each palette number a cell can hold."""
        return bg_ramps(self.app.proj, self.doc)

    def slot_chosen(self, k):
        names, v = bg_slots(self.doc), self.slot_boxes[k].get()
        v = '' if v == AS_PREVIEW else v
        if v == names[k]:
            return
        self.app.hist.checkpoint(self.doc)
        names[k] = v
        if any(names):
            self.doc['bg_palettes'] = names
        else:
            self.doc.pop('bg_palettes', None)    # all following the preview: the file is as it was
        self.recolor()

    def zoom(self):
        return get_int(self.zoom_var, 1, 24, 3)

    def brush(self):
        a = get_int(self.bpal, 0, 7, 0) | (FLIP_X if self.bfx.get() else 0) | (FLIP_Y if self.bfy.get() else 0) | \
            (PRIORITY if self.bpri.get() else 0)
        return self.panel.sel, a

    def draw_brush(self):
        self.bcv.delete('all')
        t, a = self.brush()
        ts = self.tiles()
        if 0 <= t < len(ts):
            self.bzi = ZImage(8, 8, self.app.z(3), cell_px([t, a], ts, self.cell_colors()))
            self.bcv.create_image(0, 0, anchor='nw', image=self.bzi.img)

    def pick(self, cx, cy):
        c = self.rows()[cy][cx]
        self.bfx.set(bool(c[1] & FLIP_X))
        self.bfy.set(bool(c[1] & FLIP_Y))
        self.bpri.set(bool(c[1] & PRIORITY))
        self.bpal.set(str(c[1] & 7))
        self.cur = self.st['cell'] = (cx, cy)
        self.panel.select(c[0])

    def tile_selected(self, i):
        self.st['tile'] = i
        self.canvas.overlay()
        self.draw_brush()

    def pixels_changed(self, t):
        self.canvas.update_tile(t)
        self.draw_brush()
        self.after_edit()

    def tiles_changed(self):
        self.canvas.redraw()
        self.draw_brush()
        self.after_edit()

    def cells_changed(self):
        self.after_edit()

    def recolor(self):
        self.panel.recolor()
        self.canvas.redraw()
        self.draw_brush()
        self.after_edit()

    def after_edit(self):
        pass

    def ui_changed(self):
        self.st.update(mode=self.mode.get(), grid=self.grid_on.get(), uses=self.uses_on.get())
        self.canvas.overlay()

    def zoom_changed(self):
        self.st['zoom'] = self.zoom()
        self.canvas.redraw()

    def own_tile(self):
        rows, ts = self.rows(), self.tiles()
        if not self.cur or not (0 <= self.cur[1] < len(rows) and 0 <= self.cur[0] < len(rows[0])):
            messagebox.showinfo('Own tile', 'Pick a cell first: right click it in Place tiles mode.')
            return
        c = rows[self.cur[1]][self.cur[0]]
        if not 0 <= c[0] < len(ts):
            return
        uses = len(tile_uses(self.app.proj, self.owner, self.kind, c[0]))
        if uses <= 1 and not c[1] & (FLIP_X | FLIP_Y):
            messagebox.showinfo('Own tile', 'This cell is already the only user of tile %d.' % c[0])
            return
        self.app.hist.checkpoint(*self.docs())
        ts.append(bytearray(tpx(ts[c[0]], c[1], x, y) for y in range(8) for x in range(8)))
        c[0], c[1] = len(ts) - 1, c[1] & ~(FLIP_X | FLIP_Y)
        self.panel.reload(select=c[0])
        self.canvas.redraw()
        self.after_edit()

    def on_key(self, e):
        k = e.keysym.lower()
        if k in ('x', 'y'):
            if self.app.proj.dmg:       # no flip to turn on
                return True
            var = self.bfx if k == 'x' else self.bfy
            var.set(not var.get())
            self.draw_brush()
        elif k in ('t', 'p'):
            self.mode.set('tiles' if k == 't' else 'pixels')
            self.ui_changed()
        else:
            return False
        return True


class SceneEditor(CellEditor):
    def __init__(self, master, app, loc, i):
        scene = app.proj.scenes[i]
        super().__init__(master, app, loc, scene, 'tiles', scene, zoom=4)
        self.i, self.scene = i, scene
        z, h = app.z, self.header
        ops = scene_ops(app)
        self.heading(h, 'Scene').pack(side='left')
        for lab, key, width, fn in (('id', 'id', 12, lambda v: ops.rename(i, v, extra=[scene])),
                                    ('name', 'name', 30, lambda v: self.set_text('name', v)),
                                    ('when', 'when', 14, lambda v: self.set_text('when', v))):
            ttk.Label(h, text=lab).pack(side='left', padx=(z(10), 2))
            Field(h, scene[key], fn, width=width).pack(side='left')
        ops.buttons(h, i).pack(side='right')
        self.canvas = CellCanvas(self.body, app, self)
        self.canvas.pack(anchor='nw')
        ttk.Label(self.body, foreground=DIM, text='%dx%d tiles. Exported to %s/scenes.c as ART_SCENE_%s.' % (
            len(scene['map'][0]), len(scene['map']), app.proj.settings['export'], cid(scene['id']))).pack(anchor='w', pady=z(6))
        self.start()

    def rows(self):
        return self.scene['map']

    def set_text(self, key, v):
        self.app.hist.checkpoint(self.scene)
        self.scene[key] = v
        self.app.rebuild_tree()
        return None


class MetatileEditor(CellEditor):
    def __init__(self, master, app, loc, i):
        self.i, self.m = i, app.proj.metatiles[i]
        self.ts = app.proj.tileset(self.m['tiles'])
        self.fi = max(0, min(app.state.get(loc, {}).get('frame', 0), len(self.m['frames']) - 1))
        super().__init__(master, app, loc, self.ts, 'tiles', self.ts, zoom=12, cells_doc=self.m)
        z, h = app.z, self.header
        ops = metatile_ops(app)
        self.heading(h, 'Metatile ID %d' % i).pack(side='left')   # ART_MTID_<NAME>: its place in the list
        Field(h, self.m['name'], lambda v: ops.rename(i, v), width=20).pack(side='left', padx=z(8))
        tile_set_chooser(h, app, self.m, loc).pack(side='left', padx=(0, z(8)))
        ttk.Label(h, text='speed').pack(side='left')
        self.speed = tk.StringVar(value=str(self.m['speed']))
        spin(h, self.speed, 1, 255, self.speed_changed, width=4).pack(side='left', padx=(2, 2))
        ttk.Label(h, text='ticks (1/60 s) a frame', foreground=DIM).pack(side='left')
        ops.buttons(h, i).pack(side='right')
        fl = ttk.Frame(self.body)
        fl.pack(side='left', anchor='n', padx=(0, z(14)))
        self.heading(fl, 'Frames').pack(anchor='w')
        self.frames = tk.Listbox(fl, height=6, width=12, exportselection=False)
        self.frames.pack(anchor='w')
        self.frames.bind('<<ListboxSelect>>', self.frame_chosen)
        fb = ttk.Frame(fl)
        fb.pack(anchor='w')
        for k, (txt, fn) in enumerate((('Copy', self.frame_copy), ('Delete', self.frame_del),
                                       ('Up', lambda: self.frame_move(-1)), ('Down', lambda: self.frame_move(1)))):
            ttk.Button(fb, text=txt, width=7, command=fn).grid(row=k // 2, column=k % 2, padx=1, pady=1)
        self.canvas = CellCanvas(self.body, app, self)
        self.canvas.pack(side='left', anchor='n')
        an = ttk.Frame(self.body)
        an.pack(side='left', anchor='n', padx=z(14))
        self.heading(an, 'Animation').pack(anchor='w')
        self.anim = tk.Canvas(an, width=16 * z(4), height=16 * z(4), highlightthickness=0, bg=EMPTY)
        self.anim.pack(anchor='w', pady=z(4))
        self.anim_k = 0
        self.fill_frames()
        self.start()
        self.anim_tick()

    def rows(self):
        fr = self.m['frames'][self.fi]
        return [[fr[0], fr[1]], [fr[2], fr[3]]]

    def fill_frames(self):
        lb = self.frames
        lb.delete(0, 'end')
        for k in range(len(self.m['frames'])):
            lb.insert('end', 'frame %d' % k)
        lb.selection_set(self.fi)
        lb.see(self.fi)

    def show_frame(self, k):
        self.fi = self.st['frame'] = max(0, min(k, len(self.m['frames']) - 1))
        self.fill_frames()
        self.canvas.redraw()

    def frame_chosen(self, e=None):
        sel = self.frames.curselection()
        if sel and sel[0] != self.fi:
            self.show_frame(sel[0])

    def frame_copy(self):
        self.app.hist.checkpoint(self.m)
        self.m['frames'].insert(self.fi + 1, copy.deepcopy(self.m['frames'][self.fi]))
        self.show_frame(self.fi + 1)

    def frame_del(self):
        if len(self.m['frames']) > 1:
            self.app.hist.checkpoint(self.m)
            del self.m['frames'][self.fi]
            self.show_frame(self.fi)

    def frame_move(self, d):
        fr, j = self.m['frames'], self.fi + d
        if 0 <= j < len(fr):
            self.app.hist.checkpoint(self.m)
            fr[self.fi], fr[j] = fr[j], fr[self.fi]
            self.show_frame(j)

    def speed_changed(self):
        v = get_int(self.speed, 1, 255, self.m['speed'])
        if v != self.m['speed']:
            self.app.hist.checkpoint(self.m, merge=('speed', self.loc))
            self.m['speed'] = v

    def anim_tick(self):
        frames = self.m['frames']
        self.anim_k = (self.anim_k + 1) % len(frames)
        fr = frames[self.anim_k]
        W, H, px = render_map([[fr[0], fr[1]], [fr[2], fr[3]]], self.tiles(), self.cell_colors())
        self.azi = ZImage(W, H, self.app.z(4), px)
        self.anim.delete('all')
        self.anim.create_image(0, 0, anchor='nw', image=self.azi.img)
        self.later(max(16, int(self.m['speed'] * 1000 / 60)), self.anim_tick)


# ---------------------------------------------------------------- sprites
class SpriteEditor(Editor):
    def __init__(self, master, app, loc, i):
        super().__init__(master, app, loc)
        z, st = app.z, self.st
        self.i, self.s = i, app.proj.sprites[i]
        s = self.s
        self.ts = app.proj.tileset(s['tiles'])
        self.fi = max(0, min(st.get('frame', 0), len(s['frames']) - 1))
        self.part = st.get('part', -1)
        self.subpal = tk.StringVar(value=str(st.get('subpal', 0)))
        self.zoom_var = tk.StringVar(value=str(st.get('zoom', z(8))))
        self.fps = tk.StringVar(value=str(st.get('fps', 6)))
        self.outlines = tk.BooleanVar(value=st.get('outlines', True))
        self.drag, self.view, self.anim_k = None, None, 0
        ops = sprite_ops(app)

        h = ttk.Frame(self)
        h.grid(row=0, column=0, columnspan=3, sticky='ew', pady=(0, z(8)))
        self.heading(h, 'Sprite').pack(side='left')
        Field(h, s['name'], lambda v: ops.rename(i, v), width=18).pack(side='left', padx=z(8))
        tile_set_chooser(h, app, s, loc).pack(side='left', padx=(0, z(8)))
        ttk.Label(h, text='label').pack(side='left')
        Field(h, s.get('label', ''), self.set_label, width=22).pack(side='left', padx=z(4))
        ops.buttons(h, i).pack(side='right')

        left = ttk.Frame(self)
        left.grid(row=1, column=0, sticky='ns')
        self.heading(left, 'Frames').pack(anchor='w')
        self.frames = tk.Listbox(left, height=6, width=16, exportselection=False)
        self.frames.pack(anchor='w')
        self.frames.bind('<<ListboxSelect>>', self.frame_chosen)
        fb = ttk.Frame(left)
        fb.pack(anchor='w')
        for k, (txt, fn) in enumerate((('New', self.frame_new), ('Copy', self.frame_copy), ('Delete', self.frame_del),
                                       ('Up', lambda: self.frame_move(-1)), ('Down', lambda: self.frame_move(1)))):
            ttk.Button(fb, text=txt, width=7, command=fn).grid(row=k // 3, column=k % 3, padx=1, pady=1)
        self.heading(left, 'Animation').pack(anchor='w', pady=(z(12), 0))
        self.anim = tk.Canvas(left, highlightthickness=0, bg=EMPTY)
        self.anim.pack(anchor='w', pady=z(4))
        af = ttk.Frame(left)
        af.pack(anchor='w')
        spin(af, self.fps, 1, 60, lambda: self.st.update(fps=get_int(self.fps, 1, 60, 6)), width=3).pack(side='left')
        ttk.Label(af, text=' frames a second (preview only)').pack(side='left')
        self.heading(left, 'Bounding box').pack(anchor='w', pady=(z(12), 0))
        bf = ttk.Frame(left)
        bf.pack(anchor='w')
        self.boxv = [tk.StringVar(value=str(v)) for v in s['box']]
        for k, (lab, lo, hi) in enumerate((('w', 0, 255), ('h', 0, 255), ('x', -128, 127), ('y', -128, 127))):
            ttk.Label(bf, text=lab).grid(row=k // 2, column=(k % 2) * 2, padx=(z(4), 2))
            spin(bf, self.boxv[k], lo, hi, self.box_changed, width=5).grid(row=k // 2, column=(k % 2) * 2 + 1, pady=1)
        ttk.Button(left, text='Fit to frame 0', command=self.box_fit).pack(anchor='w', pady=z(4))
        ttk.Label(left, foreground=DIM, wraplength=z(190), justify='left', text=(
            'The red cross is the draw origin, the yellow dashes the box. Earlier parts are drawn on top.')).pack(anchor='w', pady=z(6))

        mid = ttk.Frame(self)
        mid.grid(row=1, column=1, sticky='nsew', padx=z(14))
        bar = ttk.Frame(mid)
        bar.pack(fill='x')
        ttk.Checkbutton(bar, text='Part outlines', variable=self.outlines, command=self.redraw).pack(side='left')
        ttk.Label(bar, text='Zoom').pack(side='left', padx=(z(12), 2))
        spin(bar, self.zoom_var, 1, 24, self.zoom_changed, width=3).pack(side='left')
        self.cv = tk.Canvas(mid, highlightthickness=0, bg=EMPTY, cursor='hand2')
        self.cv.pack(anchor='nw', pady=z(6))
        self.cv.bind('<ButtonPress-1>', self.press)
        self.cv.bind('<B1-Motion>', self.motion)
        self.cv.bind('<ButtonRelease-1>', self.release)
        self.cv.bind('<Motion>', self.hover)
        self.heading(mid, 'Parts').pack(anchor='w')
        pf = ttk.Frame(mid)
        pf.pack(fill='x')
        self.parts = tk.Listbox(pf, height=9, width=38, exportselection=False, font='TkFixedFont')
        self.parts.pack(side='left', anchor='n')
        self.parts.bind('<<ListboxSelect>>', self.part_chosen)
        pc = ttk.Frame(pf)
        pc.pack(side='left', anchor='n', padx=z(10))
        self.pfx, self.pfy, self.pbh, self.ppal = tk.BooleanVar(), tk.BooleanVar(), tk.BooleanVar(), tk.StringVar(value='0')
        for txt, var in (('Flip X', self.pfx), ('Flip Y', self.pfy), ('Behind background', self.pbh)):
            ttk.Checkbutton(pc, text=txt, variable=var, command=self.attr_changed).pack(anchor='w')
        pp = ttk.Frame(pc)
        pp.pack(anchor='w', pady=z(2))
        ttk.Label(pp, text='Sprite palette').pack(side='left')
        spin(pp, self.ppal, 0, pal_hi(app.proj, 7), self.attr_changed, width=2).pack(side='left', padx=z(4))
        pb = ttk.Frame(pc)
        pb.pack(anchor='w', pady=z(4))
        for k, (txt, fn) in enumerate((('Add', self.part_add), ('Use tile', self.part_use), ('Copy', self.part_copy),
                                       ('Delete', self.part_del), ('Raise', lambda: self.part_move(-1)), ('Lower', lambda: self.part_move(1)))):
            ttk.Button(pb, text=txt, width=8, command=fn).grid(row=k // 2, column=k % 2, padx=1, pady=1)

        right = ttk.Frame(self)
        right.grid(row=1, column=2, sticky='ns')
        sp = ttk.Frame(right)
        sp.pack(anchor='w')
        ttk.Label(sp, text='Tiles shown with sprite palette').pack(side='left')
        spin(sp, self.subpal, 0, pal_hi(app.proj, 3), self.subpal_changed, width=2).pack(side='left', padx=z(4))
        self.panel = TilePanel(right, app, self, self.ts, 'tiles', self.ts, cols=16, zoom=3, rows=8)
        self.panel.pack(fill='both', expand=True)
        self.columnconfigure(1, weight=1)
        self.rowconfigure(1, weight=1)

        self.fill_frames()
        self.panel.select(st.get('tile', 0))
        self.select_part(self.part)
        self.anim_tick()

    # ---- model
    def frame(self):
        return self.s['frames'][self.fi]

    def base(self):
        return pal_cols(self.app.proj, self.ts.get('preview', ''))

    def pals(self):
        return sprite_palettes(self.app.proj, self.ts.get('preview', ''))

    def tile_colors(self):
        return self.pals()[get_int(self.subpal, 0, 3, 0) % len(self.pals())]

    def set_label(self, v):
        self.app.hist.checkpoint(self.s)
        if v.strip():
            self.s['label'] = v.strip()
        else:
            self.s.pop('label', None)
        return None

    # ---- lists
    def fill_frames(self):
        lb = self.frames
        lb.delete(0, 'end')
        for k, fr in enumerate(self.s['frames']):
            lb.insert('end', '%d   %d part%s' % (k, len(fr), '' if len(fr) == 1 else 's'))
        lb.selection_set(self.fi)
        lb.see(self.fi)

    @staticmethod
    def part_text(k, p):
        a = p[3]
        return '%2d  %+4d,%+4d  tile %3d  pal %d%s%s%s' % (k, p[0], p[1], p[2], a & 7, '  X' if a & FLIP_X else '',
                                                           '  Y' if a & FLIP_Y else '', '  behind' if a & PRIORITY else '')

    def fill_parts(self):
        lb = self.parts
        lb.delete(0, 'end')
        for k, p in enumerate(self.frame()):
            lb.insert('end', self.part_text(k, p))
        if 0 <= self.part < len(self.frame()):
            lb.selection_set(self.part)
            lb.see(self.part)

    def update_part_row(self):
        if 0 <= self.part < len(self.frame()):
            self.parts.delete(self.part)
            self.parts.insert(self.part, self.part_text(self.part, self.frame()[self.part]))
            self.parts.selection_set(self.part)

    def select_part(self, k, from_list=False):
        fr = self.frame()
        self.part = self.st['part'] = k if 0 <= k < len(fr) else -1
        if not from_list:
            self.fill_parts()
        if self.part >= 0:
            a = fr[self.part][3]
            self.pfx.set(bool(a & FLIP_X))
            self.pfy.set(bool(a & FLIP_Y))
            self.pbh.set(bool(a & PRIORITY))
            self.ppal.set(str(a & pal_hi(self.app.proj, 7)))
            if (a & pal_hi(self.app.proj, 3)) != get_int(self.subpal, 0, 3, 0):
                self.subpal.set(str(a & pal_hi(self.app.proj, 3)))
                self.subpal_changed()
            self.panel.select(fr[self.part][2])
        self.redraw()

    def part_chosen(self, e=None):
        sel = self.parts.curselection()
        if sel:
            self.select_part(sel[0], from_list=True)

    def frame_chosen(self, e=None):
        sel = self.frames.curselection()
        if sel and sel[0] != self.fi:
            self.show_frame(sel[0])

    def show_frame(self, k, part=-1):
        self.fi = self.st['frame'] = max(0, min(k, len(self.s['frames']) - 1))
        self.fill_frames()
        self.select_part(part)

    # ---- the canvas
    def zoom(self):
        return get_int(self.zoom_var, 1, 24, 8)

    def zoom_changed(self):
        self.st['zoom'] = self.zoom()
        self.redraw()

    def redraw(self):
        if self.drag is None or self.view is None:
            x0, y0, x1, y1 = sprite_bounds(self.s)
            self.view = (x0 - 8, y0 - 8, x1 + 8, y1 + 8)
        x0, y0, x1, y1 = self.view
        w, h, z = x1 - x0, y1 - y0, self.zoom()
        self.zi = ZImage(w, h, z, render_sprite(self.frame(), self.ts['tiles'], self.pals(), x0, y0, w, h))
        cv = self.cv
        cv.delete('all')
        cv.create_image(0, 0, anchor='nw', image=self.zi.img)
        cv.configure(width=w * z, height=h * z)

        def X(v):
            return (v - x0) * z

        def Y(v):
            return (v - y0) * z
        bw, bh, bx, by = self.s['box']
        cv.create_rectangle(X(bx), Y(by), X(bx + bw), Y(by + bh), outline=BOX, dash=(4, 3))
        cv.create_line(X(0) - 3 * z, Y(0), X(0) + 3 * z, Y(0), fill=ORIGIN, width=2)
        cv.create_line(X(0), Y(0) - 3 * z, X(0), Y(0) + 3 * z, fill=ORIGIN, width=2)
        t = self.panel.sel
        for k, p in enumerate(self.frame()):
            if k != self.part and (self.outlines.get() or p[2] == t):
                cv.create_rectangle(X(p[0]), Y(p[1]), X(p[0] + 8) - 1, Y(p[1] + 8) - 1, outline=USE if p[2] == t else GRID)
        if 0 <= self.part < len(self.frame()):
            p = self.frame()[self.part]
            cv.create_rectangle(X(p[0]), Y(p[1]), X(p[0] + 8), Y(p[1] + 8), outline=SEL, width=2)

    def to_sprite(self, e):
        z = self.zoom()
        return self.view[0] + e.x // z, self.view[1] + e.y // z

    def part_at(self, x, y):
        ts, inside = self.ts['tiles'], None
        for k, p in enumerate(self.frame()):
            if p[0] <= x < p[0] + 8 and p[1] <= y < p[1] + 8:
                if 0 <= p[2] < len(ts) and tpx(ts[p[2]], p[3], x - p[0], y - p[1]):
                    return k
                if inside is None:
                    inside = k
        return inside

    def press(self, e):
        self.cv.focus_set()
        k = self.part_at(*self.to_sprite(e))
        self.select_part(-1 if k is None else k)
        if k is not None:
            p = self.frame()[k]
            self.drag = [e.x, e.y, p[0], p[1], False]

    def motion(self, e):
        if not self.drag or self.part < 0:
            return
        sx, sy, ox, oy, moved = self.drag
        z = self.zoom()
        nx = max(-128, min(127, ox + round((e.x - sx) / z)))
        ny = max(-128, min(127, oy + round((e.y - sy) / z)))
        p = self.frame()[self.part]
        if (nx, ny) != (p[0], p[1]):
            if not moved:
                self.app.hist.checkpoint(self.s)
                self.drag[4] = True
            p[0], p[1] = nx, ny
            self.redraw()
            self.update_part_row()

    def release(self, e):
        if self.drag:
            moved, self.drag = self.drag[4], None
            if moved:
                self.redraw()
                self.anim_draw()

    def hover(self, e):
        x, y = self.to_sprite(e)
        k = self.part_at(x, y)
        self.app.status('x %d, y %d from the origin%s' % (x, y, '' if k is None else '   part %d' % k))

    def on_key(self, e):
        if self.part < 0:
            return False
        step = 8 if e.state & 0x1 else 1
        moves = {'Left': (-step, 0), 'Right': (step, 0), 'Up': (0, -step), 'Down': (0, step)}
        if e.keysym in moves:
            dx, dy = moves[e.keysym]
            p = self.frame()[self.part]
            self.app.hist.checkpoint(self.s, merge=('nudge', self.loc, self.fi, self.part))
            p[0], p[1] = max(-128, min(127, p[0] + dx)), max(-128, min(127, p[1] + dy))
            self.update_part_row()
            self.redraw()
            self.anim_draw()
        elif e.keysym in ('Delete', 'BackSpace'):
            self.part_del()
        elif e.keysym.lower() in ('x', 'y'):
            var = self.pfx if e.keysym.lower() == 'x' else self.pfy
            var.set(not var.get())
            self.attr_changed()
        else:
            return False
        return True

    # ---- parts
    def attr_changed(self):
        if self.part < 0:
            return
        p = self.frame()[self.part]
        a = get_int(self.ppal, 0, pal_hi(self.app.proj, 7), 0) | (FLIP_X if self.pfx.get() else 0) | \
            (FLIP_Y if self.pfy.get() else 0) | (PRIORITY if self.pbh.get() else 0)
        if a != p[3]:
            self.app.hist.checkpoint(self.s, merge=('attr', self.loc, self.fi, self.part))
            p[3] = a
            self.update_part_row()
            if (a & pal_hi(self.app.proj, 3)) != get_int(self.subpal, 0, 3, 0):
                self.subpal.set(str(a & pal_hi(self.app.proj, 3)))
                self.subpal_changed()
            self.redraw()
            self.anim_draw()

    def part_add(self):
        t = self.panel.sel
        if t < 0:
            return
        fr = self.frame()
        if 0 <= self.part < len(fr):
            x, y = fr[self.part][0] + 8, fr[self.part][1]
        else:
            x, y = self.s['box'][2], self.s['box'][3]
        self.app.hist.checkpoint(self.s)
        fr.insert(0, [x, y, t, get_int(self.subpal, 0, 3, 0)])
        self.parts_changed(0)

    def part_use(self):
        if 0 <= self.part < len(self.frame()) and self.panel.sel >= 0:
            self.app.hist.checkpoint(self.s)
            self.frame()[self.part][2] = self.panel.sel
            self.parts_changed(self.part)

    def part_copy(self):
        fr = self.frame()
        if 0 <= self.part < len(fr):
            p = list(fr[self.part])
            p[0] = min(127, p[0] + 8)
            self.app.hist.checkpoint(self.s)
            fr.insert(self.part, p)
            self.parts_changed(self.part)

    def part_del(self):
        fr = self.frame()
        if 0 <= self.part < len(fr):
            self.app.hist.checkpoint(self.s)
            del fr[self.part]
            self.parts_changed(min(self.part, len(fr) - 1))

    def part_move(self, d):
        fr, j = self.frame(), self.part + d
        if 0 <= self.part < len(fr) and 0 <= j < len(fr):
            self.app.hist.checkpoint(self.s)
            fr[self.part], fr[j] = fr[j], fr[self.part]
            self.parts_changed(j)

    def parts_changed(self, select):
        self.fill_frames()
        self.select_part(select)
        self.anim_draw()

    # ---- frames
    def frame_new(self):
        self.app.hist.checkpoint(self.s)
        self.s['frames'].insert(self.fi + 1, [])
        self.show_frame(self.fi + 1)

    def frame_copy(self):
        self.app.hist.checkpoint(self.s)
        self.s['frames'].insert(self.fi + 1, copy.deepcopy(self.frame()))
        self.show_frame(self.fi + 1)

    def frame_del(self):
        if len(self.s['frames']) > 1:
            self.app.hist.checkpoint(self.s)
            del self.s['frames'][self.fi]
            self.show_frame(self.fi)

    def frame_move(self, d):
        frs, j = self.s['frames'], self.fi + d
        if 0 <= j < len(frs):
            self.app.hist.checkpoint(self.s)
            frs[self.fi], frs[j] = frs[j], frs[self.fi]
            self.show_frame(j)

    # ---- box
    def box_changed(self):
        b = [get_int(self.boxv[0], 0, 255, 0), get_int(self.boxv[1], 0, 255, 0),
             get_int(self.boxv[2], -128, 127, 0), get_int(self.boxv[3], -128, 127, 0)]
        if b != self.s['box']:
            self.app.hist.checkpoint(self.s, merge=('box', self.loc))
            self.s['box'] = b
            self.redraw()

    def box_fit(self):
        fr = self.s['frames'][0]
        if fr:
            x0, y0 = min(p[0] for p in fr), min(p[1] for p in fr)
            x1, y1 = max(p[0] for p in fr) + 8, max(p[1] for p in fr) + 8
            for v, n in zip(self.boxv, (x1 - x0, y1 - y0, x0, y0)):
                v.set(str(n))
            self.box_changed()

    # ---- tile panel host
    def subpal_changed(self):
        self.st['subpal'] = get_int(self.subpal, 0, 3, 0)
        self.panel.recolor()

    def tile_selected(self, i):
        self.st['tile'] = i
        if self.view is not None:
            self.redraw()

    def pixels_changed(self, t):
        self.redraw()
        self.anim_draw()

    def tiles_changed(self):
        self.fill_parts()
        self.redraw()
        self.anim_draw()

    def recolor(self):
        self.panel.recolor()
        self.redraw()
        self.anim_draw()

    # ---- animation
    def anim_draw(self):
        frames = self.s['frames']
        x0, y0, x1, y1 = sprite_bounds(self.s)
        w, h, z = x1 - x0, y1 - y0, self.app.z(3)
        px = render_sprite(frames[self.anim_k % len(frames)], self.ts['tiles'], self.pals(), x0, y0, w, h)
        self.azi = ZImage(w, h, z, px)
        self.anim.delete('all')
        self.anim.create_image(0, 0, anchor='nw', image=self.azi.img)
        self.anim.configure(width=w * z, height=h * z)

    def anim_tick(self):
        self.anim_k = (self.anim_k + 1) % len(self.s['frames'])
        self.anim_draw()
        self.later(int(1000 / get_int(self.fps, 1, 60, 6)), self.anim_tick)


# ---------------------------------------------------------------- overviews
class Gallery(Editor):
    """Thumbnails; a click opens one."""

    def __init__(self, master, app, loc, title, items, new=None, note=''):
        super().__init__(master, app, loc)
        top = ttk.Frame(self)
        top.pack(fill='x')
        self.heading(top, title).pack(side='left')
        if new:
            ttk.Button(top, text='New', command=new).pack(side='right')
        if note:
            ttk.Label(self, text=note, foreground=DIM).pack(anchor='w', pady=(2, 0))
        f, self.cv = scrolled(self, bg=app.bg)
        f.pack(fill='both', expand=True, pady=app.z(6))
        self.items = [(lab, ZImage(w, h, z, px).img, l) for lab, w, h, px, z, l in items]
        self.cv.bind('<Configure>', self.layout)

    def layout(self, e=None):
        cv, z = self.cv, self.app.z
        cv.delete('all')
        W, pad = max(cv.winfo_width(), z(200)), z(12)
        x = y = pad
        rowh = 0
        for k, (lab, img, loc) in enumerate(self.items):
            w, h = max(img.width(), z(90)), img.height() + z(22)
            if x + w > W - pad and x > pad:
                x, y, rowh = pad, y + rowh + pad, 0
            tag = 'i%d' % k
            cv.create_image(x, y, anchor='nw', image=img, tags=tag)
            cv.create_text(x, y + img.height() + z(3), anchor='nw', text=lab, width=w, tags=tag)
            cv.tag_bind(tag, '<Button-1>', lambda e, l=loc: self.app.goto(l))
            cv.tag_bind(tag, '<Enter>', lambda e: cv.configure(cursor='hand2'))
            cv.tag_bind(tag, '<Leave>', lambda e: cv.configure(cursor=''))
            x, rowh = x + w + pad, max(rowh, h)
        cv.configure(scrollregion=(0, 0, W, y + rowh + pad))


def sprite_gallery(master, app, loc):
    proj, items = app.proj, []
    for i, s in enumerate(proj.sprites):
        fr = s['frames'][0]
        x0, y0, x1, y1 = sprite_bounds(s, [fr])
        px = render_sprite(fr, proj.set_tiles(s), sprite_palettes(proj, proj.set_preview(s)),
                           x0, y0, x1 - x0, y1 - y0)
        items.append((s['name'], x1 - x0, y1 - y0, px, app.z(3), 'sprite/%d' % i))
    return Gallery(master, app, loc, '%d sprites' % len(proj.sprites), items, new=lambda: sprite_ops(app).new(),
                   note='First frames, in their tile sets\' palettes. Click one to edit it.')


def metatile_gallery(master, app, loc):
    proj, items = app.proj, []
    for i, m in enumerate(proj.metatiles):
        fr = m['frames'][0]
        W, H, px = render_map([[fr[0], fr[1]], [fr[2], fr[3]]], proj.set_tiles(m),
                              bg_ramps(proj, proj.tileset(m.get('tiles')) or {}))
        items.append(('%d  %s' % (i, m['name']), W, H, px, app.z(3), 'mt/%d' % i))
    return Gallery(master, app, loc, '%d metatiles' % len(proj.metatiles), items,
                   new=lambda: metatile_ops(app).new(), note='16x16 background tiles, first frames. The number is its ID (ART_MTID_<NAME>): '
                        'its place in this list. Click one to edit it.')


def tileset_gallery(master, app, loc):
    proj, items = app.proj, []
    for i, t in enumerate(proj.tilesets):
        n = len(t['tiles'])
        w = max(1, min(16, n))
        rows = [[[k, 0] if k < n else [-1, 0] for k in range(r * w, r * w + w)] for r in range(max(1, (n + w - 1) // w))]
        W, H, px = render_map(rows, t['tiles'], pal_cols(proj, t.get('preview', '')))
        items.append(('%s (%d tiles)' % (t['name'], n), W, H, px, app.z(2), 'tiles/%d' % i))
    return Gallery(master, app, loc, '%d tile sets' % len(proj.tilesets), items, new=lambda: tileset_ops(app).new(),
                   note='Sprites and metatiles are drawn from a tile set each. Click one to edit it.')


def scene_gallery(master, app, loc):
    items = []
    for i, p in enumerate(app.proj.scenes):
        W, H, px = render_map(p['map'], p['tiles'], bg_ramps(app.proj, p))
        items.append(('%s (%d tiles)' % (p['id'], len(p['tiles'])), W, H, px, app.z(1), 'scene/%d' % i))
    return Gallery(master, app, loc, '%d scenes' % len(app.proj.scenes), items, new=lambda: scene_ops(app).new(),
                   note='The order here is ART_SCENES order. Click one to edit it.')


def font_gallery(master, app, loc):
    items = []
    for i, f in enumerate(app.proj.fonts):
        W, H, px = render_text(f, 'ABCDEFGHIJKLM\nabc 0123 !?', pal_cols(app.proj, f.get('preview', '')))
        items.append(('%s  (%dx%d tiles, %d characters)' % (f['name'], f['size'][0], f['size'][1], len(f['chars'])),
                      W, H, px, app.z(2 if max(f['size']) == 1 else 1), 'font/%d' % i))
    return Gallery(master, app, loc, '%d font%s' % (len(items), '' if len(items) == 1 else 's'), items,
                   new=lambda: font_ops(app).new(), note='The first font is also ART_FONT_*. Click one to edit it.')


class NoTileSet(Editor):
    """A sprite or metatile whose tile set does not exist: pick one."""

    def __init__(self, master, app, loc, x, what):
        super().__init__(master, app, loc)
        h = ttk.Frame(self)
        h.pack(fill='x')
        self.heading(h, '%s %s' % (what, x['name'])).pack(side='left')
        tile_set_chooser(h, app, x, loc).pack(side='left', padx=app.z(8))
        ttk.Label(self, foreground=DIM, text='Its tile set %r does not exist. Pick one to edit it (New > Tile set makes '
                  'one).' % x.get('tiles')).pack(anchor='w', pady=app.z(8))


def make_editor(master, app, loc):
    proj, parts = app.proj, loc.split('/')
    if loc == 'pal':
        return PaletteEditor(master, app, loc)
    if loc == 'schemes':
        return SchemeEditor(master, app, loc)
    if loc == 'fonts':
        return font_gallery(master, app, loc)
    if parts[0] == 'font':
        return FontEditor(master, app, loc, int(parts[1]))
    if loc == 'scenes':
        return scene_gallery(master, app, loc)
    if parts[0] == 'scene':
        return SceneEditor(master, app, loc, int(parts[1]))
    if loc == 'tiles':
        return tileset_gallery(master, app, loc)
    if parts[0] == 'tiles':
        return TileSetEditor(master, app, loc, int(parts[1]))
    if loc == 'sprites':
        return sprite_gallery(master, app, loc)
    if parts[0] == 'sprite':
        i = int(parts[1])
        if proj.tileset(proj.sprites[i].get('tiles')) is None:
            return NoTileSet(master, app, loc, proj.sprites[i], 'Sprite')
        return SpriteEditor(master, app, loc, i)
    if loc == 'mts':
        return metatile_gallery(master, app, loc)
    i = int(parts[1])
    if proj.tileset(proj.metatiles[i].get('tiles')) is None:
        return NoTileSet(master, app, loc, proj.metatiles[i], 'Metatile')
    return MetatileEditor(master, app, loc, i)


# ================================================================ the project's folder
def open_project(folder):
    """The art project in folder: (Project, False), or (Project, True) when there was none and a blank one
    was made, the folder too if it did not exist."""
    folder = Path(folder)
    if (folder / 'art.json').exists():
        return Project(folder), False
    if folder.exists() and not folder.is_dir():
        raise NotADirectoryError('%s is a file, not a folder' % folder)
    return Project.create(folder), True


class FolderDialog:
    """Asks for the art project's folder, typed or picked with Browse. wait() returns it (a Path) or None."""

    def __init__(self, root, initial, title='Art folder'):
        self.result = None
        w = self.w = tk.Toplevel(root)
        w.title(title)
        w.resizable(True, False)
        f = ttk.Frame(w, padding=12)
        f.pack(fill='both', expand=True)
        ttk.Label(f, text='The folder the art lives in: its JSON files are kept there. A folder that does not exist '
                  'yet is made, with a blank art project in it.', wraplength=560, justify='left'
                  ).grid(row=0, column=0, columnspan=2, sticky='w', pady=(0, 8))
        self.var = tk.StringVar(value=initial or '')
        self.entry = ttk.Entry(f, textvariable=self.var, width=70)
        self.entry.grid(row=1, column=0, sticky='we')
        ttk.Button(f, text='Browse...', command=self.browse).grid(row=1, column=1, padx=(6, 0))
        f.columnconfigure(0, weight=1)
        self.note = ttk.Label(f)
        self.note.grid(row=2, column=0, columnspan=2, sticky='w', pady=(6, 0))
        b = ttk.Frame(f)
        b.grid(row=3, column=0, columnspan=2, sticky='e', pady=(10, 0))
        ttk.Button(b, text='Open', command=self.ok, default='active').pack(side='left', padx=2)
        ttk.Button(b, text='Cancel', command=self.cancel).pack(side='left')
        self.entry.bind('<Return>', lambda e: self.ok())
        w.bind('<Escape>', lambda e: self.cancel())
        w.protocol('WM_DELETE_WINDOW', self.cancel)
        self.var.trace_add('write', lambda *a: self.describe())
        self.describe()
        self.entry.focus_set()
        self.entry.icursor('end')
        w.lift()     # in front, even of the terminal it was started from
        w.attributes('-topmost', True)
        w.after(300, lambda: w.winfo_exists() and w.attributes('-topmost', False))
        self.entry.focus_force()

    def folder(self):
        t = self.var.get().strip().strip('"')
        if not t:
            return None
        p = Path(os.path.expanduser(t))
        return p if p.is_absolute() else Path.cwd() / p

    def describe(self):
        """Says what Open will do with the folder typed."""
        p = self.folder()
        if p is None:
            text = 'Type a folder, or Browse to one.'
        elif (p / 'art.json').exists():
            text = 'Opens the art project there.'
        elif p.exists() and not p.is_dir():
            text = 'That is a file, not a folder.'
        elif p.exists():
            text = 'There is no art project there yet: Open makes a blank one in it.'
        else:
            text = 'That folder does not exist yet: Open makes it, with a blank art project in it.'
        self.note.config(text=text)
        return text

    def browse(self):
        p = self.folder()
        start = p if p and p.is_dir() else p.parent if p and p.parent.is_dir() else Path.cwd()
        d = filedialog.askdirectory(parent=self.w, initialdir=str(start), title='Art folder', mustexist=False)
        if d:
            self.var.set(str(Path(d)))

    def ok(self):
        p = self.folder()
        if p is None or (p.exists() and not p.is_dir()):
            self.w.bell()
            return
        self.result = p
        self.w.destroy()

    def cancel(self):
        self.w.destroy()

    def wait(self):
        self.w.wait_window()
        return self.result


# ================================================================ the window
class App:
    def __init__(self, root, assets):
        self.root, self.assets = root, Path(assets).resolve()
        self.proj = Project(self.assets)
        self.S = max(1.0, root.winfo_fpixels('1i') / 96.0)
        self.hist, self.dirty, self.pen, self.clip, self.state = History(self), False, [3, 0], None, {}
        self.editor, self.loc = None, None
        self.bg = ttk.Style(root).lookup('TFrame', 'background') or '#f0f0f0'
        self.bold = tkfont.nametofont('TkDefaultFont').copy()
        self.bold.configure(weight='bold')
        sw, sh = root.winfo_screenwidth(), root.winfo_screenheight()
        root.geometry('%dx%d' % (min(self.z(1500), int(sw * .92)), min(self.z(920), int(sh * .88))))
        self.make_menu()
        self.bar = ttk.Label(root, anchor='w', padding=(self.z(8), self.z(3)))
        self.bar.pack(fill='x', side='bottom')
        pw = ttk.PanedWindow(root, orient='horizontal')
        pw.pack(fill='both', expand=True)
        tf = ttk.Frame(pw)
        self.tree = ttk.Treeview(tf, show='tree', selectmode='browse')
        vs = ttk.Scrollbar(tf, orient='vertical', command=self.tree.yview)
        self.tree.configure(yscrollcommand=vs.set)
        self.tree.pack(side='left', fill='both', expand=True)
        vs.pack(side='right', fill='y')
        self.tree.column('#0', width=self.z(230))
        pw.add(tf, weight=0)
        self.body = ttk.Frame(pw, padding=self.z(10))
        pw.add(self.body, weight=1)
        self.tree.bind('<<TreeviewSelect>>', self.tree_select)
        self.tree.bind('<Delete>', self.delete_selected)   # the tree handles its own arrow keys
        for seq, fn in (('<Control-s>', self.save), ('<Control-e>', self.export), ('<Control-z>', self.undo),
                        ('<Control-y>', self.redo), ('<Control-Shift-Z>', self.redo), ('<Control-o>', self.open_folder)):
            root.bind_all(seq, lambda e, fn=fn: (fn(), 'break')[1])
        root.bind_all('<Key>', self.key)
        root.protocol('WM_DELETE_WINDOW', self.quit)
        self.title()
        self.rebuild_tree()
        self.open('pal')

    def z(self, n):
        return max(1, int(n * self.S + 0.5))

    def make_menu(self):
        m = tk.Menu(self.root)
        f = tk.Menu(m, tearoff=0)
        f.add_command(label='Open folder...', accelerator='Ctrl+O', command=self.open_folder)
        f.add_command(label='Import files...', command=self.import_files)
        f.add_command(label='Import folder...', command=self.import_folder)
        f.add_separator()
        f.add_command(label='Save', accelerator='Ctrl+S', command=self.save)
        f.add_command(label='Export C', accelerator='Ctrl+E', command=self.export)
        self.export_item = f.index('end')
        f.add_command(label='Export folder...', command=self.choose_export_dir)
        f.add_command(label='Check for problems', command=self.check)
        self.dmg_var = tk.BooleanVar(value=self.proj.dmg)
        f.add_checkbutton(label='DMG project (one slot, no cell attributes)', variable=self.dmg_var,
                          command=self.toggle_dmg)
        f.add_separator()
        self.file_menu = f
        self.show_file_menu()
        f.add_command(label='Reload from disk', command=self.reload)
        f.add_separator()
        f.add_command(label='Quit', command=self.quit)
        m.add_cascade(label='File', menu=f)
        e = tk.Menu(m, tearoff=0)
        e.add_command(label='Undo', accelerator='Ctrl+Z', command=self.undo)
        e.add_command(label='Redo', accelerator='Ctrl+Y', command=self.redo)
        m.add_cascade(label='Edit', menu=e)
        n = tk.Menu(m, tearoff=0)
        for item in (('Palette', 'palette'), ('Scheme (DMG)', 'scheme'), ('Font', 'font'),
                     ('Tile set', 'tileset'), None,
                     ('Sprite (from the open tile set)', 'sprite'), ('Metatile (from the open tile set)', 'metatile'),
                     ('Tile (in the open tile set)', 'tile'), None, ('Scene', 'scene')):
            if item is None:
                n.add_separator()
            else:
                n.add_command(label=item[0], command=lambda w=item[1]: self.new(w))
        m.add_cascade(label='New', menu=n)
        h = tk.Menu(m, tearoff=0)
        h.add_command(label='Keys', command=lambda: self.text_window('Keys', KEYS))
        m.add_cascade(label='Help', menu=h)
        self.root.config(menu=m)

    # ---- state
    def title(self):
        self.root.title('%sart - %s' % ('* ' if self.dirty else '', self.assets))

    def changed(self):
        if not self.dirty:
            self.dirty = True
            self.title()

    def status(self, text):
        self.bar.config(text=text)

    def commit_field(self):
        w = self.root.focus_get()
        if isinstance(w, Field):
            w.commit()

    # ---- navigation
    def nodes(self, parent=''):
        for i in self.tree.get_children(parent):
            yield i
            yield from self.nodes(i)

    def rebuild_tree(self):
        t, proj = self.tree, self.proj
        opened = {i for i in self.nodes() if t.item(i, 'open')}
        t.delete(*t.get_children())

        def add(parent, iid, text):
            t.insert(parent, 'end', iid, text=text, open=iid in opened)
        add('', 'pal', 'Palettes (%d)' % len(proj.palettes))
        if proj.dmg or proj.schemes:    # schemes are what a DMG game is shown in; a color game has none
            add('', 'schemes', 'Schemes (%d)' % (len(SCHEMES) + len(proj.schemes)))
        add('', 'fonts', 'Fonts (%d)' % len(proj.fonts))
        for i, f in enumerate(proj.fonts):
            add('fonts', 'font/%d' % i, f['name'])
        add('', 'tiles', 'Tile sets (%d)' % len(proj.tilesets))
        for i, ts in enumerate(proj.tilesets):
            add('tiles', 'tiles/%d' % i, '%s  (%d)' % (ts['name'], len(ts['tiles'])))
        add('', 'sprites', 'Sprites (%d)' % len(proj.sprites))
        for i, s in enumerate(proj.sprites):
            add('sprites', 'sprite/%d' % i, s['name'])
        add('', 'mts', 'Metatiles (%d)' % len(proj.metatiles))
        for i, m in enumerate(proj.metatiles):
            add('mts', 'mt/%d' % i, '%d  %s' % (i, m['name']))
        add('', 'scenes', 'Scenes (%d)' % len(proj.scenes))
        for i, p in enumerate(proj.scenes):
            add('scenes', 'scene/%d' % i, '%s  %s' % (p['id'], p['name']))
        if self.loc and t.exists(self.loc):
            t.selection_set(self.loc)
            t.see(self.loc)

    def existing(self, loc):
        p = loc.split('/')
        tries = [loc]
        up = {'scene': 'scenes', 'font': 'fonts', 'tiles': 'tiles', 'sprite': 'sprites', 'mt': 'mts'}
        if len(p) == 2 and p[0] in up:
            tries.append(up[p[0]])
        tries.append('pal')
        return next(x for x in tries if self.tree.exists(x))

    def tree_select(self, e=None):
        sel = self.tree.selection()
        if sel and sel[0] != self.loc:
            self.open(sel[0])

    def open(self, loc):
        loc = self.existing(loc)
        if self.editor is not None:
            self.editor.close()
            self.editor.destroy()
            self.editor = None
        self.loc = loc
        try:
            self.editor = make_editor(self.body, self, loc)
        except Exception:
            traceback.print_exc()
            self.editor = Editor(self.body, self, loc)
            ttk.Label(self.editor, text='This could not be opened:\n\n' + traceback.format_exc(), justify='left').pack(anchor='nw')
        self.editor.pack(fill='both', expand=True)
        if tuple(self.tree.selection()) != (loc,):
            self.tree.selection_set(loc)
        self.tree.see(loc)
        self.status('')

    def goto(self, loc):
        """Opens loc once the current event is done (the caller may be a widget that open() destroys)."""
        def go():
            self.rebuild_tree()
            self.open(loc)
        self.root.after_idle(go)

    # ---- keys
    def key(self, e):
        try:
            cls = e.widget.winfo_class()
        except (AttributeError, tk.TclError):
            return None
        if cls in TEXT_INPUTS or e.state & 0x4 or self.editor is None:
            return None
        if e.char and e.char in '0123':
            self.pen[0] = int(e.char)
            self.editor.pen_changed()
            return 'break'
        return 'break' if self.editor.on_key(e) or self.scroll_key(e) else None

    SCROLL = {'Up': (-2, 'units'), 'Down': (2, 'units'), 'Prior': (-1, 'pages'), 'Next': (1, 'pages')}

    def scroll_key(self, e):
        """What the arrow keys do when the open editor does not use them itself: Up / Down and
        Page Up / Page Down scroll its list, Home / End go to the ends. Returns whether they did."""
        cv = self.editor.scroller()
        if cv is None:
            return False
        if e.keysym in ('Home', 'End'):
            cv.yview_moveto(0.0 if e.keysym == 'Home' else 1.0)
        elif e.keysym in self.SCROLL:
            cv.yview_scroll(*self.SCROLL[e.keysym])
        else:
            return False
        return True

    def delete_selected(self, e=None):
        """Delete on the tree: removes the thing it highlights. On a group (Palettes, Fonts, ...) the
        open editor removes what it has selected instead, which is how a palette goes."""
        self.commit_field()
        sel = self.tree.selection()
        p = sel[0].split('/') if sel else []
        if len(p) == 2 and p[0] in TREE_OPS:
            TREE_OPS[p[0]](self).delete(int(p[1]))
        elif self.editor is not None:
            self.editor.delete_selected()
        return 'break'

    # ---- commands
    def new(self, what):
        """New > what: makes one and opens it. A sprite or metatile uses the open tile set (or the open
        sprite's or metatile's); a tile goes in the open tile set."""
        self.commit_field()
        proj = self.proj
        if what == 'palette':
            self.hist.checkpoint(proj.palettes)
            proj.palettes.append(new_palette(proj))
            self.state.setdefault('pal', {})['i'] = len(proj.palettes) - 1
            self.goto('pal')
        elif what == 'scheme':
            if not proj.dmg:
                messagebox.showinfo('New scheme', 'A scheme is what a DMG game\'s shades look like, and only '
                                                  'a DMG project exports them. Turn this one into a DMG project '
                                                  'with File > DMG project first.')
                return
            self.hist.checkpoint(proj.schemes)
            proj.schemes.append(new_scheme(proj))
            self.state.setdefault('schemes', {})['i'] = len(SCHEMES) + len(proj.schemes) - 1
            self.goto('schemes')
        elif what in ('font', 'tileset', 'scene', 'sprite', 'metatile'):
            {'font': font_ops, 'tileset': tileset_ops, 'scene': scene_ops, 'sprite': sprite_ops,
             'metatile': metatile_ops}[what](self).new()
        elif what == 'tile':
            panel = getattr(self.editor, 'panel', None)
            if panel is None or not panel.ops:
                messagebox.showinfo('New tile', 'Open a tile set, scene, sprite or metatile first. (A font\'s tiles '
                                    'follow its characters: add a character to its Characters list.)')
                return
            panel.op_new()

    def undo(self):
        self.commit_field()
        if self.hist.step(self.hist.undo, self.hist.redo):
            self.after_history('Undone')
        else:
            self.status('Nothing to undo')

    def redo(self):
        if self.hist.step(self.hist.redo, self.hist.undo):
            self.after_history('Redone')
        else:
            self.status('Nothing to redo')

    def after_history(self, what):
        self.dirty = True
        self.title()
        self.show_file_menu()
        loc = self.loc
        self.rebuild_tree()
        self.open(loc)
        self.status(what)

    def show_file_menu(self):
        """The File menu items that follow the project: where Export C writes it, and whether it is a
        DMG project."""
        self.file_menu.entryconfigure(self.export_item, label='Export C to %s' % self.proj.settings['export'])
        self.dmg_var.set(self.proj.dmg)

    def toggle_dmg(self):
        """Makes the project a DMG project, or a color one again (kept in art.json). None of the art
        changes: what the editor offers, what it shows and what Check for problems reports do, so the open
        editor is built again."""
        self.hist.checkpoint(self.proj.settings)
        if self.dmg_var.get():
            self.proj.settings['dmg'] = True
        else:
            self.proj.settings.pop('dmg', None)
        self.changed()
        loc = self.loc
        self.rebuild_tree()
        self.open(loc)
        self.status(('A DMG project: one 256-tile slot a layer group, cells with no attributes, two sprite '
                     'palettes. Check for problems lists what its art cannot do.' if self.proj.dmg else
                     'A color project: everything the console can do.') + ' Save to keep it.')

    def set_export_dir(self, path):
        """Makes the project export to path (kept in art.json, relative to the project)."""
        rel = rel_path(path, self.proj.root)
        if rel != self.proj.settings['export']:
            self.hist.checkpoint(self.proj.settings)
            self.proj.settings['export'] = rel
            self.show_file_menu()
        self.status('Export C goes to %s (%s). Save to keep it.' % (rel, self.proj.export_dir()))

    def choose_export_dir(self):
        path = filedialog.askdirectory(title='Where Export C writes the art', mustexist=False,
                                       initialdir=str(self.proj.export_dir() if self.proj.export_dir().exists() else self.proj.root))
        if path:
            self.set_export_dir(path)

    def save(self):
        self.commit_field()
        try:
            n = self.proj.save()
        except OSError as ex:
            messagebox.showerror('Not saved', str(ex))
            return False
        self.dirty = False
        self.title()
        self.status('Saved %s: %d file%s changed' % (self.assets.name, n, '' if n == 1 else 's'))
        return True

    def export(self):
        self.commit_field()
        bad, written, removed = export(self.proj)
        if bad:
            self.text_window('Not exported', 'The C was not written. Fix these first:\n\n' + '\n'.join(bad))
            return
        self.status('Exported to %s: %d file%s changed%s%s' % (
            self.proj.export_dir(), len(written), '' if len(written) == 1 else 's', ', removed ' + ' '.join(removed) if removed else '',
            '. The assets are not saved yet.' if self.dirty else ''))

    def check(self):
        self.commit_field()
        bad = check(self.proj)
        if bad:
            self.text_window('Problems', '\n'.join(bad))
        else:
            messagebox.showinfo('Check', 'No problems: the assets export cleanly.')

    def reload(self):
        if self.dirty and not messagebox.askyesno('Reload', 'Throw away the changes since the last save?'):
            return
        self.proj.load()
        self.hist.clear()
        self.dirty = False
        self.title()
        self.show_file_menu()
        loc = self.loc
        self.rebuild_tree()
        self.open(loc)
        self.status('Reloaded')

    def open_folder(self):
        """File > Open folder: another art project, or a new one in a folder typed or picked."""
        self.commit_field()
        if self.dirty:
            r = messagebox.askyesnocancel('Open folder', 'Save the changes to %s first?' % self.assets.name)
            if r is None or (r and not self.save()):
                return
        folder = FolderDialog(self.root, str(self.assets)).wait()
        if folder is not None:
            self.switch_to(folder)

    def import_files(self):
        """File > Import files: things' JSON files from anywhere, added to this project."""
        paths = filedialog.askopenfilenames(
            parent=self.root, title='Import palettes, fonts, tile sets, sprites, metatiles or scenes',
            filetypes=[('Art JSON', '*.json'), ('All files', '*.*')], initialdir=str(self.assets.parent))
        if paths:
            self.import_from(paths)

    def import_folder(self):
        """File > Import folder: an art project, or a folder of things' JSON files, added to this project."""
        d = filedialog.askdirectory(parent=self.root, title='Import an art project, or a folder of art JSON files',
                                    initialdir=str(self.assets.parent), mustexist=True)
        if d:
            self.import_from([d])

    def import_from(self, sources):
        """Adds the art in sources to the project (see plan_import and merge_import), as one undo step, and
        says what happened: in the status bar, and in a window when anything was renamed or went wrong."""
        self.commit_field()
        things, problems = plan_import(sources)
        added, reused = [], []
        if things:
            proj, was = self.proj, self.dirty
            self.hist.checkpoint(*(getattr(proj, attr) for attr, _, _ in THINGS.values()))
            added, reused, more = merge_import(proj, things)
            problems += more
            if not added:       # nothing changed: no undo step for it
                self.hist.undo.pop()
                self.dirty = was
                self.title()
        for kind, d, _, _ in things:    # open the first thing added, in the order picked (what came along is after)
            i = next((j for j, x in enumerate(getattr(self.proj, THINGS[kind][0])) if x is d), None)
            if i is not None:
                if kind == 'palette':
                    self.state.setdefault('pal', {})['i'] = i
                self.goto({'palette': 'pal', 'font': 'font/%d', 'tileset': 'tiles/%d', 'sprite': 'sprite/%d',
                           'metatile': 'mt/%d', 'scene': 'scene/%d'}[kind].replace('%d', str(i)))
                break
        msg = 'Imported %d thing%s%s' % (len(added), '' if len(added) == 1 else 's',
                                         ', with problems' if problems else '') if added else 'Nothing imported'
        self.root.after_idle(lambda: self.status(msg))     # after goto, which clears the status bar
        if problems or not added or any(n != old for _, n, old in added):
            self.text_window('Import', '\n'.join(import_report(added, reused, problems)))

    def switch_to(self, folder):
        """Puts the art project in folder in the window (making it, when there is none). False if it could not."""
        try:
            proj, made = open_project(folder)
        except (OSError, ValueError, KeyError, TypeError) as ex:
            messagebox.showerror('Not opened', 'The art in %s could not be opened:\n\n%s' % (folder, ex))
            return False
        if self.editor is not None:
            self.editor.close()
            self.editor.destroy()
            self.editor = None
        self.assets, self.proj = Path(folder).resolve(), proj
        self.hist.clear()
        self.state, self.loc, self.dirty = {}, None, False
        self.title()
        self.show_file_menu()
        self.rebuild_tree()
        self.open('pal')
        self.status('%s %s' % ('Made a blank art project in' if made else 'Opened', self.assets))
        return True

    def quit(self):
        self.commit_field()
        if self.dirty:
            r = messagebox.askyesnocancel('Quit', 'Save the changes to %s first?' % self.assets.name)
            if r is None or (r and not self.save()):
                return
        self.root.destroy()

    def text_window(self, title, text):
        w = tk.Toplevel(self.root)
        w.title(title)
        t = tk.Text(w, width=100, height=min(32, text.count('\n') + 3), wrap='word', font='TkFixedFont')
        t.insert('1.0', text)
        t.configure(state='disabled')
        t.pack(fill='both', expand=True, padx=self.z(8), pady=self.z(8))
        ttk.Button(w, text='Close', command=w.destroy).pack(pady=(0, self.z(8)))


# ================================================================ command line
def run_export(assets, out=None):
    proj = Project(assets)
    out = Path(out) if out else proj.export_dir()
    bad, written, removed = export(proj, out)
    if bad:
        print('not exported, the assets have problems:\n  ' + '\n  '.join(bad), file=sys.stderr)
        return 1
    print('exported %s to %s: %d file%s changed%s' % (assets, out, len(written), '' if len(written) == 1 else 's',
                                                      ', removed ' + ' '.join(removed) if removed else ''))
    return 0


def run_check(assets):
    proj = Project(assets)
    bad = check(proj)
    print('\n'.join(bad) if bad else 'no problems: %s exports cleanly%s'
          % (assets, ' as a DMG game' if proj.dmg else ''))
    return 1 if bad else 0


def run_new(assets, out=None, dmg=False):
    if (assets / 'art.json').exists():
        print('%s already has an art project (art.json); nothing was changed.' % assets, file=sys.stderr)
        return 1
    p = Project.create(assets, out, dmg)
    print('made a blank %sart project in %s: palettes grayscale and off, font main, exporting to %s. Open it in '
          'the editor to add to it.' % ('DMG ' if dmg else '', assets, p.export_dir()))
    return 0


def run_import(assets, sources):
    proj = Project(assets)
    things, problems = plan_import(sources)
    added, reused, more = merge_import(proj, things) if things else ([], [], [])
    print('\n'.join(import_report(added, reused, problems + more)))
    if added:
        proj.save()
        print('saved %s: imported %d thing%s' % (assets, len(added), '' if len(added) == 1 else 's'))
    return 0 if added and not problems + more else 1


def run_editor(assets=None):
    """The editor on the art project in the folder assets (made, with a blank project, if there is none).
    With no folder, the project's assets/."""
    if not hasattr(tk, 'Tk'):
        print('The editor needs Tk (tkinter), which this Python does not have.', file=sys.stderr)
        return 1
    if sys.platform == 'win32':
        try:
            import ctypes
            ctypes.windll.shcore.SetProcessDpiAwareness(1)
        except (AttributeError, OSError):
            pass
    root = tk.Tk()
    root.withdraw()
    if assets is None:
        assets = DEFAULT_ART
    try:
        made = open_project(assets)[1]
    except (OSError, ValueError, KeyError, TypeError) as ex:
        messagebox.showerror('Not opened', 'The art in %s could not be opened:\n\n%s' % (assets, ex))
        root.destroy()
        return 1
    root.deiconify()
    root.lift()     # in front of the terminal it was started from
    root.attributes('-topmost', True)
    root.after(300, lambda: root.winfo_exists() and root.attributes('-topmost', False))
    app = App(root, assets)
    if made:
        app.status('Made a blank art project in %s' % app.assets)
    root.mainloop()
    return 0


def main(argv):
    args = argv[1:]
    cmd = args.pop(0) if args and args[0] in ('export', 'check', 'new', 'import') else 'edit'
    dmg = cmd == 'new' and '--dmg' in args      # the one option, so it goes before the arguments are counted
    if dmg:
        args.remove('--dmg')
    if (len(args) < 2 if cmd == 'import' else len(args) > (2 if cmd in ('export', 'new') else 1)) or \
            any(a.startswith('-') for a in args):
        print(__doc__.split('\n\n')[2], file=sys.stderr)
        return 2
    if cmd == 'edit':
        return run_editor(Path(args[0]) if args else None)
    assets = Path(args[0]) if args else DEFAULT_ART
    out = Path(args[1]) if len(args) > 1 else None
    if cmd == 'new':
        return run_new(assets, out, dmg)
    if not (assets / 'art.json').exists():
        print('%s has no art project (art.json). Make a blank one with `new`, or open the folder in the editor.'
              % assets, file=sys.stderr)
        return 1
    if cmd == 'export':
        return run_export(assets, out)
    if cmd == 'import':
        return run_import(assets, args[1:])
    return run_check(assets)


if __name__ == '__main__':
    sys.exit(main(sys.argv))
