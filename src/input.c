/* input.c - held/pressed/released state and the opposite-direction rule. */

#include <string.h>

#include "internal.h"

static uint8_t  PhysicalDown, Held, Pressed, Released;
static uint8_t  Seen;            /* down inputs the game has seen as active */
static uint32_t Order[RC_BUTTON_COUNT]; /* press order per input bit */
static uint32_t Clock;
static bool     Feeding;
static uint8_t  Feed;

static int BitIndex(uint8_t Mask)
{
    int i = 0;
    while (!(Mask & 1)) { Mask >>= 1; i++; }
    return i;
}

/* If both opposite directions are down, removes the older one from active. */
static uint8_t Resolve(uint8_t Active, uint8_t a, uint8_t b)
{
    if ((Active & a) && (Active & b))
        Active &= (uint8_t)~(Order[BitIndex(a)] > Order[BitIndex(b)] ? b : a);
    return Active;
}

void rc__InputReset(void)
{
    PhysicalDown = Held = Pressed = Released = Seen = 0;
    memset(Order, 0, sizeof Order);
    Clock = 0;
    Feeding = false;
    Feed = 0;
}

void rc__InputUpdate(uint8_t Physical)
{
    uint8_t Down, Up, Active;
    int i;

    if (Feeding) Physical = Feed;

    Down = (uint8_t)(Physical & ~PhysicalDown);
    Up   = (uint8_t)(~Physical & PhysicalDown);

    /* Ascending bit order: on a same-frame tie, Down beats Up and Right beats Left. */
    for (i = 0; i < RC_BUTTON_COUNT; i++)
        if (Down & (1u << i)) Order[i] = ++Clock;

    Active = Resolve(Physical, RC_BTN_LEFT, RC_BTN_RIGHT);
    Active = Resolve(Active, RC_BTN_UP, RC_BTN_DOWN);

    Pressed      = (uint8_t)(Down & Active);
    Released     = (uint8_t)(Up & Seen);
    Seen         = (uint8_t)((Seen & ~Up) | Active);
    Held         = Active;
    PhysicalDown = Physical;
}

bool rc_Held(int Buttons)     { return (Held & Buttons) != 0; }
bool rc_Pressed(int Buttons)  { return (Pressed & Buttons) != 0; }
bool rc_Released(int Buttons) { return (Released & Buttons) != 0; }

void rc_InputFeed(int Buttons)
{
    Feeding = true;
    Feed = (uint8_t)(Buttons & RC_BTN_ALL);
}

void rc_InputFeedStop(void) { Feeding = false; }

void rc__DbgInput(rc_InputInfo *Out)
{
    if (!Out) return;
    Out->Held = Held;
    Out->Pressed = Pressed;
    Out->Released = Released;
    Out->Physical = PhysicalDown;
}
