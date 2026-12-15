# Pod Link Cable library

**For the Roswell Pod Color Escape System**

ZENTEC INDUSTRIAL GROUP

---

## §1.0 Introduction

This document introduces the Pod Link Cable library, hereafter called the
Library. It is intended for the programmer who writes programs for the Roswell
Pod Color Escape System, hereafter called the Unit, with the Roswell Color
Software Development Kit, hereafter called the Kit, and who is to have those
programs exchange data between Units.

Units exchange data through their link ports. A cable joins two ports, and an
adapter joins as many as four. The Library reproduces the port, the cable, and
the adapter, under the same limits as the Unit, and a program that observes
those limits under the Library observes them on the Unit.

The Library stands apart from the Kit, and is built without it. The two are
joined by the Library's firmware, which is compiled with the program.

## §2.0 The Link Port

The link port is an asynchronous serial port, and the same port as that of the
Roswell Pod. Its principal characteristics are as follows.

| Section | Characteristics |
| --- | --- |
| **Line** | 8,192 bits per second: 819.2 bytes each second, or 13 or 14 in each frame |
| **Buffers** | A receive buffer and a transmit buffer of 16 bytes each |
| **Seats** | As many as 4 Units, which share the line through an adapter |
| **Status** | Four bits: connected, receive ready, transmit ready, and overrun |

A byte that the program writes goes to every other Unit on the adapter, and each
byte that the program reads says which Unit sent it.

## §3.0 Contents of the Library

The Library is supplied as a single package, which is built from the Library's
source and holds the following.

| Item | Description |
| --- | --- |
| `inc/plc/plc_dev.h` | The header of the Library, which declares every function the program may call |
| `lib/plc/libplc.a` | The Library |
| `inc/plc_bios.h` | The firmware's header, which also holds the Library's settings |
| `bios/plc_bios.c` | The source of the Library's firmware |
| `README.md` | This introduction |
| `USAGE.md` | The reference manual |
| `GUIDE.md` | The programming guide |
| `LICENSE` | The terms under which the Library is supplied |

## §4.0 Principles of Operation

The programmer should observe the following before reading further.

**The line runs in frames.** The port receives at the start of each frame and
sends at its end. A byte that the program writes is therefore read by the other
Units in a later frame, and a byte that arrives to a full buffer is lost.

**The program polls the port.** It reads the status once each frame, and acts on
the bits returned.

**No function waits.** A request that cannot be taken is refused, and a read of
an empty buffer returns at once.

**The program does not begin at `rc_GameStart()`.** The Library's firmware
defines it, prepares the port, and calls `plc_GameStart()`, which the program
defines.

**The program installs its frame with `plc_Run()`,** in place of `rc_Run()`.
A frame installed by `rc_Run()` directly does not run the line.

The firmware is supplied as source, and is compiled with the program, alongside
the Kit's firmware.

## §5.0 Testing a Program

A loopback plug joins the Unit's link port to itself, so that a program may be
tested on one Unit. It is fitted by a setting of the firmware, and takes effect
only in the Kit's diagnostic build, with `RC_DEBUG` defined.

## §6.0 Further Reading

[`USAGE.md`](USAGE.md) is the reference manual. It describes every function,
limit, and setting of the Library and its firmware, the cable as the browser
provides it, and the procedure for building the Library.

[`GUIDE.md`](GUIDE.md) is the programming guide. It proceeds by example, from a
first linked program through seats, messages of several bytes, the sharing of
the line, and testing on one Unit, to the preparation of a revised firmware.

---

## About this project

The **Roswell Pod Link Cable** library is a component of the **Roswell Color Software Development Kit** and intended to expand the Kit to allow development of games with multiplayer capability of up to three additional players.

The **Roswell Pod Escape System** and the **Roswell Pod Color Escape System** are fantasy handheld consoles.

### License

The Pod Link Cable library is released under the [MIT License](LICENSE).

### Acknowledgements

Designed for the [Mall of the Future](https://malloffuture.com).
