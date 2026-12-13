/* rc_link.h - the link port: a UART for a cable between two units, the same port
 * as the Roswell Pod's. Taken from the SDK's rc_dev.h on branch 8k100 (commit
 * 41f7bab, "Added link cable (local only)"), where it sat between the save calls
 * and the debug calls.
 *
 * Open the port, then poll it once a frame: rc_LinkStatus() says whether a
 * partner is there, whether a byte waits, and whether there is room to send.
 */

#ifndef RC_LINK_H
#define RC_LINK_H

#include <stdbool.h>
#include <stdint.h>

#define RC_LINK_BAUD              8192  /* bits per second; a byte is 10 bits on the line */
#define RC_LINK_FIFO_BYTES          16  /* the receive buffer and the transmit buffer, each */

/* rc_LinkStatus() bits. */
#define RC_LINK_CONNECTED   0x01    /* a partner is on the cable, and both ports are open */
#define RC_LINK_RX_READY    0x02    /* a byte waits in the receive buffer */
#define RC_LINK_TX_READY    0x04    /* the transmit buffer has room */
#define RC_LINK_OVERRUN     0x08    /* a byte arrived to a full receive buffer and was lost */

#define RC_LINK_EMPTY       (-1)    /* rc_LinkRead(): the receive buffer is empty */

void rc_LinkOpen(void);

void rc_LinkClose(void);

uint8_t rc_LinkStatus(void);

bool rc_LinkWrite(uint8_t Byte);

int rc_LinkRead(void);

#endif /* RC_LINK_H */
