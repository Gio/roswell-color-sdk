# Pod Link Cable library: reference

This is the reference for the Pod Link Cable library: every function, limit, and rule of the library
(`plc_dev.h`) and its firmware (`plc_bios.h`, `plc_bios.c`), and the procedure for building the library. The
guide, [`GUIDE.md`](GUIDE.md), shows them in use. The Roswell Color SDK, which the library works alongside,
has its own reference.

1. [Conventions](#1-conventions)
2. [The package and a game's build](#2-the-package-and-a-games-build)
3. [The firmware](#3-the-firmware)
4. [The frame and the line](#4-the-frame-and-the-line)
5. [The port](#5-the-port)
6. [Seats and the adapter](#6-seats-and-the-adapter)
7. [Limits](#7-limits)
8. [The cable in the browser](#8-the-cable-in-the-browser)
9. [Loopback](#9-loopback)
10. [Building the library](#10-building-the-library)

---

## 1. Conventions

**Names.** A name's prefix says whose it is.

| Prefix | Belongs to |
| --- | --- |
| `plc_`, `PLC_` | The library. These are the functions and constants a game uses. |
| `PLC_BIOS_` | The firmware's settings, in `plc_bios.h` |
| `plc__` | The library's functions for the firmware alone, and its internals. A game does not call them. |

**Nothing waits.** No function blocks for the line. A write that cannot be taken is refused, a read with
nothing to read returns `PLC_LINK_EMPTY`, and the line moves bytes only at the edges of a frame
([section 4](#4-the-frame-and-the-line)).

**Nothing reports an error but the status.** Bytes lost on the way in are reported once, by the overrun bit of
`plc_LinkStatus()` ([section 5](#5-the-port)). Bytes sent when no other port is open are not reported: they go
nowhere.

**The library stands alone.** It is built without the SDK, and includes nothing of it. The firmware,
`plc_bios.c`, is the one part that uses the SDK, and it is compiled with the game.

---

## 2. The package and a game's build

`make` builds the library into a package, `plc-v1.0.0/` ([section 10](#10-building-the-library)):

| Path | Contents |
| --- | --- |
| `inc/plc_bios.h` | The firmware's header. Its top holds the library's settings, which each game sets for itself. |
| `inc/plc/plc_dev.h` | The library's header |
| `lib/plc/libplc.a` | The library |
| `bios/plc_bios.c` | The firmware's source |
| `README.md`, `USAGE.md`, `GUIDE.md`, `LICENSE` | The introduction, this reference, the guide, and the license |

A linked game is built as any game of the SDK, with four things added:

1. **Its own source** includes `bios.h`, then `plc_bios.h`, in place of `plc_dev.h`. `plc_bios.h` reads the
   settings and then includes `plc_dev.h`. A file that includes `plc_bios.h` before `bios.h`, or `plc_dev.h`
   before `plc_bios.h`, stops the build.
2. **Its own copy of `plc_bios.h`**, with the settings as the game wants them. The folder that holds it goes
   ahead of the package's `inc/` on the include path, so that `plc_bios.c` compiles against the game's copy.
3. **The firmware, `bios/plc_bios.c`**, compiled with the game's files, alongside the SDK's `bios.c`, and with
   the same settings.
4. **The library**, `libplc.a`, linked with the SDK's libraries.

With the SDK's package in `rcsdk-v1.0.0/`, this one in `plc-v1.0.0/`, and the game's files, its `bios.h` and
`plc_bios.h` among them, in the current folder:

```sh
emcc -std=c99 -O2 -I. \
    -Ircsdk-v1.0.0/inc -Ircsdk-v1.0.0/inc/rcsdk \
    -Iplc-v1.0.0/inc -Iplc-v1.0.0/inc/plc \
    game.c rcsdk-v1.0.0/bios/bios.c plc-v1.0.0/bios/plc_bios.c \
    plc-v1.0.0/lib/plc/libplc.a \
    rcsdk-v1.0.0/lib/rcsdk/librc.a rcsdk-v1.0.0/lib/raylib/libraylib.web.a \
    -sUSE_GLFW=3 -o game.html
```

---

## 3. The firmware

The library's firmware joins the link port to the console. It is supplied as source, `bios/plc_bios.c`, and
is compiled into the game alongside the SDK's firmware.

### The hand-over

The firmware defines `rc_GameStart()`, which the SDK's firmware calls at the hand-over, after power-on and
after each soft reset. It:

1. Closes the port, empties both buffers, clears the overrun bit, and starts the line's 10-second cycle
   ([section 4](#4-the-frame-and-the-line)) over.
2. Tells the library whether a loopback plug is fitted ([section 9](#9-loopback)).
3. Calls `plc_GameStart()`.

The game therefore starts with its port closed. A seat the page already holds is kept
([section 6](#6-seats-and-the-adapter)).

**A soft reset.** `bios_Again()` runs the SDK's boot sequence before the next hand-over. Through the sequence
the game's frame function, and with it the line, does not run, but the port stays open until the hand-over
closes it. The other seats see it open meanwhile, and the bytes they send it wait on the line
([section 7](#7-limits)).

**The frame rate.** The firmware does not build if `PLC_FRAME_RATE` differs from the SDK's `RC_FRAME_RATE`.

### Settings

The top of `plc_bios.h` holds the library's settings.

| Setting | What it is |
| --- | --- |
| `PLC_BIOS_LOOPBACK` | Defined, a loopback plug takes the place of the cable, in a debug build only ([section 9](#9-loopback)) |

### Functions

`void plc_GameStart(void)`
: The game's entry point, which the game defines in place of `rc_GameStart()`. The firmware calls it at the
  hand-over, inside a frame.

`void plc_Run(rc_FrameFn Frame, void *User)`
: Makes `Frame` the game's frame function, called once each frame with `User`, with the line run around it
  ([section 4](#4-the-frame-and-the-line)). It takes the place of `rc_Run()`, which it calls, and takes effect
  from the next frame. `NULL` does nothing.

### The firmware's own functions

These are the library's functions for the firmware. A game does not call them.

`void plc__Init(bool Loopback)`
: Closes the port, empties the buffers, and restarts the line's cycle. `Loopback` says whether a loopback plug
  is fitted; it takes effect when the port is first opened.

`void plc__FrameStart(void)`
: Moves the frame's bytes from the line into the receive buffer. Called before the game's frame.

`void plc__FrameEnd(void)`
: Sends the frame's bytes from the transmit buffer, and advances the line's cycle. Called after the game's
  frame.

---

## 4. The frame and the line

The line runs at 8,192 baud. A byte is 10 bits on the line: a start bit, 8 data bits, and a stop bit, so the
line carries 819.2 bytes each second. It is run in game time, once each frame, around the game's frame
function:

1. **Receive.** If the port is open, up to the frame's share of the line is moved from the line into the
   receive buffer. A byte that finds the buffer full is lost, and sets the overrun bit.
2. The game's frame function runs.
3. **Send.** Up to the frame's share of the line is taken from the transmit buffer and sent.

**The frame's share.** 8,192 bytes take exactly 600 frames, 10 seconds. The share of each frame is counted
from the start of that cycle, so it is 13 or 14 bytes, and exactly 8,192 bytes cross the line in each
10 seconds.

**When a byte arrives.** A byte written during a frame leaves at the end of that frame, and is received at the
start of a later frame: the next, if the line is not behind.

**Only `plc_Run()` runs the line.** A frame function installed by `rc_Run()` directly is not wrapped, and the
line stands still while it runs: nothing is received or sent, and bytes for this port wait on the line.

---

## 5. The port

`void plc_LinkOpen(void)`
: Opens the port. The first time, it also plugs the cable in ([section 8](#8-the-cable-in-the-browser)), and
  the page seeks a seat. Opening an open port does nothing.

`void plc_LinkClose(void)`
: Closes the port, empties both buffers, and clears the overrun bit. Bytes that arrive while the port is closed
  are discarded. The page keeps its seat. Closing a closed port does nothing.

`uint8_t plc_LinkStatus(void)`
: The port's status, as bits. Reading it clears the overrun bit, so a game reads it once each frame and keeps
  the value.

| Bit | Value | Set when |
| --- | --- | --- |
| `PLC_LINK_CONNECTED` | `0x01` | This port is open, and so is another seat's |
| `PLC_LINK_RX_READY` | `0x02` | A byte waits in the receive buffer |
| `PLC_LINK_TX_READY` | `0x04` | The port is open and the transmit buffer has room |
| `PLC_LINK_OVERRUN` | `0x08` | A byte has been lost since the status was last read |

`bool plc_LinkWrite(uint8_t Byte)`
: Places `Byte` in the transmit buffer, to go to every other seat. False, placing nothing, if the port is
  closed or the buffer is full. A byte sent when no other port is open goes nowhere.

`int plc_LinkRead(int *Seat)`
: Takes the next byte from the receive buffer, in the order the bytes arrived, and returns it, 0 to 255. If
  `Seat` is not `NULL`, it receives the seat that sent the byte. Returns `PLC_LINK_EMPTY`, leaving `Seat`
  alone, when the buffer is empty.

`int plc_LinkSeat(void)`
: This page's seat, 0 to 3, or `PLC_LINK_NO_SEAT` before it holds one.

`uint8_t plc_LinkPartners(void)`
: A bit for each other seat whose port is open: bit 0 for seat 0, to bit 3 for seat 3. This page's own seat is
  not included, except with a loopback plug ([section 9](#9-loopback)). 0 while this page's port is closed.

---

## 6. Seats and the adapter

As many as four consoles share the line through the adapter, one to a seat, numbered 0 to 3.

- **Writes go to every other seat.** There is no addressing: a byte meant for one seat reaches all, and a game
  that needs addressing puts it in its own bytes.
- **Reads say who sent.** Each received byte carries its sender's seat. Bytes from different seats are
  received in the order they arrived, mixed together.
- **The line is shared.** The frame's share of the line, 13 or 14 bytes, is what the port receives in a frame
  from all seats together ([section 7](#7-limits)).
- **A seat is the page's, not the port's.** A page takes a seat once its cable is plugged in, and holds it
  while the page is open, through closing and reopening the port and through soft resets.

How a page takes its seat depends on the cable ([section 8](#8-the-cable-in-the-browser)).

---

## 7. Limits

| Limit | Value |
| --- | --- |
| Line | 8,192 baud; 10 bits a byte; 819.2 bytes a second; 13 or 14 bytes a frame |
| Receive buffer | 16 bytes |
| Transmit buffer | 16 bytes |
| Seats | 4 (`PLC_LINK_SEATS`) |
| Bytes waiting on the line for this port | 1,024, 1.25 seconds of the line |
| Frame rate | 60 frames a second (`PLC_FRAME_RATE`), the console's |

**Losing bytes.** A byte is lost, and the overrun bit set, in two places:

1. **At the receive buffer.** Each frame moves up to 14 bytes in, but the buffer holds 16. A game that reads
   fewer bytes than arrive fills it within a few frames. A game that reads its buffer empty each frame does not
   lose bytes here.
2. **On the line.** Bytes sent to this port that the line has not yet carried wait for it, up to 1,024 of them.
   They pile up when the other seats together send more than 13.65 bytes a frame on average, or when the line
   stands still: while the port is open but the line is not run, as through a soft reset's boot sequence or
   under `rc_Run()`. Beyond 1,024, arriving bytes are lost.

Closing the port discards the bytes waiting for it on the line, and empties both buffers.

**Sending.** Each frame sends up to 14 bytes from the transmit buffer. A game that writes more waits for room:
`plc_LinkWrite()` refuses bytes while the buffer is full, and `PLC_LINK_TX_READY` is clear.

---

## 8. The cable in the browser

The cable is plugged in the first time the game opens its port, and stays plugged until the page closes. The
page picks it by setting `Module.plcLinkTransport` before the program starts:

| Value | The cable |
| --- | --- |
| `"local"`, the default | A `BroadcastChannel` named `plc.link`, between pages of the same site in the same browser |
| `"relay"` | Between browsers, through a WebSocket server that seats pages in a room by code. Not yet built: the cable stays unplugged. |

Any other value is taken as `"local"`. A browser without `BroadcastChannel` leaves the cable unplugged. An
unplugged cable has no seat and no partners, and what is sent on it goes nowhere. The library reports an
unplugged cable in the browser's console:

```
[plc] the relay link is not built yet; the link cable stays unplugged
[plc] this browser has no BroadcastChannel; the link cable stays unplugged
```

### The local cable

**Taking a seat.** A newly plugged page asks who is seated, and the seated pages answer. A quarter of a second
later, it takes the lowest free seat and announces it. Should two pages announce one seat together, one of
them gives way and takes another free seat, so a seat can change in its first moments.

**Leaving.** A page leaves its seat when it is closed or navigated away from. The seat becomes free, and a page
without one takes it.

**A fifth page** finds no free seat, and holds none until a seated page leaves.

**Before a seat.** A page without a seat sends nothing, the opening of its port included. Once seated, it
announces whether its port is open.

**Messages.** Pages send each other messages of five kinds over the channel:

| Message | Meaning |
| --- | --- |
| `hello` | A new page asks who is seated |
| `seat` | The sender holds a seat, and says whether its port is open |
| `bye` | The sender leaves its seat |
| `port` | The sender's port has opened or closed |
| `data` | Bytes from the sender's line |

---

## 9. Loopback

A loopback plug joins the port to itself, so that a linked game can be tried in one page. It is fitted by
defining `PLC_BIOS_LOOPBACK` in the game's `plc_bios.h`, and takes effect only in a debug build, with
`RC_DEBUG` defined, as the SDK's reference describes in its section on debug builds. A release build ignores
the setting and plugs in the cable.

With the plug fitted:

- The page holds seat 0 at once, and `"local"` and `"relay"` are not used.
- The page is its own partner. While its port is open, `plc_LinkPartners()` has bit 0 set, and
  `PLC_LINK_CONNECTED` is set.
- Each byte sent returns to the page's own receive buffer, from seat 0, in the next frame, under the line's
  limits.

Like `RC_DEBUG`, the setting must reach `plc_bios.c`: it is read there, from the game's copy of `plc_bios.h`.

---

## 10. Building the library

### Requirements

- Emscripten (`emcc` and `emar`) on the `PATH`
- GNU Make and `tar`
- `gzip` and `lzip`, for `make dist`

The library needs nothing of the SDK to build.

### Targets

Run `make` at the root of the repository. The paths in this section are relative to it.

| Target | What it does |
| --- | --- |
| `make`, `make release` | Builds the library, and puts the package together in `plc-v1.0.0/` |
| `make plc` | Builds the library alone, as `build/libplc.a` |
| `make dist` | Packs the package as `plc-v1.0.0.tar`, `plc-v1.0.0.tar.gz`, and `plc-v1.0.0.tar.lz` |
| `make clean` | Removes `build/` and the package |
| `make distclean` | Removes these and the packs |

The library is compiled with `-std=c99 -Wall -Wextra -O2`.

> **Note:** make reads `.RECIPEPREFIX` as a single byte, so `GNUmakefile` must stay in ISO 8859-1
> (Windows-1252). If `make` fails with "permission denied", check that your editor has not saved it as UTF-8.

### The package

```
plc-v1.0.0/
├── inc/
│   ├── plc_bios.h
│   └── plc/plc_dev.h
├── lib/
│   └── plc/libplc.a
├── bios/
│   └── plc_bios.c
├── README.md
├── USAGE.md
├── GUIDE.md
└── LICENSE
```

### The repository

| Path | Contents |
| --- | --- |
| `GNUmakefile` | The library's build |
| `inc/plc_dev.h` | The library's header |
| `src/` | The library's source: `link.c`, the port and the line, and `platform.c`, the cable in the browser, which builds only with `emcc`; `internal.h` is shared between them |
| `bios/` | The firmware: `plc_bios.c` and `plc_bios.h` |
| `README.md`, `USAGE.md`, `GUIDE.md`, `LICENSE` | The introduction, this reference, the guide, and the license |
| `build/`, `plc-v1.0.0/` | Built files |
