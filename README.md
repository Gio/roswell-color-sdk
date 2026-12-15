# Roswell Pod Color Development System

**For the Roswell Pod Escape & Roswell Pod Color Escape Systems**

ZENTEC INDUSTRIAL GROUP

---

## §1.0 Introduction

This document introduces the Roswell Pod Color Development System, hereafter
called the System. It is intended for the programmer who is familiar with the C
programming language and who is to write programs for the Roswell Pod Color
Escape System, hereafter called the Unit.

A program for the Unit is held in read-only memory (ROM), and a program that is in
error cannot be corrected once the ROM is made. The System therefore lets the
programmer write, illustrate, score, and test a program fully on the programmer's
own computer, under the same limits as the Unit, before the program is transferred
to ROM.

The System is supplied in three parts: the Roswell Color Software Development Kit,
hereafter called the Kit; the Roswell Color Asset Editors, hereafter called the
Editors; and the Pod Link Cable library, hereafter called the Link Library. Each
part is maintained separately and is described fully by its own documentation.
This document describes what each part is for, how the parts are joined in a
program, and the order in which their documentation should be read.

The procedures for transfer to ROM are outside the scope of this document.

## §2.0 The Unit

The Roswell Pod Color Escape System is a portable, battery-operated game system.
Its program is held on a plug-in cartridge and is executed by a Zentec
Microdevices α8/K100 microcontroller. The Unit displays 160 by 144 picture
elements in as many as 56 colors at one time, draws its picture from tiles,
palettes, maps, and movable objects, and plays sound on four channels. It is
operated by a direction pad and the buttons A, B, C, and START.

As the Unit shares its microcontroller with the earlier Roswell Pod, it is also
capable of running programs for that system. The System builds programs for
either.

The Unit's characteristics are given in full in the introduction to the Kit.

## §3.0 Contents of the System

| Item | Description |
| --- | --- |
| `sdk/` | The Kit: the library which reproduces the Unit, the source of the Unit's firmware, the reference manual, and the programming guide |
| `tools/` | The Editors: the art editor and the audio editor, which prepare a program's pictures, music, and sound effects as C source |
| `pod-link/` | The Link Library: the link port, by which two to four Units exchange data by cable |
| `LICENSE` | The terms under which the System is released |

### §3.1 The Kit

The Kit is the foundation of the System, and the one part that every program
requires. It reproduces the display, sound generator, controls, clock, and
cartridge RAM of the Unit, and it is subject to the same limits as the Unit. A
program that observes those limits under the Kit will observe them on the Unit.

The Kit does not simulate the processor of the Unit. The program is compiled for
the programmer's computer, and it uses the Unit's circuits by calling the
functions of the Kit's library. The library enforces the Unit's limits and
reproduces its peculiarities, so the program need not.

The Kit also supplies the source of the Unit's firmware. The firmware is compiled
with the program, displays the Zentec wordmark at power-on, prepares the Unit as
the program's cartridge header directs, and then hands control to the program.

### §3.2 The Editors

Pictures and music are not convenient to write by hand as C data. The Editors let
the programmer draw the art and compose the audio under the limits of the Unit,
and translate the result into C source which is compiled into the program
directly.

| Editor | Prepares |
| --- | --- |
| `arted.py` | Palettes, the color schemes of Roswell Pod programs, fonts, tile sets, sprites, metatiles, and scenes |
| `auded.py` | Waves, instruments, songs, and sound effects, with a faithful preview of the Unit's sound |

The two Editors work alike. Each keeps its work as a project of text files, which
is the source of the program's art or audio, and each refuses to export a project
that would not compile or that exceeds the limits of the Unit. The audio editor
also exports a driver, which plays a song and as many as four sound effects at
one time on the Unit's four channels.

### §3.3 The Link Library

Units exchange data through their link ports. A cable joins two ports, and an
adapter joins as many as four. The Link Library reproduces the port, the cable,
and the adapter, under the same limits as the Unit.

The Link Library is a supplement to the Kit. It is built apart from the Kit, and
is required only by a program that is to be played on more than one Unit at once.
It carries its own firmware, which is compiled with the program alongside the
Kit's.

## §4.0 Principles of Operation

The programmer should observe the following before reading further.

**Each part produces a package or C source, and the program joins them.** The Kit
and the Link Library are each built into a package of headers, a library, and
firmware source. The Editors write C source and headers into the program's own
folders. Nothing in one part depends on the program's use of another, and a
program uses only the parts it requires.

**The firmware begins the program.** At power-on the Kit's firmware runs first,
and calls `rc_GameStart()`. A program without the link port defines that function
itself. A program with the link port does not: the Link Library's firmware
defines it, prepares the port, and calls `plc_GameStart()`, which the program
defines in its place.

**The firmware's headers are the program's headers.** Each of the program's own
files includes the Kit's `bios.h` first, which holds the program's cartridge
header, and then, if the program uses the link port, `plc_bios.h`, which holds the
Link Library's settings. The headers refuse to compile in any other order, so
that a file cannot be built as the wrong kind of program.

**The program keeps its art and audio as projects.** The Editors are installed in
a folder `tools/` within the program's own folder. By default they keep their
projects in `assets/`, write their C source to `data/art/` and `data/audio/`, and
write their headers, `art.h` and `audio.h`, to `inc/`. The exported C is derived
from the projects, and is not to be edited.

## §5.0 Order of Reading

The programmer should read the introduction to the Kit first, as it describes the
Unit and the principles by which every part of the System operates. The Editors
and the Link Library are read as the program requires them.

| Document | Read it |
| --- | --- |
| [`sdk/README.md`](sdk/README.md) | First: the Unit, the contents of the Kit, and its principles of operation |
| [`sdk/GUIDE.md`](sdk/GUIDE.md) | Second: a first program, and each of the Unit's facilities by example |
| [`sdk/USAGE.md`](sdk/USAGE.md) | For reference: every function, limit, and data format of the Kit, and the procedure for building it |
| [`tools/README.md`](tools/README.md) | When the program's pictures and sound are prepared |
| [`pod-link/README.md`](pod-link/README.md) | When two or more Units are to be connected |
| [`pod-link/GUIDE.md`](pod-link/GUIDE.md) | Then: a first linked program, by example |
| [`pod-link/USAGE.md`](pod-link/USAGE.md) | For reference: every function, limit, and setting of the Link Library, and the procedure for building it |

## §6.0 Maintenance of the Parts

Each part of the System is revised by itself, and its revisions are numbered by
itself. A part's number is therefore prefixed by the name of the part, as
`SDK-v1.0.0`, so that the numbers of different parts are not confused.

---

## §About this project

*This section is outside the fiction.*

**Roswell Color** is a fantasy console similar in presentation to 8-bit portable
systems of 1989 to 1993. Games are written in C99 and compiled to WebAssembly with
Emscripten, and they run in a web browser. A save is kept in the browser's local
storage.

This is the central repository for the SDK and its supplemental tools and
libraries. Each of `sdk/`, `tools/` and `pod-link/` is a subtree of its own
repository, and is developed there.

### License

Roswell Color is released under the [MIT License](LICENSE).

raylib, which the SDK builds and bundles, is distributed under its own [zlib/libpng
license](https://github.com/raysan5/raylib/blob/master/LICENSE).

### Acknowledgements

Built on [raylib](https://www.raylib.com/) by Ramon Santamaria.

Designed for the [Mall of the Future](https://malloffuture.com).
