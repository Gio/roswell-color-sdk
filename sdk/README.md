# Roswell Color Software Development Kit

**For the Roswell Pod Color Escape System**

ZENTEC INDUSTRIAL GROUP

---

## §1.0 Introduction

This document introduces the Roswell Color Software Development Kit, hereafter
called the Kit. It is intended for the programmer who is familiar with the C
programming language and who is to write programs for the Roswell Pod Color Escape
System, hereafter called the Unit.

A program that is in error cannot be corrected once it is held in a read-only
memory (ROM). The Kit therefore lets the programmer write and test a program fully
beforehand, on the programmer's own computer. It reproduces the display, the sound
generator, the controls, and the cartridge RAM of the Unit, under the same limits
as the Unit, and a program that observes those limits under the Kit observes them
on the Unit.

The program is compiled for the programmer's computer, and reaches the circuits of
the Unit by calling the functions of the Kit's library. The library holds the
program to the Unit's limits and reproduces its peculiarities.

## §2.0 The Unit

The Unit is a portable game system. Its program is held on a plug-in cartridge.
Its principal characteristics are as follows.

| Section | Characteristics |
| --- | --- |
| **Display** | 160 by 144 picture elements, drawn 60 times each second |
| **Color** | 32,768 colors, of which as many as 56 can be displayed at one time: 8 background palettes of 4 colors each, and 8 object palettes of 3 colors each and transparent |
| **Tiles** | Pictures are made from tiles of 8 by 8 picture elements, at 2 bits each. The video memory holds 768 tiles, in banks which the program arranges itself. |
| **Layers** | A background of 32 by 32 tiles, which scrolls and repeats at its edges, and an opaque window over it. Each tile on a layer has its own palette, reflection, and priority over the objects. |
| **Objects** | 40 movable objects of 8 by 8 or 8 by 16 picture elements, of which at most 10 are drawn on any one line |
| **Sound** | 5 channels: two pulse channels with frequency sweep, a wave channel of 32 samples, and two channels which each play a wave of 24 samples or noise. Stereo output, each channel to the left, the right, or both. |
| **Controls** | A direction pad and four buttons: A, B, C, and START |
| **Cartridge RAM** | None, or from 4K to 128K bytes, for the program's saved data |

The Unit also keeps the time of day, which the program reads in seconds. Its
microcontroller is driven by a 4.194304 MHz crystal, and has a 16-bit
free-running counter that returns to zero once each second. The Kit's library
plays music by itself, and lends the music's channels to the program's sound
effects for as long as they last.

### §2.1 The Roswell Pod

The Unit holds within it the earlier Roswell Pod Escape System, hereafter called
the Roswell Pod, and runs programs written for that system. A program for the
Roswell Pod has half the video memory (384 tiles), one background palette, and two
object palettes, and it writes shades rather than colors. The Unit's firmware
shows the four shades in the colors of a scheme, which the user selects as the
Unit starts.

The Kit builds programs for either system. Its headers call a Roswell Pod program
a DMG program.

## §3.0 Contents of the Kit

The Kit is supplied as a single package, which is built from the Kit's source and
holds the following.

| Item | Description |
| --- | --- |
| `inc/rcsdk/rc_dev.h` | The header of the Kit's library, which declares every function the program may call |
| `lib/rcsdk/librc.a` | The Kit's library |
| `inc/bios.h` | The firmware's header, which also serves as the program's cartridge header |
| `bios/bios.c` | The source of the Unit's firmware |
| `inc/raylib/raylib.h`, `lib/raylib/libraylib.web.a` | The library through which the Kit reaches the programmer's computer, and its header |
| `README.md` | This introduction |
| `USAGE.md` | The reference manual |
| `GUIDE.md` | The programming guide |
| `LICENSE` | The terms under which the Kit is supplied |

## §4.0 Principles of Operation

The programmer should observe the following before reading further.

**The program does not draw the display.** It places tiles, palettes, maps, and
objects in the video memory, and the display circuits draw them 60 times each
second, as they stand when the program's work for that frame is done. Nothing
changes until the program changes it, and only that which moves need be written
again.

**No function returns an error.** The circuits of the Unit do not refuse a
request, and neither does the Kit. An index out of range is ignored. A value out
of range is limited to the nearest legal value. A block which only partly fits is
partly copied. The cartridge RAM is the one exception, since its storage can fail;
its functions report failure.

**The program does not begin at `main()`.** The firmware begins at power-on. It
prepares the Unit as the cartridge header directs and displays the Zentec
wordmark, during which the user of a Roswell Pod program selects its color scheme.
It then opens the cartridge RAM and calls `rc_GameStart()`, which the program
defines.

The firmware is supplied as source, and is compiled with the program. The
programmer may therefore read what the Unit does before the program begins, and
may test a program under a revised firmware without change to the library.

## §5.0 Testing a Program

A program built with `RC_DEBUG` defined is a diagnostic build. It reports each
request that was ignored, limited, or partly copied, together with the source file
and line which made it, and each object that the limit of 10 to a line keeps from
being drawn. It displays the use of the Unit's resources over the picture, and
provides functions which inspect the display, the sound generator, and the
controls.

A program should be tested under the diagnostic build before it is considered for
transfer to ROM.

## §6.0 Further Reading

[`USAGE.md`](USAGE.md) is the reference manual. It describes every function,
limit, and data format of the Kit, the firmware, and the procedure for building
the Kit itself.

[`GUIDE.md`](GUIDE.md) is the programming guide. It proceeds by example, from a
first program through tiles, sound, the controls, saved data, and Roswell Pod
programs, to the preparation of a revised firmware.

---

## §About this project

*This section is outside the fiction.*

**Roswell Color** is a fantasy console similar in presentation to 8-bit portable
systems of 1989 to 1993. Games are written in C99 and compiled to WebAssembly with
Emscripten, and they run in a web browser, which keeps their saves in its local
storage.

Games call a small C library (`rc_dev.h`) that holds the console's state, enforces
its limits, and draws the picture and generates the audio each frame.

### License

Roswell Color is released under the [MIT License](LICENSE). raylib, which the SDK
builds and bundles, is distributed under its own [zlib/libpng
license](https://github.com/raysan5/raylib/blob/master/LICENSE).

### Acknowledgements

Built on [raylib](https://www.raylib.com/) by Ramon Santamaria.

Designed for the [Mall of the Future](https://malloffuture.com).
