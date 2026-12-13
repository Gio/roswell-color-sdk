/* link.c - the link port: a UART for a cable between two units, the same port as
 * the Roswell Pod's. See game-link/README.md.
 *
 * The port sends and receives at 8,192 baud, the processor clock / 128. A byte
 * on the line is 10 bits (a start bit, 8 data bits and a stop bit), so the line
 * carries 819.2 bytes a second, 13.65 a frame. Each direction has a 16-byte
 * buffer, first in, first out.
 *
 * The line runs in game time. At the start of a frame it moves up to one frame's
 * worth of the bytes that have arrived into the receive buffer, and at the end of
 * the frame it sends up to one frame's worth from the transmit buffer. A byte
 * that arrives to a full receive buffer is lost. The cable itself, between this
 * unit and its partner, is link_platform.c's. */

#include <string.h>

#include "link_internal.h"

#define BITS_PER_BYTE   10u         /* start bit, 8 data bits, stop bit */

/* RC_LINK_BAUD bytes take exactly this many frames (10 seconds), so the bytes of
 * a frame can be counted from the start of that cycle without losing a fraction. */
#define CYCLE_FRAMES    (RC_FRAME_RATE * BITS_PER_BYTE)
#define FRAME_BYTES_MAX ((RC_LINK_BAUD + CYCLE_FRAMES - 1) / CYCLE_FRAMES)

typedef struct {
    uint8_t Bytes[RC_LINK_FIFO_BYTES];
    int     First, Count;
} Fifo;

static bool     Open, Overrun;
static Fifo     Rx, Tx;
static uint32_t Frame;      /* frames into the 10-second cycle */

/* --- Buffers ------------------------------------------------------------- */

static bool Push(Fifo *f, uint8_t Byte)
{
    if (f->Count == RC_LINK_FIFO_BYTES) return false;
    f->Bytes[(f->First + f->Count) % RC_LINK_FIFO_BYTES] = Byte;
    f->Count++;
    return true;
}

static int Pop(Fifo *f)
{
    int Byte;

    if (f->Count == 0) return RC_LINK_EMPTY;
    Byte = f->Bytes[f->First];
    f->First = (f->First + 1) % RC_LINK_FIFO_BYTES;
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
    uint32_t Before = Frame * RC_LINK_BAUD / CYCLE_FRAMES;
    uint32_t After  = (Frame + 1) * RC_LINK_BAUD / CYCLE_FRAMES;

    return (int)(After - Before);
}

void rc__LinkFrameStart(void)
{
    uint8_t Arrived[FRAME_BYTES_MAX];
    int n, i;

    if (!Open) return;
    n = rc__PlatformLinkReceive(Arrived, FrameBytes());
    for (i = 0; i < n; i++)
        if (!Push(&Rx, Arrived[i])) Overrun = true;
    if (rc__PlatformLinkLost()) Overrun = true;
}

/* The line runs whether or not anyone is at the other end: with no partner, the
 * bytes sent go nowhere. */
void rc__LinkFrameEnd(void)
{
    uint8_t Out[FRAME_BYTES_MAX];
    int n = 0, Max = FrameBytes();

    while (n < Max && Tx.Count > 0) Out[n++] = (uint8_t)Pop(&Tx);
    if (n > 0) rc__PlatformLinkSend(Out, n);
    Frame = (Frame + 1) % CYCLE_FRAMES;
}

void rc__LinkReset(void)
{
    rc_LinkClose();
    Empty();
    Frame = 0;
}

/* --- The port ------------------------------------------------------------ */

void rc_LinkOpen(void)
{
    if (Open) return;
    Open = true;
    rc__PlatformLinkPlug();
    rc__PlatformLinkPort(true);
}

void rc_LinkClose(void)
{
    if (!Open) return;
    Open = false;
    Empty();
    rc__PlatformLinkPort(false);
}

uint8_t rc_LinkStatus(void)
{
    uint8_t Status = 0;

    if (Open && rc__PlatformLinkPartner()) Status |= RC_LINK_CONNECTED;
    if (Rx.Count > 0) Status |= RC_LINK_RX_READY;
    if (Open && Tx.Count < RC_LINK_FIFO_BYTES) Status |= RC_LINK_TX_READY;
    if (Overrun) Status |= RC_LINK_OVERRUN;
    Overrun = false;
    return Status;
}

bool rc_LinkWrite(uint8_t Byte)
{
    return Open && Push(&Tx, Byte);
}

int rc_LinkRead(void)
{
    return Pop(&Rx);
}
