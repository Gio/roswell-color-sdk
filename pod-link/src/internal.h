/* internal.h - shared between the link port's source files. Not part of the
 * API. Taken from the SDK's internal.h on branch 8k100 (commit 41f7bab), where
 * these sat with the SDK's other internals.
 */

#ifndef PLC_INTERNAL_H
#define PLC_INTERNAL_H

#include "plc_dev.h"

/* Link cable and adapter (platform.c). */
void    plc__PlatformLinkPlug(bool Loopback);   /* once; stays plugged */
void    plc__PlatformLinkPort(bool Open);       /* tells the other seats */
int     plc__PlatformLinkSeat(void);            /* or PLC_LINK_NO_SEAT */
uint8_t plc__PlatformLinkPartners(void);        /* bit n: seat n's port is open */
void    plc__PlatformLinkSend(const uint8_t *Bytes, int Count);
int     plc__PlatformLinkReceive(uint8_t *Bytes, uint8_t *Seats, int Max);  /* returns count */
bool    plc__PlatformLinkLost(void);            /* arrived bytes were dropped; clears */

#endif /* PLC_INTERNAL_H */
