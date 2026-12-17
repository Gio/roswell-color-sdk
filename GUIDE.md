# Pod Link Cable library: guide

This guide shows, by example, how to write, build, and run a linked game with the Pod Link Cable library. It
assumes a game written with the Roswell Color SDK, whose own guide comes first. Every function, setting and
rule it uses is described in full in the reference, [`USAGE.md`](USAGE.md).

1. [A first linked game](#1-a-first-linked-game)
2. [Building and running it](#2-building-and-running-it)
3. [The game's frames](#3-the-games-frames)
4. [Seats and partners](#4-seats-and-partners)
5. [Messages longer than a byte](#5-messages-longer-than-a-byte)
6. [Sharing the line](#6-sharing-the-line)
7. [Trying it in one window](#7-trying-it-in-one-window)
8. [Closing the port and soft resets](#8-closing-the-port-and-soft-resets)
9. [Changing the firmware](#9-changing-the-firmware)

---

## 1. A first linked game

Up to four consoles each roll a ball with the direction pad, and each sees the others' balls, one row to a
seat:

```c
#include "bios.h"
#include "plc_bios.h"

static const uint8_t Ball[RC_TILE_BYTES] = {
    0x3C, 0x3C, 0x7E, 0x42, 0xFF, 0x81, 0xFF, 0x81,
    0xFF, 0x81, 0xFF, 0x81, 0x7E, 0x42, 0x3C, 0x3C
};
static int BallX[PLC_LINK_SEATS];       /* each seat's ball */

static void Frame(void *User)
{
    int Me = plc_LinkSeat();
    uint8_t Partners = plc_LinkPartners();
    int Byte, Seat, i;

    (void)User;
    while ((Byte = plc_LinkRead(&Seat)) != PLC_LINK_EMPTY)
        BallX[Seat] = Byte;

    if (Me != PLC_LINK_NO_SEAT) {
        if (rc_Held(RC_BTN_LEFT) && BallX[Me] > 0) BallX[Me]--;
        if (rc_Held(RC_BTN_RIGHT) && BallX[Me] < RC_SCREEN_WIDTH - 8) BallX[Me]++;
        plc_LinkWrite((uint8_t)BallX[Me]);
    }

    for (i = 0; i < PLC_LINK_SEATS; i++) {
        rc_SpriteMove(i, BallX[i], 32 + 24 * i);
        rc_SpriteShow(i, i == Me || (Partners & (1 << i)));
    }
}

void plc_GameStart(void)
{
    static const int Sizes[1] = { 1 };
    static const rc_Color Sky[4] = {
        RC_RGB(20, 26, 31), RC_RGB(0, 0, 0), RC_RGB(0, 0, 0), RC_RGB(0, 0, 0)
    };
    static const rc_Color BallColors[3] = {
        RC_RGB(31, 31, 31), RC_RGB(31, 8, 8), RC_RGB(8, 0, 0)
    };
    int i;

    rc_BgPalette(0, Sky);
    rc_BanksSetup(Sizes, 1);
    rc_BankLoad(0, 0, Ball, 1);
    rc_SpriteBind(0, 0, 0);
    rc_SpritePalette(0, BallColors);
    for (i = 0; i < PLC_LINK_SEATS; i++) {
        BallX[i] = 76;
        rc_SpriteSet(i, BallX[i], 32 + 24 * i, 0, RC_SPRITE_PALETTE(0));
        rc_SpriteShow(i, false);
    }
    plc_LinkOpen();
    plc_Run(Frame, NULL);
}
```

Three things differ from a game without the cable:

- **`plc_GameStart()` in place of `rc_GameStart()`.** The library's firmware has `rc_GameStart()`. It closes
  the port, empties its buffers, and then calls the game's `plc_GameStart()`.
- **`plc_Run()` in place of `rc_Run()`.** It runs the line around each frame: bytes are received before
  `Frame` runs, and sent after it returns.
- **`plc_LinkOpen()`.** The port starts closed, and the game opens it when it is ready to talk.

`Frame` reads every byte that arrived, and moves the ball of the seat that sent it. It then moves its own ball
and sends its position, one byte, to every other seat. A ball is shown for this console's own seat, and for
each seat whose port is open.

---

## 2. Building and running it

Build the SDK and the library, each with `make`, which put their packages together in `rcsdk-v1.0.0/` and
`plc-v1.0.0/`. Then, in the game's folder:

1. Copy `rcsdk-v1.0.0/inc/bios.h` into the folder, as for any game.
2. Copy `plc-v1.0.0/inc/plc_bios.h` into the folder. Its top holds the library's settings
   ([section 7](#7-trying-it-in-one-window)).
3. Save the game above as `game.c`.
4. Compile the game and both firmwares together, and link the three libraries:

```sh
emcc -std=c99 -O2 -I. \
    -Ircsdk-v1.0.0/inc -Ircsdk-v1.0.0/inc/rcsdk \
    -Iplc-v1.0.0/inc -Iplc-v1.0.0/inc/plc \
    game.c rcsdk-v1.0.0/bios/bios.c plc-v1.0.0/bios/plc_bios.c \
    plc-v1.0.0/lib/plc/libplc.a \
    rcsdk-v1.0.0/lib/rcsdk/librc.a rcsdk-v1.0.0/lib/raylib/libraylib.web.a \
    -sUSE_GLFW=3 -o game.html
```

`-I.` comes first so that both firmwares compile against the game's own `bios.h` and `plc_bios.h`. Serve the
page, as for any game:

```sh
emrun game.html
```

Then open the same address in a second window of the same browser. By default, the cable joins pages of the
same site in the same browser. Each window takes a seat a moment after it opens its port, and each shows the
other's ball. Up to four windows take part; a fifth waits for one of them to close.

**Keep the windows in view.** A page that is hidden, as a tab behind another, stops running its frames, and its
line stands still with them. The bytes sent to it wait for it, and after 1.25 seconds of them it begins to
lose them. Set the windows side by side.

---

## 3. The game's frames

`plc_Run()` takes the place of `rc_Run()` everywhere, also to switch from one frame function to another. It
takes effect from the next frame:

```c
static void PlayFrame(void *User)
{
    (void)User;
    /* ...the game... */
}

static void TitleFrame(void *User)
{
    (void)User;
    if (rc_Pressed(RC_BTN_A))
        plc_Run(PlayFrame, NULL);
}
```

A frame function installed by `rc_Run()` is not wrapped, and the line stands still while it runs.

**When bytes move.** Bytes are received at the start of a frame and sent at its end, so a byte written in one
frame is read by the other consoles at the start of the next, at the earliest. A game cannot ask and be
answered in the same frame.

**The status.** `plc_LinkStatus()` returns four bits, and reading it clears one of them, the overrun bit. Read
it once a frame, at the top, and keep it:

```c
uint8_t Status = plc_LinkStatus();

if (!(Status & PLC_LINK_CONNECTED))
    ShowMessage("WAITING");
if (Status & PLC_LINK_OVERRUN)
    Resync();                       /* section 6 */
```

`PLC_LINK_CONNECTED` is set while this port is open and at least one other seat's is.

---

## 4. Seats and partners

Each console on the cable holds a seat, 0 to 3, and every byte it reads says which seat sent it.

**Waiting for a seat.** A page takes its seat a moment, about a quarter of a second, after it first opens its
port, and `plc_LinkSeat()` returns `PLC_LINK_NO_SEAT` until then. What it writes before then goes nowhere.

**Asking every frame.** Should two pages take one seat at the same moment, one of them gives way and takes
another, so a seat can change in its first moments. Call `plc_LinkSeat()` when the seat is needed, as the first
game does each frame, rather than keeping it from `plc_GameStart()`.

**Partners.** `plc_LinkPartners()` has a bit for each other seat whose port is open: bit 0 for seat 0, to bit
3 for seat 3. Count them to learn how many are playing:

```c
static int Players(void)
{
    uint8_t Partners = plc_LinkPartners();
    int n = 1, i;

    for (i = 0; i < PLC_LINK_SEATS; i++)
        if (Partners & (1 << i)) n++;
    return n;
}
```

**A leader.** The consoles are equals on the line, but a game often wants one of them to decide, as who starts
or where the next piece falls. A simple rule they all agree on is that the lowest open seat leads:

```c
static bool Leading(void)
{
    int Me = plc_LinkSeat();

    return Me != PLC_LINK_NO_SEAT && (plc_LinkPartners() & ((1 << Me) - 1)) == 0;
}
```

The leader is the console with no open seat below its own. When it leaves, the next seat up leads.

---

## 5. Messages longer than a byte

Bytes from every seat arrive mixed together, so a game that sends messages of several bytes puts each seat's
back together separately. A byte that no message uses as a value, sent first, marks where each message starts.
A player's position, X and Y, both less than 255:

```c
#define MARK 0xFF               /* starts a message; never a value */

typedef struct {
    int     Got;                /* bytes of the message so far, or -1 before a mark */
    uint8_t Bytes[2];
} Inbox;

static Inbox In[PLC_LINK_SEATS];
static int   PlayerX[PLC_LINK_SEATS], PlayerY[PLC_LINK_SEATS];

static void Send(int x, int y)
{
    plc_LinkWrite(MARK);
    plc_LinkWrite((uint8_t)x);
    plc_LinkWrite((uint8_t)y);
}

static void Receive(void)
{
    int Byte, Seat;

    while ((Byte = plc_LinkRead(&Seat)) != PLC_LINK_EMPTY) {
        Inbox *b = &In[Seat];

        if (Byte == MARK) {
            b->Got = 0;
        } else if (b->Got >= 0) {
            b->Bytes[b->Got++] = (uint8_t)Byte;
            if (b->Got == 2) {
                PlayerX[Seat] = b->Bytes[0];
                PlayerY[Seat] = b->Bytes[1];
                b->Got = -1;
            }
        }
    }
}
```

`plc_GameStart()` sets each `In[i].Got` to -1. Should a byte be lost, the seat's message is spoiled, but the
next mark starts the next one cleanly.

---

## 6. Sharing the line

The line carries 13 or 14 bytes a frame, and that is all a console receives, from all its partners together.
What each console may send, on average, is the line divided among the others:

| Consoles | Bytes a frame each may send |
| --- | --- |
| 2 | 13 |
| 3 | 6 |
| 4 | 4 |

The game of [section 5](#5-messages-longer-than-a-byte) sends 3 bytes a frame, and fits with four consoles. A
game that sends more falls behind: the bytes it sends pile up on the line, up to 1.25 seconds of them, and
beyond that they are lost. Send less often instead, as every other frame, or only what changed.

**Reading.** The receive buffer holds 16 bytes, and a frame brings up to 14. Read it empty each frame, and no
byte is lost there.

**After an overrun.** `PLC_LINK_OVERRUN` says bytes were lost, but not whose. Drop every message in progress,
and let the next marks start over:

```c
static void Resync(void)
{
    int i;

    for (i = 0; i < PLC_LINK_SEATS; i++)
        In[i].Got = -1;
}
```

---

## 7. Trying it in one window

A loopback plug joins the port to itself, so a linked game can be tried in a single window. In the game's copy
of `plc_bios.h`, uncomment the setting:

```c
#define PLC_BIOS_LOOPBACK
```

and build with `-DRC_DEBUG`, for every file, both firmwares included:

```sh
emcc -std=c99 -O2 -DRC_DEBUG -I. \
    -Ircsdk-v1.0.0/inc -Ircsdk-v1.0.0/inc/rcsdk \
    -Iplc-v1.0.0/inc -Iplc-v1.0.0/inc/plc \
    game.c rcsdk-v1.0.0/bios/bios.c plc-v1.0.0/bios/plc_bios.c \
    plc-v1.0.0/lib/plc/libplc.a \
    rcsdk-v1.0.0/lib/rcsdk/librc.a rcsdk-v1.0.0/lib/raylib/libraylib.web.a \
    -sUSE_GLFW=3 -o game.html
```

The page then holds seat 0 at once and is its own partner: once its port is open, `plc_LinkPartners()` has bit
0 set and `PLC_LINK_CONNECTED` is set. Every byte it writes comes back to it in the next frame, from seat 0,
under the same limits of line and buffer as any other byte.

The plug works only in a debug build. A release build ignores the setting and uses the cable, so a game cannot
be shipped with its cable looped back. To debug with the cable, leave the setting commented out.

---

## 8. Closing the port and soft resets

**Closing.** A game closes its port with `plc_LinkClose()`, as for a part of the game played alone. Its buffers
are emptied, and what arrives while it is closed is discarded. The other consoles see its seat's bit clear in
`plc_LinkPartners()`. The page keeps its seat, and `plc_LinkOpen()` opens the port again.

**Soft resets.** After `bios_Again()`, the firmware calls `plc_GameStart()` again, with the port closed and its
buffers empty, so a game that opens its port there opens it again. The page keeps its seat. Through the
wordmark the line stands still, but the port is not closed until the hand-over, so the other consoles still see
it open meanwhile. A game that would rather they did not closes it before calling `bios_Again()`:

```c
plc_LinkClose();
bios_Again();
```

---

## 9. Changing the firmware

The library's firmware is source that the game compiles in, so a game can change it: copy `bios/plc_bios.c`
into the game's folder and compile that copy in its place.

Whatever else changes, the firmware keeps what the library depends on:

- `rc_GameStart()` calls `plc__Init()`, with whether a loopback plug is fitted, before it calls
  `plc_GameStart()`.
- The frame function that `plc_Run()` installs calls `plc__FrameStart()` before the game's frame function and
  `plc__FrameEnd()` after it.
