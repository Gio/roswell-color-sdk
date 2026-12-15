/* plc_bios.h - the Pod Link Cable's settings. Include it after bios.h, in place
 * of plc_dev.h.
 */
#ifndef PLC_BIOS_H
#define PLC_BIOS_H

#ifndef BIOS_H
#error "Include bios.h before plc_bios.h: plc_Run() takes the console's rc_FrameFn."
#endif

#ifdef PLC_DEV_H
#error "Include plc_bios.h before plc_dev.h (or in its place): the settings come first."
#endif

/* --- The Pod Link Cable's settings --------------------------------------- */

/* Uncomment to loop the cable back to this unit. Debug builds (RC_DEBUG) only. */
// #define PLC_BIOS_LOOPBACK

/* ------------------------------------------------------------------------- */

#include "plc_dev.h"

/* Defined by the game, in place of rc_GameStart(). */
void plc_GameStart(void);

/* In place of rc_Run(). */
void plc_Run(rc_FrameFn Frame, void *User);

#endif /* PLC_BIOS_H */
