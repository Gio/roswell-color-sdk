# Roswell Pod Color Development System

**For the Roswell Pod Escape & Roswell Pod Color Escape Systems**

ZENTEC INDUSTRIAL GROUP · Programming Products Division

Product Catalog

---

## 1. General Description

The Roswell Pod Color Development System is a set of programming products for the
Roswell Pod Color Escape System, hereafter the Unit. It permits a program to be
written, illustrated, scored, and tested in full on a general-purpose computer,
under the operating limits of the Unit, prior to transfer to read-only memory
(ROM).

The System consists of three products, each supplied, revised, and documented
separately. This catalog gives the specifications of the Unit, the function and
contents of each product, the conditions under which the products are used
together, and the applicable documentation.

Users are assumed to be familiar with the C programming language. Transfer to ROM
is not covered by this catalog.

## 2. Product Summary

| Part No. | Part Name | Product | Function | Revision | Location |
| --- | --- | --- | --- | --- | --- |
| ZMA8K100SDK | α8/K100-SDK | Roswell Color Software Development Kit | Reproduction of the Unit; firmware source | SDK-v1.0.0 | `sdk/` |
| ZMA8K100EDT | α8/K100-EDT | Roswell Color Asset Editors | Preparation of art and audio as C source | EDT-v1.0.0 | `tools/` |
| ZMA8K100PLC | α8/K100-PLC | Pod Link Cable library | Reproduction of the link port, cable, and adapter | PLC-v1.0.0 | `pod-link/` |

Terms of supply for all products: `LICENSE`.

## 3. Unit Specifications

**Roswell Pod Color Escape System.** Portable game system. Program held on a
plug-in cartridge.

| Item | Specification |
| --- | --- |
| Processing unit | Zentec Microdevices α8/K100 microcontroller. 8-bit data bus, 16-bit address bus |
| Clock | 4.194304 MHz crystal |
| System counter | 16-bit, free-running. Counts the processor clock through a divide-by-16 prescaler; returns to zero once each second |
| Real-time clock | Time of day, read in seconds |
| Display | 160 × 144 picture elements; 60 frames per second |
| Color | 32,768 colors; 56 displayable at one time. 8 background palettes of 4 colors; 8 object palettes of 3 colors and transparent |
| Tiles | 8 × 8 picture elements, 2 bits per element |
| Video memory | 768 tiles (12K bytes), in banks arranged by the program |
| Layers | Background of 32 × 32 tiles, scrolling, repeating at its edges. Opaque window over the background. Palette, reflection, and priority per tile |
| Objects | 40 movable objects, 8 × 8 or 8 × 16 picture elements. Maximum 10 per display line |
| Sound | 5 channels: 2 pulse channels with frequency sweep; 1 wave channel, 32 samples; 2 channels each playing a 24-sample wave or noise. Stereo output; each channel assignable left, right, or both |
| Controls | Direction pad. Buttons A, B, C, and START |
| Cartridge RAM | None, or 4K to 128K bytes, for saved data |
| Link port | Asynchronous serial, 8,192 bits per second. 16-byte receive and transmit buffers. Up to 4 Units through an adapter |

**Compatibility.** The Unit incorporates the earlier Roswell Pod Escape System and
executes its programs. A Roswell Pod program is limited to 384 tiles of video
memory, one background palette, and two object palettes, and writes shades in
place of colors. The firmware displays the shades in a color scheme selected by
the user at start-up. Products in this catalog build programs for either system.
In the products' headers, a Roswell Pod program is designated a DMG program.

Full specifications: [`sdk/README.md`](sdk/README.md) (Unit),
[`pod-link/README.md`](pod-link/README.md) (link port).

## 4. Products

### 4.1 α8/K100-SDK · Roswell Color Software Development Kit

Part No. ZMA8K100SDK. Revision SDK-v1.0.0.

Required for all programs.

**Function.** Reproduces the display, sound generator, controls, and cartridge
RAM of the Unit on the programmer's computer, under the limits of the Unit. A
program that observes those limits under the Kit observes them on the Unit.

**Operation.** The program is compiled for the programmer's computer and reaches
the circuits of the Unit through calls to the Kit's library. The library holds
the program to the Unit's limits and reproduces its peculiarities. Music is
played by the library; its channels are lent to sound effects for their duration.

**Firmware.** Supplied as source and compiled with the program. At power-on,
prepares the Unit as the cartridge header directs, displays the Zentec wordmark,
and transfers control to the program.

**Diagnostic build.** Selected by defining `RC_DEBUG`. Reports each request
ignored, limited, or partly copied, with source file and line. Displays resource
use over the picture.

**Supplied as.** One package:

| Item | Description |
| --- | --- |
| `inc/rcsdk/rc_dev.h` | Library header |
| `lib/rcsdk/librc.a` | Library |
| `inc/bios.h` | Firmware header; cartridge header of the program |
| `bios/bios.c` | Firmware source |
| `inc/raylib/raylib.h`, `lib/raylib/libraylib.web.a` | Host library and header |
| `README.md`, `USAGE.md`, `GUIDE.md`, `LICENSE` | Introduction, reference manual, programming guide, terms of supply |

### 4.2 α8/K100-EDT · Roswell Color Asset Editors

Part No. ZMA8K100EDT. Revision EDT-v1.0.0.

Optional.

**Function.** Preparation of art and audio within the limits of the Unit, and
translation of the result into C source for compilation with the program.

| Model | Prepares |
| --- | --- |
| Art Editor, `arted.py` | Palettes, Roswell Pod color schemes, fonts, tile sets, sprites, metatiles, scenes |
| Audio Editor, `auded.py` | Waves, instruments, songs, sound effects. Preview reproduces the Unit's sound |

**Operation.** The two Editors operate alike. Work is kept as a project of text
files. Export is refused for any project that would not compile or that exceeds
the limits of the Unit. Songs and sound effects are exported for the Unit's five
channels, in the form played by the Kit's library.

**Requirements.** Python 3, standard library. Tk (`tkinter`) for the editor
window; all other commands operate without a display.

**Supplied as.** `arted.py`, `auded.py`, `README.md`, `LICENSE`.

### 4.3 α8/K100-PLC · Pod Link Cable library

Part No. ZMA8K100PLC. Revision PLC-v1.0.0.

Optional. Required only for programs operating on more than one Unit at once.

**Function.** Reproduces the link port, the cable (2 Units), and the adapter (up
to 4 Units), under the limits of the Unit.

**Operation.** Built separately from the Kit. Supplied with its own firmware,
compiled with the program alongside the Kit's firmware.

**Supplied as.** One package:

| Item | Description |
| --- | --- |
| `inc/plc/plc_dev.h` | Library header |
| `lib/plc/libplc.a` | Library |
| `inc/plc_bios.h` | Firmware header; library settings |
| `bios/plc_bios.c` | Firmware source |
| `README.md`, `USAGE.md`, `GUIDE.md`, `LICENSE` | Introduction, reference manual, programming guide, terms of supply |

## 5. Conditions of Combined Use

1. **Assembly.** The Kit and the Link Library are each supplied as a single
   package. The Editors write C source and headers into the program's folders.
   No product depends on the use of another; a program uses only the products it
   requires.
2. **Start-up.** The Kit's firmware runs first and calls `rc_GameStart()`. Without
   the Link Library, the program defines `rc_GameStart()`. With the Link Library,
   the Link Library's firmware defines it, prepares the port, and calls
   `plc_GameStart()`, which the program defines in its place.
3. **Header order.** Each of the program's files includes `bios.h` (cartridge
   header) first, then `plc_bios.h` (Link Library settings) where used. Any other
   order fails to compile.
4. **Folder layout.** The Editors are installed in `tools/` within the program's
   folder. Defaults: projects in `assets/`; C source in `data/art/` and
   `data/audio/`; headers `art.h` and `audio.h` in `inc/`. Exported C is derived
   from the projects and is not to be edited.

## 6. Documentation

| Document | Contents | Order |
| --- | --- | --- |
| [`sdk/README.md`](sdk/README.md) | The Unit, contents of the Kit, principles of operation | 1 |
| [`sdk/GUIDE.md`](sdk/GUIDE.md) | Programming guide: a first program, and each facility of the Unit by example | 2 |
| [`sdk/USAGE.md`](sdk/USAGE.md) | Reference: every function, limit, and data format of the Kit; building the Kit | Reference |
| [`tools/README.md`](tools/README.md) | The Editors, complete | As required |
| [`pod-link/README.md`](pod-link/README.md) | The link port, contents of the Link Library, principles of operation | As required |
| [`pod-link/GUIDE.md`](pod-link/GUIDE.md) | Programming guide: a first linked program, by example | As required |
| [`pod-link/USAGE.md`](pod-link/USAGE.md) | Reference: every function, limit, and setting of the Link Library; building the Link Library | Reference |

## 7. Part and Revision Numbering

**Part names** follow company practice, and are read field by field:

| Field | Meaning | In α8/K100-SDK |
| --- | --- | --- |
| `α8` | Processor or device family | `α8` |
| `/K` | Microcontroller package | `/K` |
| *x* | Controller class | `1` |
| *yy* | Device model | `00` |
| `A`–`Z` | Design revision | None |
| `-`*code* | Three-letter code of the part type | `-SDK`, `-EDT`, `-PLC` |

All products in this catalog are parts of the α8/K100 device, and differ only in
their part-type code.

**Part numbers** are alphanumeric, and are prefixed by the maker's mark, `ZM`
(Zentec Microdevices). The part name follows the mark, written in letters and
digits only: `α8/K100-SDK` becomes `ZMA8K100SDK`.

| Part Name | Part No. |
| --- | --- |
| α8/K100-SDK | ZMA8K100SDK |
| α8/K100-EDT | ZMA8K100EDT |
| α8/K100-PLC | ZMA8K100PLC |

**Revisions.** Each product is revised independently. Revision numbers carry the
part-type code (`SDK-v1.0.0`) to prevent confusion between products. Revisions
listed in this catalog are current at the time of issue.

---

## §About this project

*This section is outside the fiction.*

**Roswell Color** is a fantasy hand-held console. Games are written in C99 and compiled
to WebAssembly with Emscripten, and they run in a web browser, which keeps their saves
in its local storage.

Games call a small C library (`rc_dev.h`) that holds the console's state, enforces
its limits, and draws the picture and generates the audio each frame.

This is the central repository for the SDK and its supplemental tools and
libraries. Each of `sdk/`, `tools/`, and `pod-link/` is a subtree of its own
repository, and is developed there.

### License

Roswell Color is released under the [MIT License](LICENSE).

raylib, which the SDK builds and bundles, is distributed under its own [zlib/libpng
license](https://github.com/raysan5/raylib/blob/master/LICENSE).

### Acknowledgements

Built on [raylib](https://www.raylib.com/) by Ramon Santamaria.

Designed for the [Mall of the Future](https://malloffuture.com).
