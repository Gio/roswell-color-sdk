/* plc_dev.h - the Pod Link Cable library's header. Included by plc_bios.h.
 *
 * The link port: a UART for a cable between two units, the same port as the
 * Roswell Pod's. Taken from the SDK's rc_dev.h on branch 8k100 (commit 41f7bab,
 * "Added link cable (local only)"), where it sat between the save calls and the
 * debug calls.
 *
 * Up to four units share the line through an adapter, one per seat. A byte
 * written goes to every other seat; a byte read says which seat sent it.
 *
 * Open the port, then poll plc_LinkStatus() once a frame.
 */

#ifndef PLC_DEV_H
#define PLC_DEV_H

#include <stdbool.h>
#include <stdint.h>

#define PLC_FRAME_RATE               60  /* frames per second; the console's */
#define PLC_LINK_BAUD              8192  /* bits per second; a byte is 10 bits on the line */
#define PLC_LINK_FIFO_BYTES          16  /* the receive buffer and the transmit buffer, each */
#define PLC_LINK_SEATS                4  /* units on the adapter */

/* plc_LinkStatus() bits. */
#define PLC_LINK_CONNECTED   0x01    /* this port and another seat's are open */
#define PLC_LINK_RX_READY    0x02    /* a byte waits in the receive buffer */
#define PLC_LINK_TX_READY    0x04    /* the transmit buffer has room */
#define PLC_LINK_OVERRUN     0x08    /* a byte arrived to a full receive buffer and was lost */

#define PLC_LINK_EMPTY       (-1)    /* plc_LinkRead(): the receive buffer is empty */
#define PLC_LINK_NO_SEAT     (-1)    /* plc_LinkSeat(): not seated */

/* --- Lifecycle and the frame --------------------------------------------- */

/* Called by plc_bios.c. */
void plc__Init(bool Loopback);  /* closes the port, empties the buffers */
void plc__FrameStart(void);     /* receives, before the game's frame */
void plc__FrameEnd(void);       /* sends, after it */

/* --- The link port ------------------------------------------------------- */

void plc_LinkOpen(void);

void plc_LinkClose(void);

uint8_t plc_LinkStatus(void);

/* This unit's seat, 0..3, or PLC_LINK_NO_SEAT. */
int plc_LinkSeat(void);

/* Bit n set: seat n's port is open. Not this unit's own, but for a loopback plug. */
uint8_t plc_LinkPartners(void);

/* To every other seat. */
bool plc_LinkWrite(uint8_t Byte);

/* Seat, if not NULL, receives the sender's seat. */
int plc_LinkRead(int *Seat);

#endif /* PLC_DEV_H */
