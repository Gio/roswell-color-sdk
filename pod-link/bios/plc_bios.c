/* plc_bios.c - the Pod Link Cable's firmware: joins the link port to the
 * console. Compile it with the game's files, alongside bios.c. The game defines
 * plc_GameStart() and calls plc_Run() in place of rc_GameStart() and rc_Run().
 */

#include "bios.h"
#include "plc_bios.h"

/* A frame rate mismatch does not build. */
typedef char FrameRateMatches[PLC_FRAME_RATE == RC_FRAME_RATE ? 1 : -1];

/* Loopback: debug builds only. */
#if defined(PLC_BIOS_LOOPBACK) && defined(RC_DEBUG)
#define LOOPBACK true
#else
#define LOOPBACK false
#endif

static rc_FrameFn GameFrame;
static void      *GameUser;

/* The line, around the game's frame. */
static void RunFrame(void *User)
{
    (void)User;
    plc__FrameStart();
    GameFrame(GameUser);
    plc__FrameEnd();
}

void plc_Run(rc_FrameFn Frame, void *User)
{
    if (!Frame) return;
    GameFrame = Frame;
    GameUser = User;
    rc_Run(RunFrame, NULL);
}

/* bios.c hands over here, at boot and after each soft reset. */
void rc_GameStart(void)
{
    plc__Init(LOOPBACK);
    plc_GameStart();
}
