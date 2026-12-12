#!/usr/bin/env python3
"""auded: a folder of game audio (an audio project) - the editor, and the export to Roswell Color C data.

The audio project is the source of the game's music and sound effects: this edits, plays, checks and exports
it. By default it is the project's assets/ folder (the folder above tools/, shared with the art project,
whose files have other names), and it exports to data/audio/. Standard library only
(tkinter for the editor). It plays what it shows the way the console does: the preview is a copy of the
console's 4 channels, sample for sample.

    python tools/auded.py [audio dir]                      the editor
    python tools/auded.py export [audio dir] [C out dir]   export to C       default C out dir: the project's
    python tools/auded.py check [audio dir]                list the problems that would stop an export
    python tools/auded.py new [audio dir] [C out dir]      make a blank audio project there
    python tools/auded.py wav [audio dir] <tune> <file>    write a song or sound effect to a .wav file

The audio dir defaults to assets/. The editor opens the audio project in that folder; a folder that does
not exist yet is made, with a blank audio project in it. File > Open folder switches to another (typed, or
picked with Browse). Each project keeps where it exports to in audio.json, relative to the project:
"export" for the C files (a new one exports to data/audio beside it) and "include" for audio.h (inc beside it;
the C finds it on the include path, -Iinc). File > Export folder changes the C folder; a C out dir given
to `export` is used for that run only.
File > Save writes the project and File > Export C writes the C, the way `export` does.
Help > Keys lists the controls. export, check and wav need no display or Tk.

The layout of an audio project (all JSON, one file per thing; the lists in audio.json give the order):
  audio.json             {"waves", "instruments", "music", "sounds": [names], "export": the C folder,
                          "include": the audio.h folder}
  waves/<name>.json      {"name", "samples": 32 hex digits}: a shape the wave channel (CH3) plays
  instruments/<name>.json  an instrument (below)
  music/<name>.json      {"name", "speed", "loop", "rows": [row]}: a song
  sounds/<name>.json     {"name", "speed", "rows": [row]}: a sound effect; it plays once

  instrument  {"name", "type": "pulse" | "wave" | "noise", then the fields of its type:
                pulse:  "duty" 12|25|50|75, "volume" 0..15, "env_dir" "down"|"up", "env_pace" 0..7, "length" 0..64,
                        "sweep_pace" 0..7, "sweep_dir" "up"|"down", "sweep_shift" 0..7 (the sweep works on CH1 only)
                wave:   "wave" (a wave's name), "level" 100|50|25|0, "length" 0..256
                noise:  "width" 15|7, "volume", "env_dir", "env_pace", "length" 0..64}
              These are the console's rc_Voice fields (USAGE.md section 10). length 0 plays until stopped,
              n plays n/256 s; env_pace n changes the volume by 1 every n/64 s; sweep_pace n changes the
              period by period >> sweep_shift every n/128 s.
  speed       frames a row lasts (60 frames = 1 s), 1..60, may have a fraction: row r starts on frame
              round(r * speed). At 4 rows a beat that is 900 / speed BPM.
  loop        the row a song goes back to at its end, or null to stop there.
  row         4 cells, for CH1 (pulse with sweep), CH2 (pulse), CH3 (wave), CH4 (noise).
  cell        "" nothing new: the channel keeps doing what it was doing
              "off" stop the channel
              "C-4 lead 12"  play a note: note name, instrument (optional: the channel's last one) and
                             volume 0..15 (optional: the instrument's). Notes run C-0..B-8, A-4 = 440 Hz;
                             a sharp is "C#4". On CH3 the volume picks the wave level (0 mute, 1..5 25%,
                             6..11 50%, 12..15 100%). On CH4 the note picks the noise clock (the note's
                             frequency x 128, the nearest the console has).
              "~C-4"         slide: change the pitch of the note playing without restarting it (CH1..CH3).

Export: one rc_Music per song and per sound effect (USAGE.md section 12), and a small driver that plays
a song and sound effects together: a sound effect takes the channels it uses from the song until it ends.
In the C folder one file for each kind of thing, with every thing of that kind in it in the order audio.json
lists them: waves.c, music.c (the songs), sounds.c (the sound effects), and audio.c (the AUD_SONGS and
AUD_SFXS tables) and audio_driver.c; audio.h, in the include folder, declares them all. Every file is
written, even with nothing in it yet, so a build can list them. Files an earlier export wrote in another
layout (music/, sounds/ and waves/ in the C folder, a file a thing) are removed. Instruments are not
exported: their settings are in every note that uses them.
"""
import copy
import functools
import json
import math
import os
import re
import struct
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import types
import wave as wavefile
from pathlib import Path

try:
    import tkinter as tk
    from tkinter import messagebox, ttk
    from tkinter import font as tkfont
except ImportError:     # no Tk (a bare Linux Python): export, check and wav still work, the editor does not
    tk = ttk = types.SimpleNamespace(Frame=object, Canvas=object, Entry=object)

GENERATED = 'GENERATED by tools/auded.py'
OLD_GENERATED = ('GENERATED by tools/sounded.py',)       # what it wrote when it was called sounded.py
CHANNELS = ('CH1', 'CH2', 'CH3', 'CH4')
CH_TYPE = ('pulse', 'pulse', 'wave', 'noise')
TYPES = ('pulse', 'wave', 'noise')
DUTIES = (12, 25, 50, 75)                   # RC_DUTY_12 .. _75 are 0..3
LEVELS = (0, 100, 50, 25)                   # RC_WAVE_MUTE, _100, _50, _25 are 0..3
NOTE_NAMES = ('C-', 'C#', 'D-', 'D#', 'E-', 'F-', 'F#', 'G-', 'G#', 'A-', 'A#', 'B-')
NOTE_MAX = 8 * 12 + 11                      # B-8; C-0 is note 0, A-4 (440 Hz) is note 57
NOTE_RANGE = {'pulse': (24, 95), 'wave': (12, 83), 'noise': (0, 95)}   # C-2..B-7, C-1..B-6, C-0..B-7
NOISE_CLOCK_PER_HZ = 128
MAX_LENGTH = {'pulse': 64, 'wave': 256, 'noise': 64}
MAX_SPEED = 60
MAX_ROWS = 4096
BLANK_ROW = ['', '', '', '']
RESERVED_TUNES = ('COUNT',)                 # AUD_SONG_COUNT, AUD_SFX_COUNT
RATE = 44100                                # RC_AUDIO_RATE
FRAME_SAMPLES = 735                         # RC_AUDIO_FRAME_SAMPLES
NAME_RE = re.compile(r'^[A-Za-z][A-Za-z0-9_]*$')


def cid(s):
    """C identifier part from a name: offPink -> OFF_PINK."""
    s = re.sub(r'([a-z0-9])([A-Z])', r'\1_\2', s)
    return re.sub(r'^_|_$', '', re.sub(r'[^A-Za-z0-9]+', '_', s)).upper()


# ================================================================ paths
PROJECT_DIR = Path(__file__).resolve().parent.parent   # the game project: the folder above tools/
DEFAULT_AUDIO = PROJECT_DIR / 'assets'                 # the audio project when no folder is given
MUSIC_DIR, SOUNDS_DIR, WAVES_DIR = 'music', 'sounds', 'waves'   # the folders of songs, sound effects and waves
INDEX = 'audio.json'                                   # the project's root file


def default_export(root):
    """Where a project in root exports to when its audio.json does not say: data/audio beside root."""
    return Path(root).parent / 'data' / 'audio'


def default_include(root):
    """Where a project in root writes audio.h when its audio.json does not say: inc beside root."""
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


# ================================================================ JSON layout
def has_obj(v):
    return isinstance(v, dict) or (isinstance(v, list) and any(has_obj(x) for x in v))


def fmt(v, ind=0):
    """A container goes on one line when it holds no objects and fits in 160 columns (so a song is a row a
    line), so a save rewrites only what changed."""
    c = dumps(v)
    if not isinstance(v, (list, dict)) or not v or (not has_obj(v) and ind + len(c) <= 160):
        return c
    pad, end = ' ' * (ind + 2), '\n' + ' ' * ind
    if isinstance(v, list):
        return '[\n' + ',\n'.join(pad + fmt(x, ind + 2) for x in v) + end + ']'
    return '{\n' + ',\n'.join(pad + dumps(k) + ': ' + fmt(x, ind + 2) for k, x in v.items()) + end + '}'


def dumps(v):
    """Compact JSON, UTF-8, with the characters that do not show written as \\uNNNN."""
    return re.sub('[\x7f-\xa0\xad]', lambda m: '\\u%04x' % ord(m.group()),
                  json.dumps(v, separators=(',', ':'), ensure_ascii=False))


def write_text(path, text):
    """Writes text to path (by way of a temp file) unless it already holds it. True when it wrote."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists() and path.read_text(encoding='utf-8') == text:
        return False
    tmp = path.with_name(path.name + '.tmp')
    tmp.write_text(text, encoding='utf-8', newline='\n')
    os.replace(tmp, path)
    return True


# ================================================================ notes
def note_name(n):
    return NOTE_NAMES[n % 12] + str(n // 12)


def parse_note(s):
    """'C-4' / 'C#4' / 'c4' / 'Db4' -> note number, or None."""
    m = re.match(r'^([A-Ga-g])([-#b]?)(\d)$', s)
    if not m:
        return None
    n = 'C D EF G A B'.index(m.group(1).upper()) + {'': 0, '-': 0, '#': 1, 'b': -1}[m.group(2)] + 12 * int(m.group(3))
    return n if 0 <= n <= NOTE_MAX else None


def note_hz(n):
    return 440.0 * 2.0 ** ((n - 57) / 12.0)


def tone_period(n, kind):
    """The rc_Voice period that plays note n on a pulse (CH1, CH2) or the wave channel (CH3)."""
    top = 131072.0 if kind == 'pulse' else 65536.0
    return max(0, min(2047, int(round(2048 - top / note_hz(n)))))


def noise_clock(shift, divisor):
    return 262144.0 / ((divisor or 0.5) * 2 ** shift)


@functools.lru_cache(maxsize=None)
def noise_setting(n):
    """(noise_shift, noise_divisor) whose LFSR clock is nearest note n's frequency x 128."""
    want = math.log(note_hz(n) * NOISE_CLOCK_PER_HZ)
    return min(((s, d) for s in range(14) for d in range(8)), key=lambda sd: (abs(math.log(noise_clock(*sd)) - want), sd))


# ================================================================ cells
def parse_cell(text):
    """A cell's text -> None (empty), ('off',), ('note', n, inst or None, vol or None) or ('slide', n).
    Raises ValueError with the reason when it is not a cell."""
    t = text.split()
    if not t:
        return None
    if t[0].lower() == 'off':
        if len(t) > 1:
            raise ValueError('"off" takes nothing after it')
        return ('off',)
    if t[0].startswith('~'):
        n = parse_note(t[0][1:])
        if n is None or len(t) > 1:
            raise ValueError('a slide is ~ and a note, like ~C-4')
        return ('slide', n)
    n = parse_note(t[0])
    if n is None:
        raise ValueError('%r is not a note (C-0..B-8, like C-4 or F#3)' % t[0])
    inst = vol = None
    for x in t[1:]:
        if x.isdigit() and vol is None:
            vol = int(x)
            if vol > 15:
                raise ValueError('a volume is 0..15')
        elif NAME_RE.match(x) and inst is None and vol is None:
            inst = x
        else:
            raise ValueError('a note is followed by an instrument name and a volume, like C-4 lead 12')
    return ('note', n, inst, vol)


def cell_text(c):
    if c is None:
        return ''
    if c[0] == 'off':
        return 'off'
    if c[0] == 'slide':
        return '~' + note_name(c[1])
    return ' '.join([note_name(c[1])] + ([c[2]] if c[2] else []) + ([str(c[3])] if c[3] is not None else []))


def cell_or_none(text):
    try:
        return parse_cell(text)
    except ValueError:
        return None


# ================================================================ waves and instruments
WAVE_SHAPES = {
    'sine': [round(7.5 + 7.5 * math.sin(2 * math.pi * (i + 0.5) / 32)) for i in range(32)],
    'triangle': [i if i < 16 else 31 - i for i in range(32)],
    'saw': [i // 2 for i in range(32)],
    'square': [15] * 16 + [0] * 16,
}


def wave_text(samples):
    return ''.join('%x' % v for v in samples)


def wave_samples(text):
    return [int(c, 16) for c in text]


def wave_bytes(samples):
    return bytes(samples[i] << 4 | samples[i + 1] for i in range(0, 32, 2))


INST_FIELDS = {
    'pulse': ('duty', 'volume', 'env_dir', 'env_pace', 'length', 'sweep_pace', 'sweep_dir', 'sweep_shift'),
    'wave': ('wave', 'level', 'length'),
    'noise': ('width', 'volume', 'env_dir', 'env_pace', 'length'),
}
INST_DEFAULTS = {'duty': 50, 'volume': 15, 'env_dir': 'down', 'env_pace': 0, 'length': 0, 'sweep_pace': 0,
                 'sweep_dir': 'down', 'sweep_shift': 0, 'wave': '', 'level': 100, 'width': 15}


def blank_instrument(name, kind, wave=''):
    d = {'name': name, 'type': kind}
    for k in INST_FIELDS[kind]:
        d[k] = INST_DEFAULTS[k]
    if kind == 'wave':
        d['wave'] = wave
    return d


def norm_instrument(d):
    """The instrument with every field of its type, so the editor and the export can rely on them."""
    kind = d.get('type', 'pulse')
    out = {'name': d['name'], 'type': kind}
    for k in INST_FIELDS.get(kind, ()):
        out[k] = d.get(k, INST_DEFAULTS[k])
    out.update((k, v) for k, v in d.items() if k not in out and k not in INST_DEFAULTS)
    return out


def change_type(inst, kind, wave=''):
    """Turns inst into a kind instrument in place, keeping the fields both types have."""
    old = dict(inst)
    inst.clear()
    inst.update(blank_instrument(old['name'], kind, wave))
    for k in INST_FIELDS[kind]:
        if k in old and k != 'wave':
            inst[k] = old[k]


def wave_level_of(vol):
    """A cell volume on CH3 -> RC_WAVE_ level number (0 mute, 1 = 100%, 2 = 50%, 3 = 25%)."""
    return 0 if vol == 0 else 3 if vol <= 5 else 2 if vol <= 11 else 1


def voice(inst, n, vol, ch, wave_ok=True):
    """The rc_Voice (a dict of its nonzero fields, enum values as numbers) that plays note n with inst on
    channel ch (0..3), at cell volume vol (None: the instrument's)."""
    kind, v = inst['type'], {}

    def put(k, x):
        if x:
            v[k] = x
    put('length', inst['length'])
    if kind == 'wave':
        put('period', tone_period(n, 'wave'))
        put('wave_level', wave_level_of(vol) if vol is not None else LEVELS.index(inst['level']))
        return v
    put('volume', inst['volume'] if vol is None else vol)
    put('env_dir', 1 if inst['env_dir'] == 'up' else 0)
    put('env_pace', inst['env_pace'])
    if kind == 'pulse':
        put('period', tone_period(n, 'pulse'))
        put('duty', DUTIES.index(inst['duty']))
        if ch == 0 and inst['sweep_shift'] and inst['sweep_pace']:
            put('sweep_pace', inst['sweep_pace'])
            put('sweep_dir', 1 if inst['sweep_dir'] == 'down' else 0)
            put('sweep_shift', inst['sweep_shift'])
    else:
        s, d = noise_setting(n)
        put('noise_shift', s)
        put('noise_divisor', d)
        put('noise_width', 1 if inst['width'] == 7 else 0)
    return v


# ================================================================ the project
class Project:
    """An audio project in memory."""

    def __init__(self, root):
        self.root = Path(root)
        self.files = set()
        self.load()

    @classmethod
    def create(cls, root, out=None):
        """Writes a blank audio project to root (made if missing), which must not have one yet: a triangle
        wave, one instrument for each channel and an empty song. out is where it exports to (default:
        default_export). Returns it."""
        root = Path(root)
        if (root / INDEX).exists():
            raise FileExistsError('%s already has an audio project (audio.json)' % root)
        p = cls.__new__(cls)
        p.root, p.files = root, set()
        p.settings = {'export': rel_path(out or default_export(root), root),
                      'include': rel_path(default_include(root), root)}
        p.waves = [{'name': 'triangle', 'samples': wave_text(WAVE_SHAPES['triangle'])}]
        p.instruments = [blank_instrument('lead', 'pulse'), blank_instrument('bass', 'wave', 'triangle'),
                         dict(blank_instrument('drum', 'noise'), env_pace=1)]
        p.instruments[0]['duty'] = 25
        p.songs = [blank_tune('song', 8, 64, loop=0)]
        p.sfx = []
        p.save()
        return p

    def _read(self, rel):
        self.files.add(rel)
        with open(self.root / rel, encoding='utf-8') as f:
            return json.load(f)

    def load(self):
        self.files = set()
        idx = self._read(INDEX)
        self.settings = {'export': idx.get('export') or rel_path(default_export(self.root), self.root),
                         'include': idx.get('include') or rel_path(default_include(self.root), self.root)}
        self.waves = [self._read('%s/%s.json' % (WAVES_DIR, n)) for n in idx.get('waves', [])]
        self.instruments = [norm_instrument(self._read('instruments/%s.json' % n)) for n in idx.get('instruments', [])]
        self.songs = [self._tune('%s/%s.json' % (MUSIC_DIR, n), True) for n in idx.get('music', [])]
        self.sfx = [self._tune('%s/%s.json' % (SOUNDS_DIR, n), False) for n in idx.get('sounds', [])]

    def _tune(self, rel, song):
        d = self._read(rel)
        d.setdefault('speed', 8 if song else 1)
        d['rows'] = [list(r) + [''] * (4 - len(r)) for r in d.get('rows', [])]
        if song:
            d.setdefault('loop', 0)
        else:
            d.pop('loop', None)
        return d

    # ---- saving
    def documents(self):
        yield INDEX, {'waves': [w['name'] for w in self.waves], 'instruments': [x['name'] for x in self.instruments],
                      'music': [t['name'] for t in self.songs], 'sounds': [t['name'] for t in self.sfx],
                      'export': self.settings['export'], 'include': self.settings['include']}
        for w in self.waves:
            yield '%s/%s.json' % (WAVES_DIR, w['name']), w
        for x in self.instruments:
            yield 'instruments/%s.json' % x['name'], x
        for folder, tunes in ((MUSIC_DIR, self.songs), (SOUNDS_DIR, self.sfx)):
            for t in tunes:
                d = {k: t[k] for k in ('name', 'speed', 'loop') if k in t}
                d.update((k, v) for k, v in t.items() if k not in d and k != 'rows')
                d['rows'] = t['rows']
                yield '%s/%s.json' % (folder, t['name']), d

    def save(self):
        """Writes every file whose text changed, and removes the file of a thing that was renamed or
        deleted (only files this project loaded or saved)."""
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
            written += 1
        self.files = now
        return written

    def export_dir(self):
        """Where the C goes: the folder audio.json names, relative to the project."""
        return Path(os.path.normpath(self.root / self.settings['export']))

    def include_dir(self):
        """Where audio.h goes: the folder audio.json names in "include", relative to the project."""
        return Path(os.path.normpath(self.root / self.settings['include']))

    # ---- lookups
    def instrument(self, name):
        return next((i for i in self.instruments if i['name'] == name), None)

    def wave(self, name):
        return next((w for w in self.waves if w['name'] == name), None)

    def tunes(self):
        """(kind, tune) for every song and sound effect."""
        return [('song', t) for t in self.songs] + [('sfx', t) for t in self.sfx]


def blank_tune(name, speed, rows, loop=None):
    t = {'name': name, 'speed': speed}
    if loop is not None:
        t['loop'] = loop
    t['rows'] = [list(BLANK_ROW) for _ in range(rows)]
    return t


def instrument_users(proj, name):
    """[(tune, row, channel)] of every note that names instrument name."""
    out = []
    for _, t in proj.tunes():
        for r, row in enumerate(t['rows']):
            for ch, text in enumerate(row):
                c = cell_or_none(text)
                if c and c[0] == 'note' and c[2] == name:
                    out.append((t, r, ch))
    return out


def rename_instrument_uses(proj, old, new):
    for t, r, ch in instrument_users(proj, old):
        c = parse_cell(t['rows'][r][ch])
        t['rows'][r][ch] = cell_text((c[0], c[1], new, c[3]))


# ================================================================ tunes -> events
def row_frame(r, speed):
    return int(math.floor(r * speed + 0.5))


def tune_events(proj, tune, problems=None):
    """The rc_Music of a song or sound effect: (events, frame_count, loop_frame). An event is a dict:
    frame, ch (0..3), op ('play', 'stop', 'period' or 'wave'), and voice / value / wave (a name).
    Cells that cannot play are left out, and added to problems (a list), when given, as (row, channel, why)."""
    speed, rows = tune['speed'], tune['rows']
    loop = tune.get('loop')
    ev, last_inst, loaded = [], [None] * 4, None

    def bad(r, ch, why):
        if problems is not None:
            problems.append((r, ch, why))
    for r, row in enumerate(rows):
        f = row_frame(r, speed)
        if r == loop:
            loaded = None   # coming around again, the wave in Wave RAM may be a later one
        for ch in range(4):
            try:
                c = parse_cell(row[ch])
            except ValueError as ex:
                bad(r, ch, str(ex))
                continue
            if c is None:
                continue
            if c[0] == 'off':
                ev.append({'frame': f, 'ch': ch, 'op': 'stop'})
                continue
            kind = CH_TYPE[ch]
            lo, hi = NOTE_RANGE[kind]
            if not lo <= c[1] <= hi:
                bad(r, ch, '%s is out of range: %s plays %s..%s' % (note_name(c[1]), CHANNELS[ch], note_name(lo), note_name(hi)))
                continue
            if c[0] == 'slide':
                if ch == 3:
                    bad(r, ch, 'the noise channel cannot slide')
                else:
                    ev.append({'frame': f, 'ch': ch, 'op': 'period', 'value': tone_period(c[1], kind)})
                continue
            name = c[2] or last_inst[ch]
            inst = proj.instrument(name) if name else None
            if inst is None:
                bad(r, ch, 'no instrument %s' % name if name else 'the note has no instrument (and none came before it)')
                continue
            if inst['type'] != kind:
                bad(r, ch, '%s is a %s instrument; %s plays %s instruments' % (name, inst['type'], CHANNELS[ch], kind))
                continue
            last_inst[ch] = name
            if kind == 'wave':
                w = proj.wave(inst['wave'])
                if w is None:
                    bad(r, ch, 'instrument %s has no wave' % name)
                    continue
                if loaded != w['name']:
                    ev.append({'frame': f, 'ch': ch, 'op': 'wave', 'wave': w['name']})
                    loaded = w['name']
            ev.append({'frame': f, 'ch': ch, 'op': 'play', 'voice': voice(inst, c[1], c[3], ch)})
    frames = max(1, row_frame(len(rows), speed))
    lf = row_frame(loop, speed) if loop is not None and 0 <= loop < len(rows) else -1
    return ev, frames, lf


def channels_used(events):
    return sorted({e['ch'] for e in events})


# ================================================================ checks
def check(proj):
    """Everything that would stop an export, as a list of messages."""
    bad = []
    names = {}
    for kind, items in (('wave', proj.waves), ('instrument', proj.instruments), ('song', proj.songs),
                        ('sound effect', proj.sfx)):
        seen = {}
        for x in items:
            n = x.get('name', '')
            if not NAME_RE.match(n):
                bad.append('%s %r: a name is letters, digits and _, and starts with a letter' % (kind, n))
            elif cid(n) in seen:
                bad.append('%ss %s and %s have the same C name' % (kind, seen[cid(n)], n))
            seen[cid(n)] = n
        names[kind] = seen
    for w in proj.waves:
        if not re.match(r'^[0-9a-fA-F]{32}$', w.get('samples', '')):
            bad.append('wave %s: samples are 32 hex digits' % w['name'])
    for i in proj.instruments:
        n, kind = i['name'], i['type']
        if kind not in TYPES:
            bad.append('instrument %s: type is pulse, wave or noise' % n)
            continue

        def rng(k, lo, hi):
            v = i.get(k)
            if not isinstance(v, int) or isinstance(v, bool) or not lo <= v <= hi:
                bad.append('instrument %s: %s is %d..%d' % (n, k, lo, hi))
        rng('length', 0, MAX_LENGTH[kind])
        if kind != 'wave':
            rng('volume', 0, 15)
            rng('env_pace', 0, 7)
            if i['env_dir'] not in ('down', 'up'):
                bad.append('instrument %s: env_dir is down or up' % n)
        if kind == 'pulse':
            if i['duty'] not in DUTIES:
                bad.append('instrument %s: duty is 12, 25, 50 or 75' % n)
            rng('sweep_pace', 0, 7)
            rng('sweep_shift', 0, 7)
            if i['sweep_dir'] not in ('down', 'up'):
                bad.append('instrument %s: sweep_dir is down or up' % n)
        if kind == 'wave':
            if i['level'] not in LEVELS:
                bad.append('instrument %s: level is 100, 50, 25 or 0' % n)
            if proj.wave(i['wave']) is None:
                bad.append('instrument %s: there is no wave %r' % (n, i['wave']))
        if kind == 'noise' and i['width'] not in (15, 7):
            bad.append('instrument %s: width is 15 or 7' % n)
    for kind, t in proj.tunes():
        what = 'song' if kind == 'song' else 'sound effect'
        if cid(t['name']) in RESERVED_TUNES:
            bad.append('%s %s: a %s cannot be called that, its C name would clash' % (what, t['name'], what))
        sp = t.get('speed')
        if not isinstance(sp, (int, float)) or isinstance(sp, bool) or not 1 <= sp <= MAX_SPEED:
            bad.append('%s %s: speed is 1..%d frames a row' % (what, t['name'], MAX_SPEED))
            continue
        if not t['rows']:
            bad.append('%s %s has no rows' % (what, t['name']))
        if len(t['rows']) > MAX_ROWS:
            bad.append('%s %s has more than %d rows' % (what, t['name'], MAX_ROWS))
        if kind == 'song' and t.get('loop') is not None and not (isinstance(t['loop'], int) and 0 <= t['loop'] < len(t['rows'])):
            bad.append('song %s: loop is a row number (0..%d) or null' % (t['name'], len(t['rows']) - 1))
        problems = []
        tune_events(proj, t, problems)
        bad += ['%s %s row %d %s: %s' % (what, t['name'], r, CHANNELS[ch], why) for r, ch, why in problems]
    return bad


# ================================================================ export C
def hx(v):
    return '0x%02x' % v


VOICE_ENUMS = {'env_dir': ('RC_ENV_DOWN', 'RC_ENV_UP'), 'duty': ('RC_DUTY_12', 'RC_DUTY_25', 'RC_DUTY_50', 'RC_DUTY_75'),
               'sweep_dir': ('RC_SWEEP_UP', 'RC_SWEEP_DOWN'), 'wave_level': ('RC_WAVE_MUTE', 'RC_WAVE_100', 'RC_WAVE_50', 'RC_WAVE_25'),
               'noise_width': ('RC_NOISE_15BIT', 'RC_NOISE_7BIT')}
VOICE_ORDER = ('period', 'length', 'volume', 'env_dir', 'env_pace', 'duty', 'sweep_pace', 'sweep_dir', 'sweep_shift',
               'wave_level', 'noise_width', 'noise_shift', 'noise_divisor')


def voice_c(v):
    parts = []
    for k in VOICE_ORDER:
        if v.get(k):
            parts.append('.%s = %s' % (k.title().replace('_', ''), VOICE_ENUMS[k][v[k]] if k in VOICE_ENUMS else v[k]))
    return '{ %s }' % ', '.join(parts) if parts else '{ 0 }'


def event_c(e):
    head = '.Frame = %d, .Channel = RC_%s, ' % (e['frame'], CHANNELS[e['ch']])
    if e['op'] == 'play':
        return '{ %s.Op = RC_MUSIC_PLAY, .Voice = %s }' % (head, voice_c(e['voice']))
    if e['op'] == 'stop':
        return '{ %s.Op = RC_MUSIC_STOP }' % head
    if e['op'] == 'period':
        return '{ %s.Op = RC_MUSIC_PERIOD, .Value = %d }' % (head, e['value'])
    return '{ %s.Op = RC_MUSIC_WAVE, .Wave = AUD_WAVE_%s }' % (head, cid(e['wave']))


def c_comment(s):
    return s.replace('*/', '* /')


AUDIO_H_TOP = '''/* %s from %s - do not edit; edit the audio and export again.
 *
 * Songs and sound effects are rc_Music (USAGE.md section 12). Play them with the driver below, which
 * lets a sound effect take the channels it uses from the song until it ends:
 *
 *     aud_MusicPlay(&AUD_SONG_TITLE);   // in a frame function:
 *     aud_SfxPlay(&AUD_SFX_BLIP);
 *     aud_Update();                      // once every frame
 *
 * rc_MusicPlay() plays a song by itself too, but then sound effects are not kept apart from it, so
 * use one or the other. AUD_WAVE_<NAME> are the waves (16 bytes for rc_AudioWave).
 */
#ifndef AUDIO_H
#define AUDIO_H

#include "rc_dev.h"
'''

DRIVER_C = r'''/* %s - do not edit; it is written by every export.
 *
 * The audio driver: one song and up to 4 sound effects at a time. A sound effect owns the channels its
 * events use from the moment it starts until it ends, and the song's events on those channels are
 * skipped meanwhile; when the sound effect ends, those channels stop and the song takes them back at its
 * next note there. A sound effect started on a channel another one owns takes it from that one.
 * The song's wave is put back in Wave RAM before its next note on CH3 if a sound effect changed it.
 */
#include "audio.h"

#define AUD_SLOTS 4

typedef struct aud_Player {
    const rc_Music *m;
    uint32_t Next;      /* the next event to run */
    uint32_t Frame;     /* the frame to run next */
    unsigned Mask;      /* channels it plays: 1 << RC_CH1 .. 1 << RC_CH4 */
} aud_Player;

static aud_Player Music;
static aud_Player Sfx[AUD_SLOTS];
static const uint8_t *MusicWave;   /* the wave the song's CH3 notes want */
static const uint8_t *LoadedWave;  /* what is in Wave RAM, as far as the driver knows */

static unsigned SfxOwned(void)
{
    unsigned m = 0;
    for (int i = 0; i < AUD_SLOTS; i++)
        if (Sfx[i].m)
            m |= Sfx[i].Mask;
    return m;
}

static void LoadWave(const uint8_t *w)
{
    rc_AudioWave(w);
    LoadedWave = w;
}

static void Run(const rc_MusicEvent *e)
{
    switch (e->Op) {
    case RC_MUSIC_PLAY:   rc_AudioPlay(e->Channel, &e->Voice); break;
    case RC_MUSIC_STOP:   rc_AudioStop(e->Channel); break;
    case RC_MUSIC_PERIOD: rc_AudioPeriod(e->Channel, e->Value); break;
    case RC_MUSIC_PAN:    rc_AudioPan(e->Channel, e->Value); break;
    case RC_MUSIC_WAVE:   LoadWave(e->Wave); break;
    default: break;
    }
}

void aud_MusicPlay(const rc_Music *Song)
{
    aud_MusicStop();
    if (!Song || !Song->Events)
        return;
    Music.m = Song;
    Music.Next = Music.Frame = 0;
    Music.Mask = 0;
    for (uint32_t i = 0; i < Song->EventCount; i++)
        Music.Mask |= 1u << Song->Events[i].Channel;
    MusicWave = 0;
}

void aud_MusicStop(void)
{
    if (!Music.m)
        return;
    unsigned Keep = SfxOwned();
    for (int Ch = RC_CH1; Ch <= RC_CH4; Ch++)
        if ((Music.Mask >> Ch & 1) && !(Keep >> Ch & 1))
            rc_AudioStop(Ch);
    Music.m = 0;
}

bool aud_MusicPlaying(void)
{
    return Music.m != 0;
}

void aud_SfxPlay(const rc_Music *Effect)
{
    if (!Effect || !Effect->Events)
        return;
    unsigned Mask = 0;
    for (uint32_t i = 0; i < Effect->EventCount; i++)
        Mask |= 1u << Effect->Events[i].Channel;
    int Slot = 0;
    for (int i = 0; i < AUD_SLOTS; i++) {
        Sfx[i].Mask &= ~Mask;           /* the new one takes these channels */
        if (Sfx[i].m && !Sfx[i].Mask)
            Sfx[i].m = 0;
    }
    /* 4 channels and 4 slots: with the new one's channels taken, a slot is free */
    while (Slot < AUD_SLOTS - 1 && Sfx[Slot].m)
        Slot++;
    Sfx[Slot].m = Effect;
    Sfx[Slot].Next = Sfx[Slot].Frame = 0;
    Sfx[Slot].Mask = Mask;
}

void aud_SfxStop(void)
{
    for (int i = 0; i < AUD_SLOTS; i++) {
        if (!Sfx[i].m)
            continue;
        for (int Ch = RC_CH1; Ch <= RC_CH4; Ch++)
            if (Sfx[i].Mask >> Ch & 1)
                rc_AudioStop(Ch);
        Sfx[i].m = 0;
    }
}

bool aud_SfxPlaying(void)
{
    return SfxOwned() != 0;
}

void aud_Stop(void)
{
    aud_SfxStop();
    aud_MusicStop();
}

static void StepMusic(void)
{
    const rc_Music *m = Music.m;
    if (!m)
        return;
    if (Music.Frame >= m->FrameCount) {        /* the end: go back around, or stop */
        if (m->LoopFrame < 0 || (uint32_t)m->LoopFrame >= m->FrameCount) {
            aud_MusicStop();
            return;
        }
        Music.Frame = (uint32_t)m->LoopFrame;
        Music.Next = 0;
        while (Music.Next < m->EventCount && m->Events[Music.Next].Frame < Music.Frame)
            Music.Next++;
    }
    unsigned Owned = SfxOwned();
    while (Music.Next < m->EventCount && m->Events[Music.Next].Frame <= Music.Frame) {
        const rc_MusicEvent *e = &m->Events[Music.Next++];
        if (e->Op == RC_MUSIC_WAVE) {
            MusicWave = e->Wave;
            if (!(Owned >> RC_CH3 & 1))
                LoadWave(e->Wave);
        } else if (!(Owned >> e->Channel & 1)) {
            if (e->Channel == RC_CH3 && e->Op == RC_MUSIC_PLAY && MusicWave && LoadedWave != MusicWave)
                LoadWave(MusicWave);
            Run(e);
        }
    }
    Music.Frame++;
}

static void StepSfx(aud_Player *p)
{
    const rc_Music *m = p->m;
    if (p->Frame >= m->FrameCount) {           /* the end: give the channels back */
        for (int Ch = RC_CH1; Ch <= RC_CH4; Ch++)
            if (p->Mask >> Ch & 1)
                rc_AudioStop(Ch);
        p->m = 0;
        return;
    }
    while (p->Next < m->EventCount && m->Events[p->Next].Frame <= p->Frame) {
        const rc_MusicEvent *e = &m->Events[p->Next++];
        if (p->Mask >> e->Channel & 1)
            Run(e);
    }
    p->Frame++;
}

void aud_Update(void)
{
    StepMusic();
    for (int i = 0; i < AUD_SLOTS; i++)
        if (Sfx[i].m)
            StepSfx(&Sfx[i]);
}
'''

DRIVER_H = '''
/* The driver (audio_driver.c). Call aud_Update() once a frame, from the frame function. */
void aud_MusicPlay(const rc_Music *Song);   /* from its start, replacing the song playing; NULL stops */
void aud_MusicStop(void);                   /* stops the song and the channels it plays */
bool aud_MusicPlaying(void);                /* false once a song that does not loop has ended */
void aud_SfxPlay(const rc_Music *Effect);   /* starts a sound effect; it takes the channels it uses */
void aud_SfxStop(void);                     /* stops every sound effect */
bool aud_SfxPlaying(void);
void aud_Stop(void);                         /* stops everything */
void aud_Update(void);
'''


def proper(symbol):
    """The C name of something that is not exported constant data, from its UPPER_SNAKE_CASE symbol:
    the module prefix stays lowercase, the rest is ProperCase. ART_SCENE_OLD_MILL -> art_SceneOldMill."""
    head, *words = symbol.split('_')
    return head.lower() + '_' + ''.join(w.capitalize() for w in words)


def tune_c(proj, kind, t):
    events, frames, lf = tune_events(proj, t)
    sym = 'AUD_%s_%s' % ('SONG' if kind == 'song' else 'SFX', cid(t['name']))
    arr = proper(sym) + 'Events'
    loop = 'RC_MUSIC_NO_LOOP' if lf < 0 else str(lf)
    out = ['/* %s %s: %d rows of %s frame%s, %.2f s%s; channels %s */' % (
        'song' if kind == 'song' else 'sound effect', c_comment(t['name']), len(t['rows']), t['speed'],
        '' if t['speed'] == 1 else 's', frames / 60.0,
        ', loops to frame %d' % lf if lf >= 0 else '', ' '.join(CHANNELS[c] for c in channels_used(events)) or 'none')]
    if events:
        out.append('static const rc_MusicEvent %s[%d] = {' % (arr, len(events)))
        out += ['    %s,' % event_c(e) for e in events]
        out.append('};')
        out.append('const rc_Music %s = { %s, %d, %d, %s };' % (sym, arr, len(events), frames, loop))
    else:
        out.append('const rc_Music %s = { 0, 0, %d, %s };' % (sym, frames, loop))
    return '\n'.join(out) + '\n'


# The C files of an export, one for each kind of thing, in the order they are written, and what each holds.
# audio_driver.c, the same in every export, comes after them.
EXPORT_FILES = (('waves.c', 'the waves.'), ('music.c', 'the songs.'), ('sounds.c', 'the sound effects.'),
                ('audio.c', 'the tables of the songs and sound effects.'))


def export_files(proj, src='audio'):
    """The export: ({file path in the export folder: text}, the text of audio.h). One file for each kind of
    thing, with every thing of that kind in it in the order audio.json lists them: waves.c, music.c and
    sounds.c, then audio.c (the tables) and audio_driver.c; audio.h goes in the include folder."""
    h = [AUDIO_H_TOP % (GENERATED, src)]
    h.append('/* Waves: 32 samples of 4 bits, high nibble first (waves.c). */')
    h += ['extern const uint8_t AUD_WAVE_%s[RC_WAVE_BYTES];' % cid(w['name']) for w in proj.waves]
    for kind, tunes, word, name in (('song', proj.songs, 'SONG', 'music.c'), ('sfx', proj.sfx, 'SFX', 'sounds.c')):
        h.append('')
        h.append('/* %s (%s), in the order of %s (a list of %d). */' % (
            'Songs' if kind == 'song' else 'Sound effects', name, 'AUD_%sS' % word, len(tunes)))
        h.append('#define AUD_%s_COUNT %d' % (word, len(tunes)))
        h += ['extern const rc_Music AUD_%s_%s;' % (word, cid(t['name'])) for t in tunes]
        h.append('extern const rc_Music *const AUD_%sS[%s];%s' % (
            word, 'AUD_%s_COUNT' % word if tunes else '1', '' if tunes else '   /* none yet: { 0 } */'))
    h.append(DRIVER_H)
    h.append('#endif')
    header = '\n'.join(h) + '\n'

    parts = {}      # file -> what goes in it, one chunk for each thing

    def put(name, rel, chunk):
        """Adds a thing's chunk to a file, opened by the source file it came from."""
        parts.setdefault(name, []).append('/* %s/%s */\n' % (src, rel) + chunk)

    for x in proj.waves:
        b = wave_bytes(wave_samples(x['samples']))
        put('waves.c', '%s/%s.json' % (WAVES_DIR, x['name']),
            'const uint8_t AUD_WAVE_%s[RC_WAVE_BYTES] = { %s };\n' % (cid(x['name']), ', '.join(hx(v) for v in b)))

    tables = []
    for kind, tunes, word, name, folder in (('song', proj.songs, 'SONG', 'music.c', MUSIC_DIR),
                                            ('sfx', proj.sfx, 'SFX', 'sounds.c', SOUNDS_DIR)):
        for t in tunes:
            put(name, '%s/%s.json' % (folder, t['name']), tune_c(proj, kind, t))
        if tunes:
            tables.append('const rc_Music *const AUD_%sS[AUD_%s_COUNT] = {' % (word, word))
            tables += ['    &AUD_%s_%s,' % (word, cid(t['name'])) for t in tunes]
            tables.append('};')
        else:   # C has no empty arrays
            tables.append('const rc_Music *const AUD_%sS[1] = { 0 };' % word)
    parts['audio.c'] = ['\n'.join(tables) + '\n']

    files = {}
    for name, what in EXPORT_FILES:
        chunks = parts.get(name) or ['/* none yet */\n']
        files[name] = ('/* %s - %s\n * %s from %s/. Do not edit: change it and export again. */\n'
                       '#include "audio.h"\n\n' % (name, what, GENERATED, src)) + '\n'.join(chunks)
    files['audio_driver.c'] = DRIVER_C % GENERATED
    return files, header


def export(proj, out=None, inc=None):
    """Checks, then writes the C to out and audio.h to inc (defaults: the project's folders). Returns
    (problems, files written, stale files removed); with problems nothing is written."""
    bad = check(proj)
    if bad:
        return bad, [], []
    out = Path(out) if out else proj.export_dir()
    inc = Path(inc) if inc else proj.include_dir()
    files, header = export_files(proj, source_name(proj.root, out))
    written = [n for n, text in files.items() if write_text(out / n, text)]
    if write_text(inc / 'audio.h', header):
        written.append(rel_path(inc / 'audio.h', out))
    # earlier layouts leave files behind: one per thing in music/, sounds/ and waves/ (and sounds/sound.h),
    # and sound.c, sound_driver.c, sound_songs.c, sound_sfx.c and sound_waves.c; only files this tool wrote go,
    # and a folder of the old layout goes too once that leaves it empty
    removed, keep = [], (inc / 'audio.h').resolve()
    for sub in ('', MUSIC_DIR, SOUNDS_DIR, WAVES_DIR):
        d = out / sub
        for f in sorted(d.glob('*.[ch]')) if d.is_dir() else []:
            n = (sub + '/' if sub else '') + f.name
            top = f.read_text(encoding="utf-8", errors="replace")[:300]
            if n not in files and f.resolve() != keep and any(m in top for m in (GENERATED,) + OLD_GENERATED):
                f.unlink()
                removed.append(n)
        if sub and d.is_dir() and not any(d.iterdir()):
            d.rmdir()
    return [], written, removed


# ================================================================ the console's audio, in Python
PULSE_PATTERNS = ((0, 0, 0, 0, 0, 0, 0, 1), (1, 0, 0, 0, 0, 0, 0, 1), (1, 0, 0, 0, 0, 1, 1, 1), (0, 1, 1, 1, 1, 1, 1, 0))
DC_R = 0.996                            # the output capacitor's filter, as the console has it
UNIT = 32767 / 60.0                     # one step of one channel's 0..15


@functools.lru_cache(maxsize=None)
def lfsr_bits(width7):
    """The noise channel's output from a fresh start (all zeros), one bit a clock, a whole cycle, and the
    running count of ones before each bit."""
    s, bits = 0, []
    for _ in range(127 if width7 else 32767):
        bits.append(s & 1)
        nb = 1 ^ ((s ^ (s >> 1)) & 1)
        s = (s >> 1) | (nb << 14)
        if width7:
            s = (s & ~0x40) | (nb << 6)
    ones, c = [], 0
    for b in bits:
        ones.append(c)
        c += b
    return bits, ones, c


def ceil_div(a, b):
    return -(-a // b)


class Chan:
    """One channel. Its output is added to the mix as steps (diff) or as samples (direct)."""

    def __init__(self, n):
        self.n, self.on, self.level = n, False, 0.0
        self.wave = None

    def play(self, s, v, wave):
        self.on, self.start, self.v = True, s, v
        kind = CH_TYPE[self.n]
        if kind != 'wave' and v.get('volume', 0) == 0 and v.get('env_dir', 0) == 0:
            self.on = False
            return
        self.vol = v.get('volume', 0)
        self.len_end = s + ceil_div(v['length'] * RATE, 256) if v.get('length') else None
        pace = v.get('env_pace', 0)
        self.env_k, self.env_next = 1, (s + ceil_div(pace * RATE, 64) if pace else None)
        self.pos = 0.0
        self.period = self.stepping = v.get('period', 0)
        self.sw_k, self.sw_next = 1, None
        if self.n == 0 and v.get('sweep_pace') and v.get('sweep_shift'):
            self.sw_next = s + ceil_div(v['sweep_pace'] * RATE, 128)
            if not v.get('sweep_dir') and self.period + (self.period >> v['sweep_shift']) > 2047:
                self.on = False
        if kind == 'noise':
            sh, d = v.get('noise_shift', 0), v.get('noise_divisor', 0)
            self.clock = 0.0 if sh >= 14 else noise_clock(sh, d)
            self.bits = lfsr_bits(v.get('noise_width', 0) == 1)

    def freq(self):
        top = 131072.0 if self.n < 2 else 65536.0
        return top / (2048 - self.period)

    def timer(self, s):
        """Runs the envelope, sweep and length steps due at sample s."""
        v = self.v
        if self.len_end is not None and s >= self.len_end:
            self.on = False
            return
        if self.env_next is not None and s >= self.env_next:
            up = v.get('env_dir', 0) == 1
            self.vol = min(15, self.vol + 1) if up else max(0, self.vol - 1)
            self.env_k += 1
            self.env_next = self.start + ceil_div(self.env_k * v['env_pace'] * RATE, 64)
        if self.sw_next is not None and s >= self.sw_next:
            sh, down = v['sweep_shift'], v.get('sweep_dir', 0) == 1
            p = self.period - (self.period >> sh) if down else self.period + (self.period >> sh)
            if p > 2047:
                self.on = False
                return
            self.period = p
            if not down and p + (p >> sh) > 2047:
                self.on = False
                return
            self.sw_k += 1
            self.sw_next = self.start + ceil_div(self.sw_k * v['sweep_pace'] * RATE, 128)

    def next_timer(self):
        return min(x for x in (self.len_end, self.env_next, self.sw_next, 1 << 60) if x is not None)

    def render(self, a, b, diff, direct, base):
        """Adds samples a..b (absolute) to the mix arrays (indexed from base)."""
        while a < b:
            if not self.on:
                self.set_level(0.0, a, diff, base)
                return
            self.timer(a)
            if not self.on:
                continue
            e = min(b, self.next_timer())
            if e <= a:
                e = a + 1
            kind = CH_TYPE[self.n]
            if kind == 'noise':
                self.noise(a, e, direct, base)
            else:
                self.tone(a, e, diff, base)
            a = e

    def set_level(self, lv, t, diff, base):
        """A step to level lv at time t (absolute samples, may have a fraction): box-filtered."""
        d = lv - self.level
        if d:
            i = int(t)
            fr = t - i
            diff[i - base] += d * (1 - fr)
            diff[i - base + 1] += d * fr
            self.level = lv

    def step_rate(self, steps):
        """Pattern steps a sample at the period the channel is stepping at."""
        top = 131072.0 if self.n < 2 else 65536.0
        return top / (2048 - self.stepping) * steps / RATE

    def tone(self, a, e, diff, base):
        if self.n < 2:
            steps = 8
            lv = [x * self.vol for x in PULSE_PATTERNS[self.v.get('duty', 0)]]
        else:
            sh = (None, 0, 1, 2)[self.v.get('wave_level', 0)]
            steps, w = 32, self.wave or [0] * 32
            lv = [0] * 32 if sh is None else [x >> sh for x in w]
        # Like the hardware, a new period (a slide, a sweep step) starts at the end of the step playing.
        rate = self.step_rate(steps)
        if rate > steps * 0.45:                     # above what 44.1 kHz can show: the average
            self.stepping = self.period
            self.set_level(sum(lv) / steps, a, diff, base)
            self.pos = (self.pos + (e - a) * self.step_rate(steps)) % steps
            return
        k = int(self.pos)
        self.set_level(lv[k % steps], a, diff, base)
        t = a + (k + 1 - self.pos) / rate
        while t < e:
            k += 1
            if self.stepping != self.period:
                self.stepping = self.period
                rate = self.step_rate(steps)
            self.set_level(lv[k % steps], t, diff, base)
            t += 1.0 / rate
        self.pos = (k + 1 - (t - e) * rate) % steps

    def noise(self, a, e, direct, base):
        # The level only changes on clocks, so each sample is the average of the bits it covers.
        bits, ones, total = self.bits
        P = len(bits)
        c = self.clock / RATE
        vol = self.vol
        if c <= 0:
            return

        def F(u):
            k = int(u)
            q, r = divmod(k, P)
            return q * total + ones[r] + (u - k) * bits[r]
        u0 = (a - self.start) * c
        f0 = F(u0)
        for s in range(a, e):
            u1 = u0 + c
            f1 = F(u1)
            direct[s - base] += vol * (f1 - f0) / c
            u0, f0 = u1, f1


def render(proj, events, frames, loop_frame=-1, seconds=None, master=7, start_frame=0, waves=None):
    """The console's output for an rc_Music played from start_frame, as floats (one sample a 1/44100 s,
    both sides the same). It runs for frames, or for seconds when given (going around the loop)."""
    waves = waves or {w['name']: wave_samples(w['samples']) for w in proj.waves}
    total = int(round(seconds * 60)) if seconds is not None else max(0, frames - start_frame)
    n = total * FRAME_SAMPLES
    diff, direct = [0.0] * (n + 2), [0.0] * (n + 1)
    chans = [Chan(i) for i in range(4)]
    ram = [0] * 32
    for c in chans:
        c.wave = ram
    by_frame = {}
    for e in events:
        by_frame.setdefault(e['frame'], []).append(e)
        if e['op'] == 'wave' and e['frame'] < start_frame:     # what Wave RAM holds by start_frame
            ram[:] = waves.get(e['wave'], [0] * 32)
    f = start_frame
    for i in range(total):
        s = i * FRAME_SAMPLES
        for e in by_frame.get(f, ()):
            c = chans[e['ch']]
            if e['op'] == 'play':
                c.play(s, e['voice'], ram)
            elif e['op'] == 'stop':
                c.on = False
            elif e['op'] == 'period':
                if c.on and e['ch'] < 3:
                    c.period = e['value']
            elif e['op'] == 'wave':
                ram[:] = waves.get(e['wave'], [0] * 32)
        for c in chans:
            c.render(s, s + FRAME_SAMPLES, diff, direct, 0)
        f += 1
        if f >= frames:
            if loop_frame < 0:          # the end: the driver stops the channels, as aud_Update() does
                if seconds is None:
                    break
                for c in chans:
                    c.on = False
                by_frame = {}
            else:
                f = loop_frame
    k = (master + 1) / 8.0 * UNIT
    out, acc, px, py = [0.0] * n, 0.0, 0.0, 0.0
    for i in range(n):
        acc += diff[i]
        x = (acc + direct[i]) * k
        py = x - px + DC_R * py
        px = x
        out[i] = py
    return out


def write_wav(path, samples):
    with wavefile.open(str(path), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(struct.pack('<%dh' % len(samples), *(max(-32768, min(32767, int(x))) for x in samples)))


def tune_wav(proj, tune, path, seconds=None):
    ev, frames, lf = tune_events(proj, tune)
    write_wav(path, render(proj, ev, frames, lf, seconds))


def note_events(proj, inst, n, ch):
    """The events that play note n on instrument inst, on channel ch, from frame 0."""
    ev = []
    if inst['type'] == 'wave':
        ev.append({'frame': 0, 'ch': ch, 'op': 'wave', 'wave': inst['wave']})
    ev.append({'frame': 0, 'ch': ch, 'op': 'play', 'voice': voice(inst, n, None, ch)})
    return ev


def note_seconds(inst):
    """How long a preview of inst should run: its length, or until its envelope is done, at most 2 s."""
    if inst.get('length'):
        return inst['length'] / 256.0 + 0.05
    if inst['type'] != 'wave' and inst['env_pace'] and inst['env_dir'] == 'down':
        return min(2.0, inst['volume'] * inst['env_pace'] / 64.0 + 0.05)
    return 1.0


def describe_instrument(inst, ch=None):
    """What the instrument does, in words."""
    kind, out = inst['type'], []
    if kind == 'wave':
        out.append('Plays wave %s at %s.' % (inst['wave'] or '(none)', 'no volume (mute)' if inst['level'] == 0 else '%d%% volume' % inst['level']))
    else:
        vol, pace = inst['volume'], inst['env_pace']
        if not pace:
            out.append('Plays at volume %d.' % vol)
        elif inst['env_dir'] == 'down':
            out.append('Starts at volume %d and fades by 1 every %d/64 s: silent after %.2f s.' % (vol, pace, vol * pace / 64.0))
        else:
            out.append('Starts at volume %d and grows by 1 every %d/64 s: full after %.2f s.' % (vol, pace, (15 - vol) * pace / 64.0))
        if vol == 0 and inst['env_dir'] == 'down':
            out.append('Volume 0 fading down never sounds, so the console does not start it.')
    if inst['length']:
        out.append('Stops after %d/256 s (%.3f s).' % (inst['length'], inst['length'] / 256.0))
    else:
        out.append('Plays until the next note or an off.')
    if kind == 'pulse' and inst['sweep_pace'] and inst['sweep_shift']:
        out.append('Sweep (on CH1 only): every %d/128 s the period %s by 1/%d of itself, so the pitch %s.' % (
            inst['sweep_pace'], 'falls' if inst['sweep_dir'] == 'down' else 'grows', 2 ** inst['sweep_shift'],
            'falls' if inst['sweep_dir'] == 'down' else 'rises (until it passes the top and stops)'))
    if kind == 'noise':
        out.append('The note picks the noise clock: high notes hiss, low notes rumble. %d-bit noise%s.' % (
            inst['width'], ' (buzzy, more tonal)' if inst['width'] == 7 else ''))
    return ' '.join(out)


# ================================================================ playing audio
class Player:
    """Plays samples on the computer's speakers, one piece of audio at a time. It writes them to a .wav file and
    hands that to the system: winsound on Windows, afplay on macOS, aplay / paplay elsewhere."""

    def __init__(self):
        self.dir = Path(tempfile.mkdtemp(prefix='auded_'))
        self.n, self.proc, self.started, self.length, self.enabled = 0, None, 0.0, 0.0, True

    def play(self, samples):
        """Returns None, or why it could not play."""
        self.stop()
        self.n += 1
        path = self.dir / ('play%d.wav' % self.n)
        write_wav(path, samples)
        for f in self.dir.glob('play*.wav'):
            if f != path:
                try:
                    f.unlink()
                except OSError:
                    pass
        self.started, self.length = time.monotonic(), len(samples) / float(RATE)
        if not self.enabled:
            return None
        try:
            if sys.platform == 'win32':
                import winsound
                winsound.PlaySound(str(path), winsound.SND_FILENAME | winsound.SND_ASYNC | winsound.SND_NODEFAULT)
                return None
            cmds = [['afplay']] if sys.platform == 'darwin' else [['aplay', '-q'], ['paplay'], ['ffplay', '-nodisp', '-autoexit', '-loglevel', 'quiet']]
            for cmd in cmds:
                try:
                    self.proc = subprocess.Popen(cmd + [str(path)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                    return None
                except FileNotFoundError:
                    continue
            return 'no program to play audio with (tried %s)' % ', '.join(c[0] for c in cmds)
        except Exception as ex:     # an audio device that is missing or busy should not stop the editor
            self.started = 0.0
            return str(ex)

    def elapsed(self):
        """Seconds since the audio started, or None when nothing is playing."""
        if not self.started:
            return None
        t = time.monotonic() - self.started
        return t if t < self.length else None

    def stop(self):
        if self.started and self.enabled and sys.platform == 'win32':
            import winsound
            winsound.PlaySound(None, 0)
        if self.proc is not None:
            self.proc.terminate()
            self.proc = None
        self.started = 0.0

    def close(self):
        self.stop()
        import shutil
        shutil.rmtree(self.dir, ignore_errors=True)


# ================================================================ editor: look and keys
GRID_BG, GRID_BEAT, GRID_BAR = '#1d1f25', '#262932', '#30343f'
GRID_SEL, GRID_PLAY, GRID_CUR = '#3d4f78', '#5a3434', '#9fc1ff'
GRID_TEXT, GRID_DIM, GRID_INST, GRID_VOL = '#e6e6e6', '#6c7080', '#8bb8ff', '#ffbd7a'
GRID_OFF, GRID_SLIDE, GRID_BAD, GRID_LOOP = '#ff7070', '#9fe39f', '#ff4d4d', '#6fd08c'
WAVE_BG, WAVE_BAR, WAVE_LINE = '#1d1f25', '#7fb2ff', '#30343f'
PIANO = {c: i for i, c in enumerate('zsxdcvgbhnjm')}
PIANO.update({',': 12, 'l': 13, '.': 14})
PIANO.update({c: 12 + i for i, c in enumerate('q2w3er5t6y7u')})
PIANO.update({'i': 24, '9': 25, 'o': 26, '0': 27, 'p': 28})
TEXT_INPUTS = {'Entry', 'TEntry', 'Spinbox', 'TSpinbox', 'TCombobox', 'Listbox', 'Text', 'Treeview'}

KEYS = """Everywhere
  Ctrl+S save   Ctrl+E export C   Ctrl+Z undo   Ctrl+Y redo   F8 stop the audio

A song or sound effect (the grid of rows: CH1 pulse with sweep, CH2 pulse, CH3 wave, CH4 noise)
  Arrows, Page Up/Down, Home/End   move     Tab / Shift+Tab   next / previous channel
  Shift + moving, or drag          select   Escape            drop the selection   Ctrl+A select all
  A cell has 3 parts: the note, the instrument and the volume. Left/Right steps through them.

  On the note:  the keyboard is a piano, two octaves:
      lower octave   Z S X D C V G B H N J M  (C C# D D# E F F# G G# A A# B), then , L .
      upper octave   Q 2 W 3 E R 5 T 6 Y 7 U, then I 9 O 0 P
                 The note gets the instrument picked above the grid and the cursor moves down by Step.
                 1 is "off" (stop the channel). ~ or \\ turns a note into a slide and back: a slide
                 changes the pitch of the note playing without starting it again.
                 / and * change the octave. On CH4 the note picks the noise clock.
  On the instrument:  Return or I puts the picked instrument there.
  On the volume:  0..9, A..F set it (0..15). Period clears it (the instrument's volume).
  Return (on the note) or double-click   type the cell as text: "C-4 lead 12", "off", "~D-4"
  Delete clears what is selected (or the part of the cell under the cursor)
  Insert adds a row at the cursor          Ctrl+Delete removes the cursor's row
  Ctrl+C, Ctrl+X, Ctrl+V                   copy, cut, paste cells
  Ctrl+Up / Ctrl+Down                      a semitone up / down (the selection, or the cell)
  Ctrl+Shift+Up / Ctrl+Shift+Down          an octave up / down
  Space            play from the cursor's row, or stop     F5 play from the start

A wave
  Click or drag in the picture to draw its 32 samples. The text field takes all 32 as hex digits.
"""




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


def scrolled(master, bg):
    f = ttk.Frame(master)
    cv = tk.Canvas(f, highlightthickness=0, bg=bg)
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


class Editor(ttk.Frame):
    """What the window shows right of the tree, for one place (loc) in it."""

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

    def heading(self, parent, text):
        return ttk.Label(parent, text=text, font=self.app.bold)


# ================================================================ undo
class History:
    """Undo by snapshots. Before a change, checkpoint() copies the things it touches (a wave, an
    instrument, a song, or the list of them); undo puts the copies back in place."""
    LIMIT = 400

    def __init__(self, app):
        self.app, self.undo, self.redo, self.last = app, [], [], 0.0

    def _snap(self, objs):
        p = self.app.proj
        shallow = (p.waves, p.instruments, p.songs, p.sfx)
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


# ================================================================ lists of things
class Ops:
    """New / duplicate / delete / move / rename for a list of named things (waves, instruments, songs,
    sound effects). valid(name) says why a name cannot be used, or None; uses(i) what would miss item i
    if it went; new items are called new_<base>."""

    def __init__(self, app, items, docs, key, loc_of, back, make, what, valid=None, keep=0, uses=None, base=None):
        self.app, self.items, self.docs, self.key, self.loc_of, self.back, self.make, self.what = \
            app, items, docs, key, loc_of, back, make, what
        self.valid, self.keep = valid or (lambda name: None), keep
        self.uses, self.base = uses or (lambda i: ''), base or what

    def unique(self, base):
        taken = {cid(x[self.key]) for x in self.items}
        name, k = base, 2
        while cid(name) in taken:
            name, k = '%s_%d' % (base, k), k + 1
        return name

    def buttons(self, parent, i):
        f = ttk.Frame(parent)
        for txt, fn in (('New', lambda: self.new(i + 1)), ('Duplicate', lambda: self.dup(i)), ('Delete', lambda: self.delete(i)),
                        ('Move up', lambda: self.move(i, -1)), ('Move down', lambda: self.move(i, 1))):
            ttk.Button(f, text=txt, command=fn).pack(side='left', padx=1)
        return f

    def dup(self, i):
        item = copy.deepcopy(self.items[i])
        item[self.key] = self.unique(self.items[i][self.key] + '_copy')
        self.app.hist.checkpoint(*self.docs)
        self.items.insert(i + 1, item)
        self.app.goto(self.loc_of(i + 1))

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
        self.app.hist.checkpoint(*self.docs, self.items[i], *extra)   # the item too: a list snapshot is shallow
        self.items[i][self.key] = v
        self.app.rebuild_tree()
        return None

    def new(self, at=None):
        at = len(self.items) if at is None else at
        self.app.hist.checkpoint(*self.docs)
        self.items.insert(at, self.make(self.unique('new_' + self.base)))
        self.app.goto(self.loc_of(at))

    def delete(self, i):
        if len(self.items) <= self.keep:
            messagebox.showinfo('Delete', 'The last %s cannot be deleted.' % self.what)
            return
        u = self.uses(i)
        if messagebox.askyesno('Delete', 'Delete %s %s?%s\n\n(Edit > Undo brings it back.)' % (
                self.what, self.items[i][self.key], '\n\n' + u if u else '')):
            self.app.hist.checkpoint(*self.docs)
            del self.items[i]
            self.app.goto(self.back)


def wave_ops(app):
    proj = app.proj

    def uses(i):
        n = [x['name'] for x in proj.instruments if x['type'] == 'wave' and x['wave'] == proj.waves[i]['name']]
        return 'Instruments %s play it, and will have no wave.' % ', '.join(n) if n else ''
    return Ops(app, proj.waves, [proj.waves], 'name', lambda j: 'wave/%d' % j, 'waves',
               lambda name: {'name': name, 'samples': wave_text(WAVE_SHAPES['triangle'])}, 'wave', uses=uses)


def inst_ops(app):
    proj = app.proj

    def uses(i):
        u = instrument_users(proj, proj.instruments[i]['name'])
        tunes = sorted({t['name'] for t, _, _ in u})
        return '%d note%s in %s use%s it, and will not play.' % (len(u), '' if len(u) == 1 else 's', ', '.join(tunes),
                                                               's' if len(u) == 1 else '') if u else ''
    return Ops(app, proj.instruments, [proj.instruments], 'name', lambda j: 'inst/%d' % j, 'insts',
               lambda name: blank_instrument(name, 'pulse'), 'instrument', uses=uses)


def reserved_tune(name):
    if cid(name) in RESERVED_TUNES:
        return 'That name is taken by the C export (AUD_SONG_COUNT, AUD_SFX_COUNT).'
    return None


def tune_ops(app, kind):
    proj = app.proj
    if kind == 'song':
        return Ops(app, proj.songs, [proj.songs], 'name', lambda j: 'song/%d' % j, 'songs',
                   lambda name: blank_tune(name, 8, 64, loop=0), 'song', valid=reserved_tune)
    return Ops(app, proj.sfx, [proj.sfx], 'name', lambda j: 'sfx/%d' % j, 'sfxs',
               lambda name: blank_tune(name, 1, 30), 'sound effect', valid=reserved_tune, base='sfx')


def rename_wave(app, i, v):
    proj = app.proj
    old = proj.waves[i]['name']
    users = [x for x in proj.instruments if x['type'] == 'wave' and x['wave'] == old]
    err = wave_ops(app).rename(i, v, extra=users)
    if err is None:
        for x in users:
            x['wave'] = proj.waves[i]['name']
    return err


def rename_instrument(app, i, v):
    proj = app.proj
    old = proj.instruments[i]['name']
    tunes = list({id(t): t for t, _, _ in instrument_users(proj, old)}.values())
    err = inst_ops(app).rename(i, v, extra=tunes)
    if err is None:
        rename_instrument_uses(proj, old, proj.instruments[i]['name'])
    return err


def tune_seconds(t):
    return row_frame(len(t['rows']), t['speed']) / 60.0


class ListPage(Editor):
    """The waves, instruments, songs or sound effects, as a list to open and play."""

    def __init__(self, master, app, loc, title, text, rows, new):
        super().__init__(master, app, loc)
        z = app.z
        h = ttk.Frame(self)
        h.pack(fill='x')
        self.heading(h, title).pack(side='left')
        ttk.Button(h, text='New', command=new).pack(side='left', padx=z(12))
        ttk.Label(self, text=text, wraplength=z(900), justify='left').pack(anchor='w', pady=(z(6), z(10)))
        f, cv = scrolled(self, app.bg)
        f.pack(fill='both', expand=True)
        inner = ttk.Frame(cv)
        cv.create_window(0, 0, window=inner, anchor='nw')
        inner.bind('<Configure>', lambda e: cv.configure(scrollregion=cv.bbox('all')))
        self.buttons = []
        for r, (name, info, loc2, play) in enumerate(rows):
            b = ttk.Button(inner, text=name, width=24, command=lambda l=loc2: app.goto(l))
            b.grid(row=r, column=0, sticky='w', pady=1)
            self.buttons.append(b)
            if play:
                ttk.Button(inner, text='Play', width=6, command=play).grid(row=r, column=1, padx=z(6))
            ttk.Label(inner, text=info).grid(row=r, column=2, sticky='w', padx=z(6))
        if not rows:
            ttk.Label(inner, text='(none yet: New makes one)').grid(row=0, column=0, sticky='w')


def waves_page(master, app, loc):
    proj = app.proj
    rows = [(w['name'], wave_text(wave_samples(w['samples'])).upper() + '   used by ' +
             (', '.join(x['name'] for x in proj.instruments if x['type'] == 'wave' and x['wave'] == w['name']) or 'nothing'),
             'wave/%d' % i, lambda w=w: app.play_wave(w)) for i, w in enumerate(proj.waves)]
    return ListPage(master, app, loc, 'Waves', 'The shapes the wave channel (CH3) plays: 32 samples of 0..15, '
                    'round and round. A wave instrument names the wave it plays.', rows, lambda: wave_ops(app).new())


def insts_page(master, app, loc):
    proj = app.proj
    rows = []
    for i, x in enumerate(proj.instruments):
        u = instrument_users(proj, x['name'])
        rows.append((x['name'], '%s   %d note%s' % (x['type'], len(u), '' if len(u) == 1 else 's'), 'inst/%d' % i,
                     lambda x=x: app.play_note(x, 48 if x['type'] != 'noise' else 60, 0 if x['type'] == 'pulse' else 2 if x['type'] == 'wave' else 3)))
    return ListPage(master, app, loc, 'Instruments', 'How a note sounds: pulse instruments play on CH1 and CH2, wave '
                    'instruments on CH3, noise instruments on CH4. A note in a song names its instrument.',
                    rows, lambda: inst_ops(app).new())


def tunes_page(master, app, loc, kind):
    proj = app.proj
    tunes = proj.songs if kind == 'song' else proj.sfx
    rows = []
    for i, t in enumerate(tunes):
        ev, frames, lf = tune_events(proj, t)
        rows.append((t['name'], '%.1f s, %d rows, %s%s' % (frames / 60.0, len(t['rows']), ' '.join(CHANNELS[c] for c in channels_used(ev)) or 'silent',
                                                         ', loops' if lf >= 0 else ''),
                     '%s/%d' % (kind, i), lambda t=t: app.play_tune(t, 0)))
    if kind == 'song':
        text = ('Music: 4 channels of notes, row by row. A song loops back to its loop row at its end. In the game, '
                'aud_MusicPlay(&AUD_SONG_<NAME>) starts one.')
    else:
        text = ('Sound effects play once. In the game, aud_SfxPlay(&AUD_SFX_<NAME>) starts one: it takes the channels '
                'it uses from the song until it ends.')
    return ListPage(master, app, loc, 'Songs' if kind == 'song' else 'Sound effects', text, rows, lambda: tune_ops(app, kind).new())


# ================================================================ a wave
class WaveEditor(Editor):
    def __init__(self, master, app, loc, i):
        super().__init__(master, app, loc)
        z, proj = app.z, app.proj
        self.i, self.w = i, proj.waves[i]
        ops = wave_ops(app)
        h = ttk.Frame(self)
        h.pack(fill='x')
        self.heading(h, 'Wave').pack(side='left')
        Field(h, self.w['name'], lambda v: rename_wave(app, i, v), width=16).pack(side='left', padx=z(8))
        ops.buttons(h, i).pack(side='left')
        ttk.Label(self, text='32 samples of 0..15, played left to right, round and round, by the wave channel (CH3). '
                  'Click or drag to draw.').pack(anchor='w', pady=(z(8), z(6)))
        self.cw, self.ch = z(22), z(16)
        self.cv = tk.Canvas(self, width=32 * self.cw + 1, height=16 * self.ch + 1, bg=WAVE_BG, highlightthickness=0)
        self.cv.pack(anchor='w')
        self.cv.bind('<Button-1>', self.press)
        self.cv.bind('<B1-Motion>', self.drag)
        t = ttk.Frame(self)
        t.pack(anchor='w', pady=z(8))
        for name in ('sine', 'triangle', 'saw', 'square'):
            ttk.Button(t, text=name.capitalize(), command=lambda n=name: self.put(list(WAVE_SHAPES[n]))).pack(side='left', padx=1)
        ttk.Separator(t, orient='vertical').pack(side='left', fill='y', padx=z(6))
        for name, fn in (('Invert', lambda s: [15 - v for v in s]), ('Reverse', lambda s: s[::-1]),
                         ('Shift left', lambda s: s[1:] + s[:1]), ('Shift right', lambda s: s[-1:] + s[:-1]),
                         ('Smooth', lambda s: [round((s[k - 1] + 2 * s[k] + s[(k + 1) % 32]) / 4.0) for k in range(32)])):
            ttk.Button(t, text=name, command=lambda fn=fn: self.put(fn(self.samples()))).pack(side='left', padx=1)
        r = ttk.Frame(self)
        r.pack(anchor='w', pady=z(4))
        ttk.Label(r, text='Samples (hex)').pack(side='left')
        self.hex = Field(r, self.w['samples'].upper(), self.set_hex, width=36)
        self.hex.pack(side='left', padx=z(6))
        p = ttk.Frame(self)
        p.pack(anchor='w', pady=z(4))
        ttk.Label(p, text='Note').pack(side='left')
        self.note = tk.StringVar(value=self.st.get('note', 'C-4'))
        ttk.Entry(p, textvariable=self.note, width=5).pack(side='left', padx=z(6))
        ttk.Button(p, text='Play', command=self.play).pack(side='left')
        users = [x['name'] for x in proj.instruments if x['type'] == 'wave' and x['wave'] == self.w['name']]
        ttk.Label(self, text='Played by: ' + (', '.join(users) or 'no instrument yet')).pack(anchor='w', pady=z(6))
        self.last = None
        self.redraw()

    def samples(self):
        return wave_samples(self.w['samples'])

    def put(self, s, merge=None):
        s = [max(0, min(15, int(v))) for v in s]
        if wave_text(s) == self.w['samples'].lower():
            return
        self.app.hist.checkpoint(self.w, merge=merge)
        self.w['samples'] = wave_text(s)
        self.hex.set_value(self.w['samples'].upper())
        self.redraw()

    def set_hex(self, v):
        v = v.strip().replace(' ', '')
        if not re.match(r'^[0-9a-fA-F]{32}$', v):
            return 'A wave is 32 hex digits (0..F), a sample each.'
        self.put(wave_samples(v.lower()))
        return None

    def at(self, e):
        return max(0, min(31, e.x // self.cw)), max(0, min(15, 15 - e.y // self.ch))

    def press(self, e):
        self.stroke = object()
        self.last = self.at(e)
        s = self.samples()
        s[self.last[0]] = self.last[1]
        self.put(s, merge=self.stroke)

    def drag(self, e):
        if self.last is None:
            return
        x, v = self.at(e)
        s = self.samples()
        x0, v0 = self.last
        for k in range(min(x0, x), max(x0, x) + 1):     # fill in the columns a quick drag skipped
            s[k] = v if x == x0 else round(v0 + (v - v0) * (k - x0) / float(x - x0))
        self.last = (x, v)
        self.put(s, merge=self.stroke)

    def redraw(self):
        cv, cw, ch = self.cv, self.cw, self.ch
        cv.delete('all')
        for y in range(17):
            cv.create_line(0, y * ch, 32 * cw, y * ch, fill=WAVE_LINE if y % 4 else '#454a58')
        for x, v in enumerate(self.samples()):
            cv.create_rectangle(x * cw + 1, (15 - v) * ch + 1, (x + 1) * cw - 1, 16 * ch, fill=WAVE_BAR, outline='')

    def play(self):
        n = parse_note(self.note.get().strip())
        if n is None:
            self.app.status('%r is not a note: use one like C-4' % self.note.get())
            return
        self.st['note'] = self.note.get().strip()
        self.app.play_wave(self.w, n)


# ================================================================ an instrument
class InstrumentEditor(Editor):
    def __init__(self, master, app, loc, i):
        super().__init__(master, app, loc)
        z, proj = app.z, app.proj
        self.i, self.x = i, proj.instruments[i]
        x = self.x
        h = ttk.Frame(self)
        h.pack(fill='x')
        self.heading(h, 'Instrument').pack(side='left')
        Field(h, x['name'], lambda v: rename_instrument(app, i, v), width=16).pack(side='left', padx=z(8))
        inst_ops(app).buttons(h, i).pack(side='left')
        form = ttk.Frame(self)
        form.pack(anchor='w', pady=z(10))
        self.row = 0

        def label(text, hint=''):
            ttk.Label(form, text=text).grid(row=self.row, column=0, sticky='w', pady=z(3))
            if hint:
                ttk.Label(form, text=hint, foreground='#666').grid(row=self.row, column=2, sticky='w', padx=z(10))

        def choice(text, key, values, shown=None, hint=''):
            label(text, hint)
            shown = shown or [str(v) for v in values]
            var = tk.StringVar(value=shown[values.index(x[key])] if x[key] in values else str(x[key]))
            cb = ttk.Combobox(form, textvariable=var, values=shown, state='readonly', width=14)
            cb.grid(row=self.row, column=1, sticky='w')
            cb.bind('<<ComboboxSelected>>', lambda e: self.set(key, values[shown.index(var.get())]))
            self.row += 1
            return cb

        def number(text, key, lo, hi, hint=''):
            label(text, hint)
            var = tk.StringVar(value=str(x[key]))
            s = spin(form, var, lo, hi, lambda: self.set(key, get_int(var, lo, hi, x[key]), var), width=6)
            s.grid(row=self.row, column=1, sticky='w')
            self.row += 1

        choice('Type', 'type', list(TYPES), ['pulse (CH1, CH2)', 'wave (CH3)', 'noise (CH4)'])
        kind = x['type']
        if kind == 'pulse':
            choice('Duty', 'duty', list(DUTIES), ['12.5%', '25%', '50% (square)', '75%'], 'how much of each cycle is high: the tone')
        if kind == 'wave':
            names = [w['name'] for w in proj.waves]
            label('Wave', 'Waves in the tree draw and add them')
            var = tk.StringVar(value=x['wave'])
            cb = ttk.Combobox(form, textvariable=var, values=names, state='readonly', width=14)
            cb.grid(row=self.row, column=1, sticky='w')
            cb.bind('<<ComboboxSelected>>', lambda e: self.set('wave', var.get()))
            self.row += 1
            choice('Level', 'level', list(LEVELS), ['mute', '100%', '50%', '25%'], 'the wave channel\'s only volume control')
        if kind == 'noise':
            choice('Width', 'width', [15, 7], ['15-bit (hiss)', '7-bit (buzz)'])
        if kind != 'wave':
            number('Volume', 'volume', 0, 15, '0..15: where the envelope starts')
            choice('Envelope', 'env_dir', ['down', 'up'], ['fade down', 'grow up'])
            number('Envelope pace', 'env_pace', 0, 7, '0 holds the volume; n changes it by 1 every n/64 s')
        number('Length', 'length', 0, MAX_LENGTH[kind], '0 plays until stopped; n stops after n/256 s')
        if kind == 'pulse':
            number('Sweep pace', 'sweep_pace', 0, 7, 'CH1 only. 0 is no sweep; n steps every n/128 s')
            choice('Sweep', 'sweep_dir', ['down', 'up'], ['pitch falls', 'pitch rises'])
            number('Sweep shift', 'sweep_shift', 0, 7, 'each step changes the period by period >> shift; 0 is no sweep')
        self.words = ttk.Label(self, wraplength=z(760), justify='left')
        self.words.pack(anchor='w', pady=z(6))
        p = ttk.Frame(self)
        p.pack(anchor='w', pady=z(6))
        ttk.Label(p, text='Note').pack(side='left')
        self.note = tk.StringVar(value=self.st.get('note', 'C-5' if kind == 'noise' else 'C-4'))
        ttk.Entry(p, textvariable=self.note, width=5).pack(side='left', padx=z(6))
        ttk.Button(p, text='Play', command=self.play).pack(side='left')
        u = instrument_users(proj, x['name'])
        tunes = sorted({t['name'] for t, _, _ in u})
        ttk.Label(self, text='Used by %d note%s%s' % (len(u), '' if len(u) == 1 else 's', ' in ' + ', '.join(tunes) if tunes else '')
                  ).pack(anchor='w', pady=z(6))
        self.describe()

    def describe(self):
        self.words.config(text=describe_instrument(self.x))

    def set(self, key, v, var=None):
        x = self.x
        if var is not None:
            var.set(str(v))
        if x.get(key) == v:
            return
        if key == 'type':
            self.app.hist.checkpoint(x)
            change_type(x, v, self.app.proj.waves[0]['name'] if self.app.proj.waves else '')
            self.app.goto(self.loc)
            return
        self.app.hist.checkpoint(x, merge=('inst', id(x), key))
        x[key] = v
        self.describe()

    def play(self):
        n = parse_note(self.note.get().strip())
        if n is None:
            self.app.status('%r is not a note: use one like C-4' % self.note.get())
            return
        self.st['note'] = self.note.get().strip()
        kind = self.x['type']
        self.app.play_note(self.x, n, 0 if kind == 'pulse' else 2 if kind == 'wave' else 3)


# ================================================================ a song or sound effect: the grid
class TrackerGrid(tk.Canvas):
    """The rows of a song or sound effect, drawn only where they show. The cursor is (row, channel, part)
    with part 0 the note, 1 the instrument, 2 the volume."""
    PARTS = ((0, 3), (4, 8), (13, 2))   # character offset and width of each part of a cell
    CELL = 15
    GAP = 3

    def __init__(self, master, ed):
        super().__init__(master, bg=GRID_BG, highlightthickness=2, highlightcolor=GRID_CUR, highlightbackground=GRID_BG,
                         takefocus=1)
        self.ed, self.app, self.t = ed, ed.app, ed.t
        self.font = ed.app.mono
        self.cwid = self.font.measure('0')
        self.lh = self.font.metrics('linespace') + ed.app.z(3)
        self.x0 = ed.app.z(6)
        st = ed.st
        self.row, self.ch, self.part = st.get('cursor', (0, 0, 0))
        self.top = st.get('top', 0)
        self.anchor, self.sel, self.playrow, self.bad = None, st.get('sel'), None, {}
        self.sb = None
        self.entry = None
        self.configure(width=self.x0 * 2 + (5 + 4 * (self.CELL + self.GAP)) * self.cwid)
        self.bind('<Configure>', lambda e: self.redraw())
        self.bind('<Button-1>', self.click)
        self.bind('<B1-Motion>', self.drag)
        self.bind('<Double-Button-1>', lambda e: self.edit_text())
        for ev in ('<Tab>', '<Shift-Tab>', '<ISO_Left_Tab>'):   # before Tk's own Tab, which moves the focus
            self.bind(ev, lambda e: (self.key(e), 'break')[1])
        for ev in ('<MouseWheel>', '<Button-4>', '<Button-5>'):
            self.bind(ev, self.wheel)
        self.find_problems()

    # ---- geometry
    def visible(self):
        return max(1, (self.winfo_height() - self.lh - 4) // self.lh)

    def cell_x(self, ch, part=0):
        return self.x0 + (5 + ch * (self.CELL + self.GAP) + self.PARTS[part][0]) * self.cwid

    def at(self, e):
        """(row, channel, part) under a mouse event."""
        r = self.top + max(0, (e.y - self.lh - 2)) // self.lh
        cx = (e.x - self.x0) / float(self.cwid) - 5
        ch = max(0, min(3, int(cx // (self.CELL + self.GAP))))
        off = cx - ch * (self.CELL + self.GAP)
        part = 0 if off < 4 else 1 if off < 13 else 2
        return max(0, min(len(self.t['rows']) - 1, r)), ch, part

    # ---- drawing
    def find_problems(self):
        probs = []
        tune_events(self.app.proj, self.t, probs)
        self.bad = {(r, ch): why for r, ch, why in probs}

    def save_state(self):
        self.ed.st.update(cursor=(self.row, self.ch, self.part), top=self.top, sel=self.sel)

    def redraw(self):
        if not self.winfo_exists():
            return
        self.delete('all')
        rows, lh, f, cw = self.t['rows'], self.lh, self.font, self.cwid
        vis = self.visible()
        self.top = max(0, min(self.top, len(rows) - vis))
        width = max(self.winfo_width(), self.cell_x(4))
        loop = self.t.get('loop')
        sel = self.sel_box()
        for k, name in enumerate(CHANNELS):
            self.create_text(self.cell_x(k), 2, anchor='nw', font=f, fill=GRID_DIM, text='%s %s' % (name, CH_TYPE[k]))
        for r in range(self.top, min(len(rows), self.top + vis)):
            y = lh + 2 + (r - self.top) * lh
            bg = GRID_PLAY if r == self.playrow else GRID_BAR if r % 16 == 0 else GRID_BEAT if r % 4 == 0 else None
            if bg:
                self.create_rectangle(0, y, width, y + lh, fill=bg, outline='')
            if sel and sel[0] <= r <= sel[2]:
                self.create_rectangle(self.cell_x(sel[1]) - cw // 2, y, self.cell_x(sel[3]) + self.CELL * cw + cw // 2, y + lh,
                                      fill=GRID_SEL, outline='')
            self.create_text(self.x0, y + 1, anchor='nw', font=f, fill=GRID_LOOP if r == loop else GRID_DIM,
                             text=('%3d' % r) + ('>' if r == loop else ''))
            for ch in range(4):
                self.draw_cell(r, ch, y)
        if self.top <= self.row < self.top + vis:
            y = lh + 2 + (self.row - self.top) * lh
            x = self.cell_x(self.ch, self.part)
            self.create_rectangle(x - 2, y, x + self.PARTS[self.part][1] * cw + 2, y + lh - 1, outline=GRID_CUR, width=2)
        if self.sb is not None:
            n = float(max(1, len(rows)))
            self.sb.set(self.top / n, min(1.0, (self.top + vis) / n))

    def draw_cell(self, r, ch, y):
        text = self.t['rows'][r][ch]
        f, x = self.font, self.cell_x(ch)
        bad = (r, ch) in self.bad
        try:
            c = parse_cell(text)
        except ValueError:
            self.create_text(x, y + 1, anchor='nw', font=f, fill=GRID_BAD, text=text[:self.CELL])
            return
        if c is None:
            self.create_text(x, y + 1, anchor='nw', font=f, fill=GRID_DIM, text='...  ........ ..')
            return
        if c[0] == 'off':
            self.create_text(x, y + 1, anchor='nw', font=f, fill=GRID_BAD if bad else GRID_OFF, text='off')
            return
        if c[0] == 'slide':
            self.create_text(x, y + 1, anchor='nw', font=f, fill=GRID_BAD if bad else GRID_SLIDE, text=note_name(c[1]) + ' ~slide')
            return
        self.create_text(x, y + 1, anchor='nw', font=f, fill=GRID_BAD if bad else GRID_TEXT, text=note_name(c[1]))
        inst = c[2] or ''
        self.create_text(self.cell_x(ch, 1), y + 1, anchor='nw', font=f, fill=GRID_BAD if bad else GRID_INST if inst else GRID_DIM,
                         text=(inst[:7] + '~' if len(inst) > 8 else inst) or '........')
        self.create_text(self.cell_x(ch, 2), y + 1, anchor='nw', font=f, fill=GRID_VOL if c[3] is not None else GRID_DIM,
                         text='%2d' % c[3] if c[3] is not None else '..')

    def sel_box(self):
        if not self.sel:
            return None
        (r0, c0), (r1, c1) = self.sel
        return min(r0, r1), min(c0, c1), max(r0, r1), max(c0, c1)

    def show_cursor(self):
        vis = self.visible()
        if self.row < self.top:
            self.top = self.row
        elif self.row >= self.top + vis:
            self.top = self.row - vis + 1
        self.save_state()
        self.redraw()
        self.ed.cursor_moved()

    # ---- mouse
    def click(self, e):
        self.focus_set()
        self.commit_entry()
        self.row, self.ch, self.part = self.at(e)
        self.anchor, self.sel = (self.row, self.ch), None
        self.show_cursor()

    def drag(self, e):
        r, ch, _ = self.at(e)
        if self.anchor and (r, ch) != self.anchor:
            self.sel = (self.anchor, (r, ch))
        self.row, self.ch = r, ch
        self.show_cursor()

    def wheel(self, e):
        d = -1 if (e.num == 4 or getattr(e, 'delta', 0) > 0) else 1
        self.scroll(d * 4)

    def scroll(self, n):
        self.top = max(0, min(len(self.t['rows']) - self.visible(), self.top + n))
        self.save_state()
        self.redraw()

    def yview(self, *a):
        """The scrollbar's command."""
        rows = len(self.t['rows'])
        if a[0] == 'moveto':
            self.top = int(float(a[1]) * rows)
        elif a[0] == 'scroll':
            self.top += int(a[1]) * (self.visible() if a[2] == 'pages' else 1)
        self.scroll(0)

    # ---- keys
    def key(self, e):
        """Handles a key; True when it did something."""
        if self.entry is not None:
            return False
        ks, ch = e.keysym, (e.char or '')
        ctrl, shift = bool(e.state & 0x4), bool(e.state & 0x1)
        rows = len(self.t['rows'])
        moves = {'Up': (-1, 0), 'Down': (1, 0), 'Prior': (-16, 0), 'Next': (16, 0)}
        if ctrl:
            low = ks.lower()
            if low == 'c':
                return self.copy()
            if low == 'x':
                return self.copy() and self.clear()
            if low == 'v':
                return self.paste()
            if low == 'a':
                self.sel = ((0, 0), (rows - 1, 3))
                self.redraw()
                return True
            if ks in ('Up', 'Down'):
                return self.transpose((12 if shift else 1) * (1 if ks == 'Up' else -1))
            if ks == 'Delete':
                return self.delete_row()
            return False
        if ks in moves or ks in ('Home', 'End', 'Left', 'Right', 'Tab', 'ISO_Left_Tab'):
            if shift and ks not in ('Tab', 'ISO_Left_Tab'):
                if not self.sel:
                    self.sel = ((self.row, self.ch), (self.row, self.ch))
            elif ks not in ('Tab', 'ISO_Left_Tab'):
                self.sel = None
            if ks in moves:
                self.row = max(0, min(rows - 1, self.row + moves[ks][0]))
            elif ks == 'Home':
                self.row = 0
            elif ks == 'End':
                self.row = rows - 1
            elif ks == 'Tab' and not shift:
                self.ch, self.part = (self.ch + 1) % 4, 0
            elif ks in ('ISO_Left_Tab', 'Tab'):
                self.ch, self.part = (self.ch - 1) % 4, 0
            elif ks == 'Left':
                if shift:
                    self.ch = max(0, self.ch - 1)
                elif self.part:
                    self.part -= 1
                elif self.ch:
                    self.ch, self.part = self.ch - 1, 2
            elif ks == 'Right':
                if shift:
                    self.ch = min(3, self.ch + 1)
                elif self.part < 2:
                    self.part += 1
                elif self.ch < 3:
                    self.ch, self.part = self.ch + 1, 0
            if self.sel:
                self.sel = (self.sel[0], (self.row, self.ch))
            self.show_cursor()
            return True
        if ks == 'Escape':
            self.sel = None
            self.redraw()
            return True
        if ks == 'Delete':
            return self.clear()
        if ks == 'Insert':
            return self.insert_row()
        if ks == 'space':
            self.ed.toggle_play()
            return True
        if ks == 'F5':
            self.ed.play(0)
            return True
        if ch in ('/', '*') or ks in ('KP_Divide', 'KP_Multiply'):
            self.ed.change_octave(-1 if ch == '/' or ks == 'KP_Divide' else 1)
            return True
        if self.part == 0:
            if ks == 'Return':
                self.edit_text()
                return True
            if ch == '1':
                return self.put_cell('off')
            if ch in ('~', '\\'):
                return self.toggle_slide()
            if ch.lower() in PIANO:
                return self.put_note(self.ed.octave() * 12 + PIANO[ch.lower()])
        elif self.part == 1:
            if ks == 'Return' or ch.lower() == 'i':
                return self.set_parts(inst=self.ed.instrument_for(self.ch))
        else:
            if ch and ch.lower() in '0123456789abcdef':
                return self.set_parts(vol=int(ch, 16))
            if ch == '.':
                return self.set_parts(vol=None)
        return False

    # ---- edits
    def changed(self):
        self.find_problems()
        self.save_state()
        self.redraw()
        self.ed.cursor_moved()

    def checkpoint(self):
        self.app.hist.checkpoint(self.t)

    def advance(self):
        step = self.ed.step()
        self.row = max(0, min(len(self.t['rows']) - 1, self.row + step))
        self.show_cursor()

    def put_cell(self, text):
        if self.t['rows'][self.row][self.ch] != text:
            self.checkpoint()
            self.t['rows'][self.row][self.ch] = text
            self.changed()
        self.advance()
        return True

    def put_note(self, n):
        n = max(0, min(NOTE_MAX, n))
        inst = self.ed.instrument_for(self.ch)
        self.put_cell(cell_text(('note', n, inst, None)))
        x = self.app.proj.instrument(inst) if inst else None
        if x is not None:
            self.app.play_note(x, n, self.ch, seconds=min(0.5, note_seconds(x)))
        return True

    def toggle_slide(self):
        c = cell_or_none(self.t['rows'][self.row][self.ch])
        if not c or c[0] == 'off':
            self.app.status('A slide is a note: put a note there first')
            return True
        new = ('slide', c[1]) if c[0] == 'note' else ('note', c[1], self.ed.instrument_for(self.ch), None)
        self.checkpoint()
        self.t['rows'][self.row][self.ch] = cell_text(new)
        self.changed()
        return True

    def set_parts(self, **parts):
        """Sets the instrument or volume of the selected notes, or of the cursor's note."""
        box = self.sel_box() or (self.row, self.ch, self.row, self.ch)
        cells = [(r, ch) for r in range(box[0], box[2] + 1) for ch in range(box[1], box[3] + 1)]
        new = {}
        for r, ch in cells:
            c = cell_or_none(self.t['rows'][r][ch])
            if c and c[0] == 'note':
                inst = parts['inst'] if 'inst' in parts else c[2]
                vol = parts['vol'] if 'vol' in parts else c[3]
                new[(r, ch)] = cell_text(('note', c[1], inst, vol))
        if not new:
            self.app.status('The %s goes with a note: put a note there first' % ('instrument' if 'inst' in parts else 'volume'))
            return True
        self.apply(new)
        if not self.sel:
            self.advance()
        return True

    def apply(self, new):
        """new: {(row, channel): text}. One undo step; nothing when nothing changes."""
        rows = self.t['rows']
        new = {k: v for k, v in new.items() if rows[k[0]][k[1]] != v}
        if not new:
            return
        self.checkpoint()
        for (r, ch), v in new.items():
            rows[r][ch] = v
        self.changed()

    def clear(self):
        box = self.sel_box()
        if box is None:
            c = cell_or_none(self.t['rows'][self.row][self.ch])
            if c and c[0] == 'note' and self.part:
                return self.set_parts(**({'inst': None} if self.part == 1 else {'vol': None}))
            box = (self.row, self.ch, self.row, self.ch)
        self.apply({(r, ch): '' for r in range(box[0], box[2] + 1) for ch in range(box[1], box[3] + 1)})
        return True

    def copy(self):
        box = self.sel_box() or (self.row, self.ch, self.row, self.ch)
        self.app.clip = [[self.t['rows'][r][ch] for ch in range(box[1], box[3] + 1)] for r in range(box[0], box[2] + 1)]
        self.app.status('Copied %d row%s x %d channel%s' % (len(self.app.clip), '' if len(self.app.clip) == 1 else 's',
                                                             len(self.app.clip[0]), '' if len(self.app.clip[0]) == 1 else 's'))
        return True

    def paste(self):
        clip = self.app.clip
        if not clip:
            self.app.status('Nothing copied yet')
            return True
        rows = self.t['rows']
        new = {}
        for dr, line in enumerate(clip):
            for dc, v in enumerate(line):
                r, ch = self.row + dr, self.ch + dc
                if r < len(rows) and ch < 4:
                    new[(r, ch)] = v
        self.apply(new)
        self.sel = ((self.row, self.ch), (min(len(rows) - 1, self.row + len(clip) - 1), min(3, self.ch + len(clip[0]) - 1)))
        self.redraw()
        return True

    def transpose(self, d):
        box = self.sel_box() or (self.row, self.ch, self.row, self.ch)
        new = {}
        for r in range(box[0], box[2] + 1):
            for ch in range(box[1], box[3] + 1):
                c = cell_or_none(self.t['rows'][r][ch])
                if c and c[0] in ('note', 'slide') and 0 <= c[1] + d <= NOTE_MAX:
                    new[(r, ch)] = cell_text((c[0], c[1] + d) + tuple(c[2:]))
        self.apply(new)
        return True

    def insert_row(self):
        rows = self.t['rows']
        if len(rows) >= MAX_ROWS:
            self.app.status('A tune has at most %d rows' % MAX_ROWS)
            return True
        self.checkpoint()
        rows.insert(self.row, list(BLANK_ROW))
        if self.t.get('loop') is not None and self.t['loop'] > self.row:
            self.t['loop'] += 1
        self.changed()
        self.ed.rows_changed()
        return True

    def delete_row(self):
        rows = self.t['rows']
        if len(rows) <= 1:
            return True
        self.checkpoint()
        del rows[self.row]
        if self.t.get('loop') is not None:
            if self.t['loop'] > self.row:
                self.t['loop'] -= 1
            self.t['loop'] = min(self.t['loop'], len(rows) - 1)
        self.row = min(self.row, len(rows) - 1)
        self.changed()
        self.ed.rows_changed()
        return True

    # ---- typing a cell as text
    def edit_text(self):
        self.commit_entry()
        vis = self.visible()
        if not self.top <= self.row < self.top + vis:
            self.show_cursor()
        y = self.lh + 2 + (self.row - self.top) * self.lh
        self.entry = tk.Entry(self, font=self.font, width=self.CELL + 2, bg='#ffffff', relief='flat')
        self.entry.insert(0, self.t['rows'][self.row][self.ch])
        self.entry.select_range(0, 'end')
        self.create_window(self.cell_x(self.ch) - 2, y, window=self.entry, anchor='nw', tags='entry')
        self.entry.focus_set()
        self.entry.bind('<Return>', lambda e: (self.commit_entry(), 'break')[1])
        self.entry.bind('<Escape>', lambda e: (self.cancel_entry(), 'break')[1])
        self.entry.bind('<FocusOut>', lambda e: self.commit_entry())

    def cancel_entry(self):
        if self.entry is not None:
            self.entry.destroy()
            self.entry = None
            self.delete('entry')
            self.focus_set()

    def commit_entry(self):
        if self.entry is None:
            return
        text = self.entry.get().strip()
        try:
            c = parse_cell(text)
        except ValueError as ex:
            self.app.status('Not changed: %s' % ex)
            self.bell()
            self.cancel_entry()
            return
        self.cancel_entry()
        self.apply({(self.row, self.ch): cell_text(c)})

    # ---- playing
    def set_playrow(self, r):
        if r == self.playrow:
            return
        self.playrow = r
        if r is not None and self.ed.follow.get() and not self.top <= r < self.top + self.visible():
            self.top = max(0, r - 2)
        self.redraw()


# ================================================================ a song or sound effect
class TuneEditor(Editor):
    def __init__(self, master, app, loc, kind, i):
        super().__init__(master, app, loc)
        z, proj = app.z, app.proj
        self.kind, self.i = kind, i
        self.t = t = (proj.songs if kind == 'song' else proj.sfx)[i]
        ops = tune_ops(app, kind)
        h = ttk.Frame(self)
        h.pack(fill='x')
        self.heading(h, 'Song' if kind == 'song' else 'Sound effect').pack(side='left')
        Field(h, t['name'], lambda v: ops.rename(i, v), width=16).pack(side='left', padx=z(8))
        ops.buttons(h, i).pack(side='left')

        s = ttk.Frame(self)
        s.pack(fill='x', pady=(z(8), z(2)))
        ttk.Label(s, text='Speed').pack(side='left')
        self.speed = tk.StringVar(value=('%g' % t['speed']))
        sp = ttk.Spinbox(s, from_=1, to=MAX_SPEED, increment=0.25, textvariable=self.speed, width=6, command=self.set_speed)
        sp.bind('<Return>', lambda e: self.set_speed())
        sp.bind('<FocusOut>', lambda e: self.set_speed())
        sp.pack(side='left', padx=z(4))
        self.bpm = ttk.Label(s, width=40)
        self.bpm.pack(side='left')
        ttk.Label(s, text='Rows').pack(side='left', padx=(z(10), 0))
        self.nrows = tk.StringVar(value=str(len(t['rows'])))
        spin(s, self.nrows, 1, MAX_ROWS, self.set_rows, width=6).pack(side='left', padx=z(4))
        if kind == 'song':
            self.loops = tk.BooleanVar(value=t.get('loop') is not None)
            ttk.Checkbutton(s, text='Loop to row', variable=self.loops, command=self.set_loop).pack(side='left', padx=(z(10), 0))
            self.loop = tk.StringVar(value=str(t['loop'] if t.get('loop') is not None else 0))
            spin(s, self.loop, 0, MAX_ROWS - 1, self.set_loop, width=6).pack(side='left', padx=z(4))
        self.length = ttk.Label(s)
        self.length.pack(side='left', padx=z(10))

        e = ttk.Frame(self)
        e.pack(fill='x', pady=z(4))
        ttk.Label(e, text='Instrument').pack(side='left')
        names = [x['name'] for x in proj.instruments]
        self.inst = tk.StringVar(value=self.st.get('inst', names[0] if names else ''))
        cb = ttk.Combobox(e, textvariable=self.inst, values=names, state='readonly', width=14)
        cb.pack(side='left', padx=z(4))
        cb.bind('<<ComboboxSelected>>', lambda ev: (self.st.update(inst=self.inst.get()), self.grid_.focus_set(), self.cursor_moved()))
        ttk.Label(e, text='Octave').pack(side='left', padx=(z(10), 0))
        self.oct = tk.StringVar(value=str(self.st.get('octave', 4 if kind == 'song' else 5)))
        spin(e, self.oct, 0, 8, lambda: self.st.update(octave=self.octave()), width=3).pack(side='left', padx=z(4))
        ttk.Label(e, text='Step').pack(side='left', padx=(z(10), 0))
        self.stp = tk.StringVar(value=str(self.st.get('step', 1)))
        spin(e, self.stp, 0, 16, lambda: self.st.update(step=self.step()), width=3).pack(side='left', padx=z(4))
        ttk.Separator(e, orient='vertical').pack(side='left', fill='y', padx=z(10))
        ttk.Button(e, text='Play', command=lambda: self.play(0)).pack(side='left', padx=1)
        ttk.Button(e, text='Play from cursor', command=lambda: self.play(self.grid_.row)).pack(side='left', padx=1)
        ttk.Button(e, text='Stop', command=app.stop_audio).pack(side='left', padx=1)
        self.follow = tk.BooleanVar(value=self.st.get('follow', True))
        ttk.Checkbutton(e, text='Follow', variable=self.follow, command=lambda: self.st.update(follow=self.follow.get())
                        ).pack(side='left', padx=z(8))

        g = ttk.Frame(self)
        g.pack(fill='both', expand=True, pady=(z(6), 0))
        self.grid_ = TrackerGrid(g, self)
        vs = ttk.Scrollbar(g, orient='vertical', command=self.grid_.yview)
        self.grid_.sb = vs
        self.grid_.pack(side='left', fill='y')
        vs.pack(side='left', fill='y')
        self.info = ttk.Label(self, anchor='w', wraplength=z(1000), justify='left')
        self.info.pack(fill='x', pady=(z(4), 0))
        self.describe()
        self.cursor_moved()
        self.later(50, self.grid_.focus_set)

    # ---- settings
    def octave(self):
        return get_int(self.oct, 0, 8, 4)

    def step(self):
        return get_int(self.stp, 0, 16, 1)

    def change_octave(self, d):
        self.oct.set(str(max(0, min(8, self.octave() + d))))
        self.st['octave'] = self.octave()
        self.app.status('Octave %d' % self.octave())

    def instrument_for(self, ch):
        """The instrument a new note on channel ch gets: the one picked, if it plays on ch; else the one the
        channel played last above the cursor; else the first that plays on ch."""
        proj, kind = self.app.proj, CH_TYPE[ch]
        x = proj.instrument(self.inst.get())
        if x is not None and x['type'] == kind:
            return x['name']
        for r in range(self.grid_.row - 1, -1, -1):
            c = cell_or_none(self.t['rows'][r][ch])
            if c and c[0] == 'note' and c[2] and proj.instrument(c[2]) and proj.instrument(c[2])['type'] == kind:
                return c[2]
        return next((x['name'] for x in proj.instruments if x['type'] == kind), None)

    def set_speed(self):
        try:
            v = round(float(self.speed.get()), 2)
        except ValueError:
            v = self.t['speed']
        v = max(1, min(MAX_SPEED, v))
        v = int(v) if v == int(v) else v
        self.speed.set('%g' % v)
        if v != self.t['speed']:
            self.app.hist.checkpoint(self.t, merge=('speed', id(self.t)))
            self.t['speed'] = v
            self.describe()

    def set_rows(self):
        n = get_int(self.nrows, 1, MAX_ROWS, len(self.t['rows']))
        self.nrows.set(str(n))
        rows = self.t['rows']
        if n == len(rows):
            return
        lost = [r for r in rows[n:] if any(r)]
        if lost and not messagebox.askyesno('Rows', 'Rows %d..%d have notes in them. Cut them off? (Undo brings them back.)'
                                            % (n, len(rows) - 1)):
            self.nrows.set(str(len(rows)))
            return
        self.app.hist.checkpoint(self.t)
        del rows[n:]
        rows.extend(list(BLANK_ROW) for _ in range(n - len(rows)))
        if self.t.get('loop') is not None and self.t['loop'] >= n:
            self.t['loop'] = n - 1
            self.loop.set(str(n - 1))
        self.grid_.row = min(self.grid_.row, n - 1)
        self.grid_.changed()
        self.describe()

    def rows_changed(self):
        self.nrows.set(str(len(self.t['rows'])))
        if self.kind == 'song' and self.t.get('loop') is not None:
            self.loop.set(str(self.t['loop']))
        self.describe()

    def set_loop(self):
        t = self.t
        v = get_int(self.loop, 0, len(t['rows']) - 1, t.get('loop') or 0) if self.loops.get() else None
        if v is not None:
            self.loop.set(str(v))
        if v != t.get('loop'):
            self.app.hist.checkpoint(t, merge=('loop', id(t)))
            t['loop'] = v
            self.grid_.changed()
            self.describe()

    def describe(self):
        t = self.t
        sp = t['speed']
        self.bpm.config(text='frames a row = %.1f BPM at 4 rows a beat' % (900.0 / sp))
        ev, frames, lf = tune_events(self.app.proj, t)
        self.length.config(text='%.2f s, %d events%s' % (frames / 60.0, len(ev),
                                                         ', loops to %.2f s' % (lf / 60.0) if lf >= 0 else ''))

    def cursor_moved(self):
        g = self.grid_
        text = self.t['rows'][g.row][g.ch]
        why = g.bad.get((g.row, g.ch))
        part = ('note', 'instrument', 'volume')[g.part]
        msg = 'Row %d %s %s: %s' % (g.row, CHANNELS[g.ch], part, text or '(empty)')
        c = cell_or_none(text)
        if c and c[0] in ('note', 'slide'):
            kind = CH_TYPE[g.ch]
            if kind == 'noise':
                sh, d = noise_setting(c[1])
                msg += '   noise clock %.0f Hz (shift %d, divisor %d)' % (noise_clock(sh, d), sh, d)
            else:
                msg += '   %.1f Hz, period %d' % (note_hz(c[1]), tone_period(c[1], kind))
        msg += '   time %.2f s' % (row_frame(g.row, self.t['speed']) / 60.0)
        if why:
            msg += '\nProblem: ' + why
        self.info.config(text=msg, foreground='#b00000' if why else '')

    # ---- playing
    def play(self, row):
        self.app.play_tune(self.t, row, self)

    def toggle_play(self):
        if self.app.player.elapsed() is not None:
            self.app.stop_audio()
        else:
            self.play(self.grid_.row)

    def on_key(self, e):
        return self.grid_.key(e)

    def close(self):
        self.grid_.commit_entry()
        super().close()


def make_editor(master, app, loc):
    parts = loc.split('/')
    if loc == 'waves':
        return waves_page(master, app, loc)
    if loc == 'insts':
        return insts_page(master, app, loc)
    if loc in ('songs', 'sfxs'):
        return tunes_page(master, app, loc, 'song' if loc == 'songs' else 'sfx')
    i = int(parts[1])
    if parts[0] == 'wave':
        return WaveEditor(master, app, loc, i)
    if parts[0] == 'inst':
        return InstrumentEditor(master, app, loc, i)
    return TuneEditor(master, app, loc, parts[0], i)


# ================================================================ the project's folder
def open_project(folder):
    """The audio project in folder: (Project, False), or (Project, True) when there was none and a blank one
    was made, the folder too if it did not exist."""
    folder = Path(folder)
    if (folder / INDEX).exists():
        return Project(folder), False
    if folder.exists() and not folder.is_dir():
        raise NotADirectoryError('%s is a file, not a folder' % folder)
    return Project.create(folder), True


class FolderDialog:
    """Asks for the audio project's folder, typed or picked with Browse. wait() returns it (a Path) or None."""

    def __init__(self, root, initial, title='Audio folder'):
        self.result = None
        w = self.w = tk.Toplevel(root)
        w.title(title)
        w.resizable(True, False)
        f = ttk.Frame(w, padding=12)
        f.pack(fill='both', expand=True)
        ttk.Label(f, text='The folder the audio lives in: its JSON files are kept there. A folder that does not '
                  'exist yet is made, with a blank audio project in it.', wraplength=560, justify='left'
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
        elif (p / INDEX).exists():
            text = 'Opens the audio project there.'
        elif p.exists() and not p.is_dir():
            text = 'That is a file, not a folder.'
        elif p.exists():
            text = 'There is no audio project there yet: Open makes a blank one in it.'
        else:
            text = 'That folder does not exist yet: Open makes it, with a blank audio project in it.'
        self.note.config(text=text)
        return text

    def browse(self):
        from tkinter import filedialog
        p = self.folder()
        start = p if p and p.is_dir() else p.parent if p and p.parent.is_dir() else Path.cwd()
        d = filedialog.askdirectory(parent=self.w, initialdir=str(start), title='Audio folder', mustexist=False)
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
    def __init__(self, root, folder):
        self.root, self.folder = root, Path(folder).resolve()
        self.proj = Project(self.folder)
        self.S = max(1.0, root.winfo_fpixels('1i') / 96.0)
        self.hist, self.dirty, self.clip, self.state = History(self), False, None, {}
        self.editor, self.loc = None, None
        self.player = Player()
        self.play_gen, self.playing = 0, None
        self.bg = ttk.Style(root).lookup('TFrame', 'background') or '#f0f0f0'
        self.bold = tkfont.nametofont('TkDefaultFont').copy()
        self.bold.configure(weight='bold')
        self.mono = tkfont.nametofont('TkFixedFont').copy()
        sw, sh = root.winfo_screenwidth(), root.winfo_screenheight()
        root.geometry('%dx%d' % (min(self.z(1400), int(sw * .92)), min(self.z(900), int(sh * .88))))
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
        for seq, fn in (('<Control-s>', self.save), ('<Control-e>', self.export), ('<Control-z>', self.undo),
                        ('<Control-y>', self.redo), ('<Control-Shift-Z>', self.redo), ('<F8>', self.stop_audio),
                        ('<Control-o>', self.open_folder)):
            root.bind_all(seq, lambda e, fn=fn: (fn(), 'break')[1])
        root.bind_all('<Key>', self.key)
        root.protocol('WM_DELETE_WINDOW', self.quit)
        self.title()
        self.rebuild_tree()
        self.open('song/0' if self.proj.songs else 'songs')

    def z(self, n):
        return max(1, int(n * self.S + 0.5))

    def make_menu(self):
        m = tk.Menu(self.root)
        f = tk.Menu(m, tearoff=0)
        f.add_command(label='Open folder...', accelerator='Ctrl+O', command=self.open_folder)
        f.add_separator()
        f.add_command(label='Save', accelerator='Ctrl+S', command=self.save)
        f.add_command(label='Export C', accelerator='Ctrl+E', command=self.export)
        f.add_command(label='Export folder...', command=self.choose_export_dir)
        f.add_command(label='Check for problems', command=self.check)
        f.add_command(label='Write the open song as .wav...', command=self.save_wav)
        f.add_separator()
        self.file_menu = f
        self.show_export_dir()
        f.add_command(label='Reload from disk', command=self.reload)
        f.add_separator()
        f.add_command(label='Quit', command=self.quit)
        m.add_cascade(label='File', menu=f)
        e = tk.Menu(m, tearoff=0)
        e.add_command(label='Undo', accelerator='Ctrl+Z', command=self.undo)
        e.add_command(label='Redo', accelerator='Ctrl+Y', command=self.redo)
        m.add_cascade(label='Edit', menu=e)
        n = tk.Menu(m, tearoff=0)
        for label, what in (('Wave', 'wave'), ('Instrument', 'instrument'), ('Song', 'song'), ('Sound effect', 'sfx')):
            n.add_command(label=label, command=lambda w=what: self.new(w))
        m.add_cascade(label='New', menu=n)
        p = tk.Menu(m, tearoff=0)
        p.add_command(label='Stop', accelerator='F8', command=self.stop_audio)
        m.add_cascade(label='Play', menu=p)
        h = tk.Menu(m, tearoff=0)
        h.add_command(label='Keys', command=lambda: self.text_window('Keys', KEYS))
        m.add_cascade(label='Help', menu=h)
        self.root.config(menu=m)

    # ---- state
    def title(self):
        self.root.title('%saudio - %s' % ('* ' if self.dirty else '', self.folder))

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
        opened = {i for i in self.nodes() if t.item(i, 'open')} or {'songs', 'sfxs', 'insts'}
        t.delete(*t.get_children())

        def add(parent, iid, text):
            t.insert(parent, 'end', iid, text=text, open=iid in opened)
        add('', 'songs', 'Songs (%d)' % len(proj.songs))
        for i, x in enumerate(proj.songs):
            add('songs', 'song/%d' % i, x['name'])
        add('', 'sfxs', 'Sound effects (%d)' % len(proj.sfx))
        for i, x in enumerate(proj.sfx):
            add('sfxs', 'sfx/%d' % i, x['name'])
        add('', 'insts', 'Instruments (%d)' % len(proj.instruments))
        for i, x in enumerate(proj.instruments):
            add('insts', 'inst/%d' % i, '%s  (%s)' % (x['name'], x['type']))
        add('', 'waves', 'Waves (%d)' % len(proj.waves))
        for i, x in enumerate(proj.waves):
            add('waves', 'wave/%d' % i, x['name'])
        if self.loc and t.exists(self.loc):
            t.selection_set(self.loc)
            t.see(self.loc)

    def existing(self, loc):
        p = loc.split('/')
        tries = [loc, {'song': 'songs', 'sfx': 'sfxs', 'inst': 'insts', 'wave': 'waves'}.get(p[0], 'songs'), 'songs']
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
        if cls in TEXT_INPUTS or cls == 'Entry' or self.editor is None:
            return None
        return 'break' if self.editor.on_key(e) else None

    # ---- audio
    def stop_audio(self):
        self.play_gen += 1
        self.player.stop()
        self.playing = None
        grid = getattr(self.editor, 'grid_', None)
        if grid is not None:
            grid.set_playrow(None)

    def play_samples(self, samples, what):
        err = self.player.play(samples)
        self.status('Could not play %s: %s' % (what, err) if err else 'Playing %s' % what)
        return err is None

    def play_note(self, inst, n, ch, seconds=None):
        """A note on its own, the way the console plays it."""
        if inst['type'] == 'wave' and self.proj.wave(inst['wave']) is None:
            self.status('Instrument %s has no wave' % inst['name'])
            return
        self.stop_audio()
        ev = note_events(self.proj, inst, n, ch)
        secs = seconds or note_seconds(inst)
        self.play_samples(render(self.proj, ev, int(secs * 60) + 1, seconds=secs), '%s %s' % (inst['name'], note_name(n)))

    def play_wave(self, w, n=48):
        self.play_note({'name': w['name'], 'type': 'wave', 'wave': w['name'], 'level': 100, 'length': 0}, n, 2, seconds=0.8)

    def play_tune(self, t, row=0, editor=None):
        """Renders t from row (on another thread: a long song takes a moment), then plays it once, and
        once more round its loop. The editor's grid follows it."""
        self.stop_audio()
        gen = self.play_gen
        ev, frames, lf = tune_events(self.proj, t)
        row = max(0, min(row, len(t['rows']) - 1))
        f0 = row_frame(row, t['speed'])
        secs = min(180.0, (frames - f0 + (frames - lf if lf >= 0 else 0)) / 60.0 + (0.0 if lf >= 0 else 0.05))
        out = {}
        proj = self.proj
        waves = {w['name']: wave_samples(w['samples']) for w in proj.waves}

        def work():
            try:
                out['s'] = render(proj, ev, frames, lf, seconds=secs, start_frame=f0, waves=waves)
            except Exception:
                out['err'] = traceback.format_exc()
        th = threading.Thread(target=work, daemon=True)
        th.start()
        self.status('Rendering %s (%.1f s)...' % (t['name'], secs))

        def wait():
            if gen != self.play_gen:
                return
            if th.is_alive():
                self.root.after(30, wait)
                return
            if 'err' in out:
                self.status('Could not render %s' % t['name'])
                self.text_window('Not played', out['err'])
                return
            if self.play_samples(out['s'], t['name']):
                self.playing = (t, f0, frames, lf, gen)
                self.follow_play()
        self.root.after(10, wait)

    def follow_play(self):
        """Moves the grid's play row along with the audio."""
        if self.playing is None or self.playing[4] != self.play_gen:
            return
        t, f0, frames, lf, gen = self.playing
        el = self.player.elapsed()
        grid = getattr(self.editor, 'grid_', None)
        if el is None:
            self.playing = None
            if grid is not None:
                grid.set_playrow(None)
            self.status('')
            return
        f = f0 + int(el * 60)
        if f >= frames and lf >= 0:
            f = lf + (f - frames) % max(1, frames - lf)
        if grid is not None and grid.t is t:
            r = 0
            while r + 1 < len(t['rows']) and row_frame(r + 1, t['speed']) <= f:
                r += 1
            grid.set_playrow(r if f < frames else None)
        self.root.after(25, self.follow_play)

    # ---- commands
    def new(self, what):
        self.commit_field()
        if what == 'wave':
            wave_ops(self).new()
        elif what == 'instrument':
            inst_ops(self).new()
        else:
            tune_ops(self, what).new()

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
        self.show_export_dir()
        loc = self.loc
        self.rebuild_tree()
        self.open(loc)
        self.status(what)

    def show_export_dir(self):
        self.file_menu.entryconfigure(3, label='Export C to %s' % self.proj.settings['export'])

    def set_export_dir(self, path):
        """Makes the project export to path (kept in audio.json, relative to the project)."""
        rel = rel_path(path, self.proj.root)
        if rel != self.proj.settings['export']:
            self.hist.checkpoint(self.proj.settings)
            self.proj.settings['export'] = rel
            self.show_export_dir()
        self.status('Export C goes to %s (%s). Save to keep it.' % (rel, self.proj.export_dir()))

    def choose_export_dir(self):
        from tkinter import filedialog
        d = self.proj.export_dir()
        path = filedialog.askdirectory(title='Where Export C writes the audio', mustexist=False,
                                       initialdir=str(d if d.exists() else self.proj.root))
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
        self.status('Saved %s: %d file%s changed' % (self.folder.name, n, '' if n == 1 else 's'))
        return True

    def export(self):
        self.commit_field()
        bad, written, removed = export(self.proj)
        if bad:
            self.text_window('Not exported', 'The C was not written. Fix these first:\n\n' + '\n'.join(bad))
            return
        self.status('Exported to %s: %d file%s changed%s%s' % (
            self.proj.export_dir(), len(written), '' if len(written) == 1 else 's', ', removed ' + ' '.join(removed) if removed else '',
            '. The audio is not saved yet.' if self.dirty else ''))

    def check(self):
        self.commit_field()
        bad = check(self.proj)
        if bad:
            self.text_window('Problems', '\n'.join(bad))
        else:
            messagebox.showinfo('Check', 'No problems: the audio exports cleanly.')

    def save_wav(self):
        t = getattr(self.editor, 't', None)
        if t is None:
            messagebox.showinfo('Write .wav', 'Open a song or sound effect first.')
            return
        from tkinter import filedialog
        path = filedialog.asksaveasfilename(defaultextension='.wav', initialfile=t['name'] + '.wav',
                                            filetypes=[('Wave audio', '*.wav')])
        if path:
            tune_wav(self.proj, t, path)
            self.status('Wrote ' + path)

    def reload(self):
        if self.dirty and not messagebox.askyesno('Reload', 'Throw away the changes since the last save?'):
            return
        self.stop_audio()
        self.proj.load()
        self.hist.clear()
        self.dirty = False
        self.title()
        self.show_export_dir()
        loc = self.loc
        self.rebuild_tree()
        self.open(loc)
        self.status('Reloaded')

    def open_folder(self):
        """File > Open folder: another audio project, or a new one in a folder typed or picked."""
        self.commit_field()
        if self.dirty:
            r = messagebox.askyesnocancel('Open folder', 'Save the changes to %s first?' % self.folder.name)
            if r is None or (r and not self.save()):
                return
        folder = FolderDialog(self.root, str(self.folder)).wait()
        if folder is not None:
            self.switch_to(folder)

    def switch_to(self, folder):
        """Puts the audio project in folder in the window (making it, when there is none). False if it could not."""
        try:
            proj, made = open_project(folder)
        except (OSError, ValueError, KeyError, TypeError) as ex:
            messagebox.showerror('Not opened', 'The audio in %s could not be opened:\n\n%s' % (folder, ex))
            return False
        self.stop_audio()
        if self.editor is not None:
            self.editor.close()
            self.editor.destroy()
            self.editor = None
        self.folder, self.proj = Path(folder).resolve(), proj
        self.hist.clear()
        self.state, self.loc, self.dirty = {}, None, False
        self.title()
        self.show_export_dir()
        self.rebuild_tree()
        self.open('song/0' if proj.songs else 'songs')
        self.status('%s %s' % ('Made a blank audio project in' if made else 'Opened', self.folder))
        return True

    def quit(self):
        self.commit_field()
        if self.dirty:
            r = messagebox.askyesnocancel('Quit', 'Save the changes to %s first?' % self.folder.name)
            if r is None or (r and not self.save()):
                return
        self.player.close()
        self.root.destroy()

    def text_window(self, title, text):
        w = tk.Toplevel(self.root)
        w.title(title)
        t = tk.Text(w, width=110, height=min(36, text.count('\n') + 3), wrap='word', font='TkFixedFont')
        t.insert('1.0', text)
        t.configure(state='disabled')
        t.pack(fill='both', expand=True, padx=self.z(8), pady=self.z(8))
        ttk.Button(w, text='Close', command=w.destroy).pack(pady=(0, self.z(8)))


# ================================================================ command line
def run_export(folder, out=None):
    proj = Project(folder)
    out = Path(out) if out else proj.export_dir()
    bad, written, removed = export(proj, out)
    if bad:
        print('not exported, the audio has problems:\n  ' + '\n  '.join(bad), file=sys.stderr)
        return 1
    print('exported %s to %s: %d file%s changed%s' % (folder, out, len(written), '' if len(written) == 1 else 's',
                                                      ', removed ' + ' '.join(removed) if removed else ''))
    return 0


def run_check(folder):
    bad = check(Project(folder))
    print('\n'.join(bad) if bad else 'no problems: %s exports cleanly' % folder)
    return 1 if bad else 0


def run_new(folder, out=None):
    if (folder / INDEX).exists():
        print('%s already has an audio project (audio.json); nothing was changed.' % folder, file=sys.stderr)
        return 1
    p = Project.create(folder, out)
    print('made a blank audio project in %s: wave triangle, instruments lead, bass and drum, an empty song; it '
          'exports to %s. Open it in the editor to add to it.' % (folder, p.export_dir()))
    return 0


def run_wav(folder, name, out):
    proj = Project(folder)
    t = next((t for _, t in proj.tunes() if t['name'] == name), None)
    if t is None:
        print('%s has no song or sound effect %s' % (folder, name), file=sys.stderr)
        return 1
    tune_wav(proj, t, out)
    print('wrote', out)
    return 0


def main(argv):
    args = argv[1:]
    cmd = args.pop(0) if args and args[0] in ('export', 'check', 'new', 'wav') else 'edit'
    most = {'export': 2, 'new': 2, 'wav': 3}.get(cmd, 1)
    least = {'wav': 2}.get(cmd, 0)
    if not least <= len(args) <= most or any(a.startswith('-') for a in args):
        print(__doc__.split('\n\n')[2], file=sys.stderr)
        return 2
    if cmd == 'edit':
        return run_editor(Path(args[0]) if args else None)
    if cmd == 'wav' and len(args) == 2:
        args.insert(0, str(DEFAULT_AUDIO))
    folder = Path(args[0]) if args else DEFAULT_AUDIO
    if cmd == 'new':
        return run_new(folder, Path(args[1]) if len(args) > 1 else None)
    if not (folder / INDEX).exists():
        print('%s has no audio project (audio.json). Make a blank one with `new`, or open the folder in the editor.'
              % folder, file=sys.stderr)
        return 1
    if cmd == 'export':
        return run_export(folder, Path(args[1]) if len(args) > 1 else None)
    if cmd == 'wav':
        return run_wav(folder, args[1], Path(args[2]))
    return run_check(folder)


def run_editor(folder=None):
    """The editor on the audio project in folder (made, with a blank project, if there is none). With no
    folder, the project's assets/."""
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
    if folder is None:
        folder = DEFAULT_AUDIO
    try:
        made = open_project(folder)[1]
    except (OSError, ValueError, KeyError, TypeError) as ex:
        messagebox.showerror('Not opened', 'The audio in %s could not be opened:\n\n%s' % (folder, ex))
        root.destroy()
        return 1
    root.deiconify()
    root.lift()     # in front of the terminal it was started from
    root.attributes('-topmost', True)
    root.after(300, lambda: root.winfo_exists() and root.attributes('-topmost', False))
    app = App(root, folder)
    if made:
        app.status('Made a blank audio project in %s' % app.folder)
    root.mainloop()
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
