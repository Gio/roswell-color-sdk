# game-link

The link port: a serial port for a cable between two consoles, the same port as the Roswell Pod's. This is
the link work from branch `8k100` (commit `41f7bab`, "Added link cable (local only)"), set apart from the
SDK. It is not part of the SDK's build, and the SDK does not call it.

Two units may be connected by a cable at their link ports. The link port is an asynchronous serial port
operating at 8,192 bits per second, with a buffer of 16 bytes in each direction, and it is the same port as
that of the Roswell Pod Portable Escape System, so that either system may be connected to the other.

## Files

| File | What it is |
| --- | --- |
| `inc/rc_link.h` | The API: the line's constants, the status bits and the five `rc_Link*` calls. In the SDK it was part of `rc_dev.h` |
| `src/link.c` | The port: the line and its two buffers |
| `src/link_platform.c` | The cable, in the browser. In the SDK it was part of `platform.c`, and it builds only with emcc |
| `src/link_internal.h` | What joins the port to the SDK and to the cable. In the SDK it was part of `internal.h` |

`link_internal.h` includes the SDK's `internal.h`, so building these needs `sdk/src` and `sdk/inc` on the
include path as well as `game-link/inc`.

## Joining it to the SDK

The SDK's `core.c` drove the port with three calls:

| In | The call | After |
| --- | --- | --- |
| `rc_Reset()` | `rc__LinkReset()` | `rc__InputReset()` |
| `rc__FrameBegin()` | `rc__LinkFrameStart()` | `rc__InputUpdate()` |
| `rc__FrameEnd()` | `rc__LinkFrameEnd()` | `rc__ClockFrame()` |

With those, the frame `rc_Run()` runs became:

1. The 8 inputs are polled, once.
2. If the link port is open, up to a frame's worth of the bytes that have arrived move into its receive
   buffer.
3. Your frame function runs.
4. The picture is composed from the retained state.
5. Music advances one frame and 735 stereo audio samples are mixed.
6. The link port sends up to a frame's worth of its transmit buffer.
7. The picture is shown.

The SDK's documentation changed with it in a few places:

- **No function returns an error**, with two exceptions: the save calls and `rc_LinkWrite()`. Storage can
  really refuse, and a buffer can really be full, so they report it.
- `rc_Reset()` also leaves the link port closed, its buffers empty.
- The limits gain a table for the link port:

| Link port | Value | |
|---|---|---|
| `RC_LINK_BAUD` | 8192 | bits per second; a byte is 10 bits on the line |
| `RC_LINK_FIFO_BYTES` | 16 | the receive buffer and the transmit buffer, each |

## The link port

The console has one link port, the Roswell Pod's: a serial port for a cable to one other console. Color
and DMG games use it the same way, and either kind can talk to the other.

**The line.** The port is a UART at 8,192 baud (`RC_LINK_BAUD`), the processor clock divided by 128. Each
byte goes on the line as 10 bits, a start bit, the 8 data bits and a stop bit, so the line carries 819.2
bytes a second: 13 or 14 a frame, and exactly 8,192 every 10 seconds. Each direction has a buffer of 16
bytes (`RC_LINK_FIFO_BYTES`), first in, first out, which holds more than a frame's worth.

**Game time.** Like the system counter, the line runs one frame at a time. At the start of a frame, before
the frame function, up to a frame's worth of the bytes that have arrived moves into the receive buffer; at
the end of the frame, up to a frame's worth leaves the transmit buffer (steps 2 and 6 above). A byte
written in one frame leaves at the end of that frame at the earliest, and the partner reads it in a later
frame. Bytes arrive in the order they were sent, but the two consoles do not run their frames in step, so
a game cannot count on a byte arriving within a set number of frames.

**Overrun.** A byte that arrives to a full receive buffer is lost, and sets the overrun bit. A game that
reads everything each frame never overruns. Bytes that have arrived also wait in front of the line, at most
1,024 of them (1.25 seconds of the line). Past that, as when the game's tab was hidden while the partner
kept sending, they are lost too, and set the overrun bit.

**The cable.** Opening the port the first time plugs the cable in, and it stays plugged until the page
closes. Whether the port is open is separate: either console can close its own, and `RC_LINK_CONNECTED`
is set only while a partner is on the cable and both ports are open. A closed port sends nothing and drops
what arrives. With no partner, the line still runs, and the bytes sent go nowhere.

**Reset.** `rc_Reset()` closes the port and empties both buffers, so a soft reset does too. The cable stays
plugged, and the game opens the port again when it is ready.

**Transports.** How the cable runs is outside the console, and the page picks it by setting
`Module.rcLinkTransport` before the program starts:

| `Module.rcLinkTransport` | The cable |
|---|---|
| `"local"` (the default) | A `BroadcastChannel`, between pages of the same site in the same browser. The first two consoles to open their ports are paired; a third waits until one of them closes its page. |
| `"webrtc"` | Between browsers. Not built yet: the cable stays unplugged, and the browser's console says so. |

The browser stops running a hidden tab, so two consoles in one browser go in two windows side by side, not
two tabs of one window.

`void rc_LinkOpen(void)`
: Opens the port, plugging the cable in the first time. Does nothing if the port is open.

`void rc_LinkClose(void)`
: Closes the port and empties both buffers, which clears the partner's `RC_LINK_CONNECTED`. Does nothing if
  the port is closed.

`uint8_t rc_LinkStatus(void)`
: The port's status bits. Reading them clears `RC_LINK_OVERRUN`.

| Bit | Value | Set while |
|---|---|---|
| `RC_LINK_CONNECTED` | 0x01 | a partner is on the cable and both ports are open |
| `RC_LINK_RX_READY` | 0x02 | a byte waits in the receive buffer |
| `RC_LINK_TX_READY` | 0x04 | the port is open and the transmit buffer has room |
| `RC_LINK_OVERRUN` | 0x08 | a byte has been lost since the status was last read |

`bool rc_LinkWrite(uint8_t Byte)`
: Puts a byte in the transmit buffer. Returns false, and the byte is not sent, if the port is closed or the
  buffer is full.

`int rc_LinkRead(void)`
: Takes the next byte from the receive buffer, 0..255, or returns `RC_LINK_EMPTY` (-1) if it is empty.

## Linking two consoles

Open the link port in `rc_GameStart()`, then trade bytes each frame. Here each console sends where its
player is, one byte a frame, and keeps the last position it heard from the other:

```c
static int MyX, TheirX;

static void Frame(void *User)
{
    int b;

    (void)User;
    /* ...move the player... */
    if (rc_LinkStatus() & RC_LINK_CONNECTED) rc_LinkWrite((uint8_t)MyX);
    while ((b = rc_LinkRead()) != RC_LINK_EMPTY) TheirX = b;
    /* ...draw the other player at TheirX... */
}

void rc_GameStart(void)
{
    MyX = 80;
    TheirX = -1;                    /* nothing heard yet */
    rc_LinkOpen();                  /* a soft reset closes it, so open it here */
    rc_Run(Frame, NULL);
}
```

The two consoles do not run their frames in step, so a byte turns up a frame or more after it was sent.
Keep the last value heard, as above, rather than waiting for the next one. The line carries 13 bytes a
frame and the buffers hold 16, so reading everything every frame never loses a byte. A message longer than
a byte needs a way to find its start, such as a marker value its other bytes never take.

To try it, open the game in two browser windows side by side. A hidden tab stops running, so two tabs of
one window will not do.
