/* link_internal.h - shared between the link port's source files and the SDK. Not
 * part of the API. Taken from the SDK's internal.h on branch 8k100 (commit
 * 41f7bab), where these sat with the SDK's other internals.
 *
 * The SDK's core.c drove the port with three calls:
 *
 *     rc_Reset()          rc__LinkReset(), after rc__InputReset()
 *     rc__FrameBegin()    rc__LinkFrameStart(), after rc__InputUpdate()
 *     rc__FrameEnd()      rc__LinkFrameEnd(), after rc__ClockFrame()
 */

#ifndef RC_LINK_INTERNAL_H
#define RC_LINK_INTERNAL_H

#include "internal.h"   /* the SDK's: RC_FRAME_RATE and the rest of rc_dev.h */
#include "rc_link.h"

/* Link port (link.c) */
void rc__LinkReset(void);       /* closes the port and empties its buffers */
void rc__LinkFrameStart(void);  /* the line delivers this frame's arrived bytes */
void rc__LinkFrameEnd(void);    /* the line sends this frame's bytes */

/* Link cable (link_platform.c): what joins this unit to its partner. Plug
 * connects the cable, which then stays connected, and Port tells the partner
 * whether this unit's port is open. Receive moves at most Max of the bytes that
 * have arrived to Out and returns how many. Lost reports, and clears, that
 * arrived bytes were dropped before Receive took them. */
void rc__PlatformLinkPlug(void);
void rc__PlatformLinkPort(bool Open);
bool rc__PlatformLinkPartner(void);     /* a partner is on the cable with its port open */
void rc__PlatformLinkSend(const uint8_t *Bytes, int Count);
int  rc__PlatformLinkReceive(uint8_t *Out, int Max);
bool rc__PlatformLinkLost(void);

#endif /* RC_LINK_INTERNAL_H */
