# Roswell Color Software Development Kit

**For the Roswell Pod Color Escape System**

ZENTEC INDUSTRIAL GROUP

---

## §1.0 Introduction

This document introduces the Roswell Color Software Development Kit, hereafter
called the Kit. It is intended for the programmer who is familiar with the C
programming language and who is to write programs for the Roswell Pod Color Escape
System, hereafter called the Unit.

The cost of a read-only memory (ROM) is fixed at the time it is made, and a
program that is in error cannot be corrected afterward. The Kit therefore lets the
programmer write and test a program fully before the program is transferred to
ROM. It reproduces the display, sound generator, and controls of the Unit on the
programmer's own computer, and it is subject to the same limits as the Unit. A
program that observes those limits under the Kit will observe them on the Unit.

The Kit does not simulate the processor of the Unit. The program is compiled for
the programmer's computer, and it uses the Unit's circuits by calling the
functions of the Kit's library. The library enforces the Unit's limits and
reproduces its peculiarities, so the program need not.

The procedures for transfer to ROM are outside the scope of this document.

## §2.0 The Unit

The Roswell Pod Color Escape System is a portable, battery-operated game system.
Its program is held on a plug-in cartridge, and is executed by a Zentec
Microdevices α8/K100 microcontroller, which has an 8-bit data bus and a 16-bit
address bus. Its principal characteristics are as follows.

| Section | Characteristics |
| --- | --- |
| **Display** | 160 by 144 picture elements, refreshed 60 times per second |
| **Color** | 32,768 colors, of which as many as 56 can be displayed at one time. 8 background palettes of 4 colors each, and 8 object palettes of 3 colors each plus transparent |
| **Tiles** | Pictures are made from tiles of 8 by 8 picture elements at 2 bits each. The video memory holds 768 tiles (12K bytes), in banks the program arranges itself |
| **Layers** | A background of 32 by 32 tiles that scrolls and wraps at its edges, and an opaque window over it. Each tile on a layer has its own palette, reflection, and priority |
| **Objects** | 40 movable objects of 8 by 8 or 8 by 16 picture elements, at most 10 on any one line of the display |
| **Sound** | 4 channels: a pulse channel with frequency sweep, a second pulse channel, a wave channel of 32 samples, and a noise channel. Stereo output, with each channel assignable to the left, the right, or both |
| **Controls** | A direction pad and four buttons: A, B, C, and START |
| **Cartridge RAM** | None, or from 4K to 128K bytes of battery-backed RAM for the program's saved data |

The Unit also keeps the time of day in a real-time clock, which the program reads
in seconds. The microcontroller is driven by a 4.194304 MHz crystal, and its
16-bit free-running counter counts the processor clock through a divide-by-16
prescaler, returning to zero once each second. The Kit's library provides
functions for music and for sound effects, which share the four channels.

### §2.1 The Roswell Pod

As the earlier Roswell Pod Portable Escape System, hereafter called the Roswell
Pod, shares its microcontroller with the Unit, the Unit is capable of running
programs for that system. A program for the Roswell Pod is held to half the video
memory (384 tiles), one background palette, and two object palettes, and it writes
shades rather than colors. The Unit's firmware converts these shades to colors by
a color scheme which the user selects.

The Kit builds programs for either system. Its headers call a Roswell Pod program
a DMG program.

## §3.0 Contents of the Kit

The Kit is supplied in two parts. The first is the library package, which is built
from the `sdk/` folder and holds the following.

| Item | Description |
| --- | --- |
| `inc/rcsdk/rc_dev.h` | The header of the Kit's library, which declares every function the program may call |
| `lib/rcsdk/librc.a` | The Kit's library |
| `inc/bios.h` | The firmware's header, which also serves as the program's cartridge header |
| `bios/bios.c` | The source of the Unit's firmware |

The second accompanies the package, and holds the editors and the manuals.

| Item | Description |
| --- | --- |
| `tools/` | The art editor and the audio editor |
| `USAGE.md` | The reference manual |
| `GUIDE.md` | The programming guide |

The art editor prepares tiles, palettes, maps, and the color schemes of Roswell
Pod programs. The audio editor prepares music and sound effects. Each writes C
source which is compiled into the program directly.

## §4.0 Principles of Operation

The programmer should observe the following before reading further.

**The program does not draw the display.** It places tiles, palettes, maps, and
objects in the video memory, and the display circuits draw them 60 times each
second. Nothing changes until the program changes it, and only that which moves
need be written again.

**No function returns an error.** The circuits of the Unit do not refuse a
request, and neither does the Kit. An index out of range is ignored. A value out
of range is limited to the nearest legal value. A block which only partly fits is
partly copied. The cartridge RAM is the one exception, since its storage can fail;
its functions report failure.

**The program does not begin at `main()`.** The firmware begins at power-on. It
displays the Zentec wordmark, prepares the Unit as the cartridge header directs,
and opens the cartridge RAM. It then calls `rc_GameStart()`, which the program
defines. While the wordmark is displayed, the user can hold A, B, and C together
to select the color scheme of a Roswell Pod program.

The firmware is supplied as source and is compiled with the program, as it is not
a part of the library. The programmer may therefore read what the Unit does before
the program begins, and may test a program under a revised firmware without change
to the library.

## §5.0 Testing a Program

The Kit can be built for diagnosis by defining `RC_DEBUG`. The diagnostic build
reports each request that was ignored, limited, or partly copied, together with
the source file and line which made it. It also displays the use of the Unit's
resources on the screen, and provides functions to inspect the state of the
display, the sound generator, and the cartridge RAM.

A program should be tested under the diagnostic build before it is considered for
transfer to ROM.

## §6.0 Further Reading

[`USAGE.md`](USAGE.md) is the reference manual. It describes every function,
limit, and data format of the Kit, and the procedure for building the Kit itself.

[`GUIDE.md`](GUIDE.md) is the programming guide. It proceeds by example, from a
first program through art, music, saved data, and Roswell Pod programs, to the
preparation of a revised firmware.

---

## §About this project

*This section is outside the fiction.*

**Roswell Color** is a fantasy console similar in presentation to 8-bit portable
systems of 1989 to 1993, and built using an 8-bit custom microcontroller. Games
are written in C99 and compiled to WebAssembly with Emscripten, and they run in a
web browser. A save is kept in the browser's local storage.

It is not an emulator: there are no registers or memory maps to poke. Games call a
small, retained-mode C API (`rc_dev.h`) that enforces the hardware's limits and
reproduces its quirks.

### License

Roswell Color is released under the [MIT License](LICENSE). raylib, which the SDK
builds and bundles, is distributed under its own [zlib/libpng
license](https://github.com/raysan5/raylib/blob/master/LICENSE).

### Acknowledgements

Built on [raylib](https://www.raylib.com/) by Ramon Santamaria.

Designed for the [Mall of the Future](https://malloffuture.com).
