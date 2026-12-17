/* link.c - the link port: a UART for a cable between two units, the same port as
 * the Roswell Pod's. See README.md.
 *
 * The port sends and receives at 8,192 baud, the processor clock / 128. A byte
 * on the line is 10 bits (a start bit, 8 data bits, and a stop bit), so the
 * line carries 819.2 bytes a second, 13.65 a frame. Each direction has a
 * 16-byte buffer, first in, first out.
 *
 * The line runs in game time. At the start of a frame it moves up to one frame's
 * worth of the bytes that have arrived into the receive buffer, and at the end of
 * the frame it sends up to one frame's worth from the transmit buffer. A byte
 * that arrives to a full receive buffer is lost. The cable is in platform.c.
 *
 * The line is shared: every seat's bytes arrive on it, each tagged with its seat. */

#include <string.h>

#include "internal.h"

#define BITS_PER_BYTE   10u         /* start bit, 8 data bits, stop bit */

/* PLC_LINK_BAUD bytes take exactly this many frames (10 seconds), so the bytes of
 * a frame can be counted from the start of that cycle without losing a fraction. */
#define CYCLE_FRAMES    (PLC_FRAME_RATE * BITS_PER_BYTE)
#define FRAME_BYTES_MAX ((PLC_LINK_BAUD + CYCLE_FRAMES - 1) / CYCLE_FRAMES)

typedef struct {
    uint8_t Bytes[PLC_LINK_FIFO_BYTES];
    uint8_t Seats[PLC_LINK_FIFO_BYTES];     /* the sender's, in the receive buffer */
    int     First, Count;
} Fifo;

static bool     Open, Overrun;
static Fifo     Rx, Tx;
static uint32_t Frame;      /* frames into the 10-second cycle */
static bool     Looped;     /* loopback plug in place of the cable */

/* --- Buffers ------------------------------------------------------------- */

static bool Push(Fifo *f, uint8_t Byte, uint8_t Seat)
{
    int Last;

    if (f->Count == PLC_LINK_FIFO_BYTES) return false;
    Last = (f->First + f->Count) % PLC_LINK_FIFO_BYTES;
    f->Bytes[Last] = Byte;
    f->Seats[Last] = Seat;
    f->Count++;
    return true;
}

/* Seat, if not NULL, receives the byte's seat. */
static int Pop(Fifo *f, int *Seat)
{
    int Byte;

    if (f->Count == 0) return PLC_LINK_EMPTY;
    Byte = f->Bytes[f->First];
    if (Seat) *Seat = f->Seats[f->First];
    f->First = (f->First + 1) % PLC_LINK_FIFO_BYTES;
    f->Count--;
    return Byte;
}

static void Empty(void)
{
    memset(&Rx, 0, sizeof Rx);
    memset(&Tx, 0, sizeof Tx);
    Overrun = false;
}

/* --- The line ------------------------------------------------------------ */

/* The bytes the line carries this frame: 13 or 14, and 8,192 every 10 seconds. */
static int FrameBytes(void)
{
    uint32_t Before = Frame * PLC_LINK_BAUD / CYCLE_FRAMES;
    uint32_t After  = (Frame + 1) * PLC_LINK_BAUD / CYCLE_FRAMES;

    return (int)(After - Before);
}

/* Receives this frame's bytes. */
void plc__FrameStart(void)
{
    uint8_t Arrived[FRAME_BYTES_MAX], Seats[FRAME_BYTES_MAX];
    int n, i;

    if (!Open) return;
    n = plc__PlatformLinkReceive(Arrived, Seats, FrameBytes());
    for (i = 0; i < n; i++)
        if (!Push(&Rx, Arrived[i], Seats[i])) Overrun = true;
    if (plc__PlatformLinkLost()) Overrun = true;
}

/* Sends this frame's bytes; with no partner, they go nowhere. */
void plc__FrameEnd(void)
{
    uint8_t Out[FRAME_BYTES_MAX];
    int n = 0, Max = FrameBytes();

    while (n < Max && Tx.Count > 0) Out[n++] = (uint8_t)Pop(&Tx, NULL);
    if (n > 0) plc__PlatformLinkSend(Out, n);
    Frame = (Frame + 1) % CYCLE_FRAMES;
}

void plc__Init(bool Loopback)
{
    plc_LinkClose();
    Empty();
    Frame = 0;
    Looped = Loopback;
}

/* --- The port ------------------------------------------------------------ */

void plc_LinkOpen(void)
{
    if (Open) return;
    Open = true;
    plc__PlatformLinkPlug(Looped);
    plc__PlatformLinkPort(true);
}

void plc_LinkClose(void)
{
    if (!Open) return;
    Open = false;
    Empty();
    plc__PlatformLinkPort(false);
}

uint8_t plc_LinkStatus(void)
{
    uint8_t Status = 0;

    if (plc_LinkPartners() != 0) Status |= PLC_LINK_CONNECTED;
    if (Rx.Count > 0) Status |= PLC_LINK_RX_READY;
    if (Open && Tx.Count < PLC_LINK_FIFO_BYTES) Status |= PLC_LINK_TX_READY;
    if (Overrun) Status |= PLC_LINK_OVERRUN;
    Overrun = false;
    return Status;
}

int plc_LinkSeat(void)
{
    return plc__PlatformLinkSeat();
}

uint8_t plc_LinkPartners(void)
{
    return Open ? plc__PlatformLinkPartners() : 0;
}

bool plc_LinkWrite(uint8_t Byte)
{
    return Open && Push(&Tx, Byte, 0);
}

int plc_LinkRead(int *Seat)
{
    return Pop(&Rx, Seat);
}
