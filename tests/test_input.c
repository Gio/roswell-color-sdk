/* test_input.c - held, pressed and released, masks, the input feed, and the
 * rule for opposite directions in each of its cases. See USAGE.md section 11.
 *
 * Input comes from rc_InputFeed(), which counts from the next frame's poll, so
 * what a step feeds, the next step reads. With the feed off the inputs are the
 * real devices: leave the keyboard and gamepads alone while this suite runs. */

#include "rctest.h"

static rc_InputInfo Info(void)
{
    rc_InputInfo In;
    rc_DebugInput(&In);
    return In;
}

bool test_Input(int Step)
{
    switch (Step) {
    case 0:
        GROUP("nothing is held at power-on");
        CHECK(!rc_Held(RC_BTN_ALL));
        CHECK(!rc_Pressed(RC_BTN_ALL));
        CHECK(!rc_Released(RC_BTN_ALL));

        GROUP("a press, a hold and a release");
        rc_InputFeed(RC_BTN_A);
        CHECK(!rc_Held(RC_BTN_A));              /* not until the next poll */
        break;

    case 1:
        CHECK(rc_Held(RC_BTN_A));
        CHECK(rc_Pressed(RC_BTN_A));
        CHECK(!rc_Released(RC_BTN_A));
        CHECK(!rc_Held(RC_BTN_B));
        CHECK(!rc_Held(0));                     /* an empty mask matches nothing */
        CHECK_EQ(Info().Held, RC_BTN_A);
        CHECK_EQ(Info().Pressed, RC_BTN_A);
        CHECK_EQ(Info().Released, 0);
        CHECK_EQ(Info().Physical, RC_BTN_A);
        break;

    case 2:                                     /* the feed stays until changed */
        CHECK(rc_Held(RC_BTN_A));
        CHECK(!rc_Pressed(RC_BTN_A));           /* only on the frame it went down */
        rc_InputFeed(0);
        break;

    case 3:
        CHECK(!rc_Held(RC_BTN_A));
        CHECK(rc_Released(RC_BTN_A));
        CHECK_EQ(Info().Released, RC_BTN_A);
        break;

    case 4:
        CHECK(!rc_Released(RC_BTN_A));          /* only on the frame it came up */

        GROUP("a mask matches any of its inputs");
        rc_InputFeed(RC_BTN_B | RC_BTN_START | RC_BTN_C);
        break;

    case 5:
        CHECK(rc_Held(RC_BTN_B));
        CHECK(rc_Held(RC_BTN_START));
        CHECK(rc_Held(RC_BTN_C));
        CHECK(rc_Held(RC_BTN_A | RC_BTN_C));
        CHECK(!rc_Held(RC_BTN_A | RC_BTN_UP));
        CHECK(rc_Pressed(RC_BTN_ALL));
        CHECK_EQ(Info().Held, RC_BTN_B | RC_BTN_START | RC_BTN_C);
        rc_InputFeed(RC_BTN_B);                 /* two let go at once */
        break;

    case 6:
        CHECK(rc_Released(RC_BTN_START | RC_BTN_A));
        CHECK_EQ(Info().Released, RC_BTN_START | RC_BTN_C);
        CHECK(!rc_Pressed(RC_BTN_ALL));
        CHECK(rc_Held(RC_BTN_B));
        rc_InputFeed(0);
        break;

    case 7:
        GROUP("the newer of two opposite directions wins");
        rc_InputFeed(RC_BTN_LEFT);
        break;

    case 8:
        CHECK(rc_Held(RC_BTN_LEFT));
        rc_InputFeed(RC_BTN_LEFT | RC_BTN_RIGHT);
        break;

    case 9:
        CHECK(rc_Held(RC_BTN_RIGHT));
        CHECK(rc_Pressed(RC_BTN_RIGHT));
        CHECK(!rc_Held(RC_BTN_LEFT));
        CHECK(!rc_Released(RC_BTN_LEFT));       /* the player has not let go */
        CHECK_EQ(Info().Physical, RC_BTN_LEFT | RC_BTN_RIGHT);
        CHECK_EQ(Info().Held, RC_BTN_RIGHT);
        rc_InputFeed(RC_BTN_LEFT);              /* the newer one let go */
        break;

    case 10:
        CHECK(rc_Held(RC_BTN_LEFT));            /* back to the older one... */
        CHECK(!rc_Pressed(RC_BTN_LEFT));        /* ...as held, not as just pressed */
        CHECK(rc_Released(RC_BTN_RIGHT));
        rc_InputFeed(0);
        break;

    case 11:
        CHECK(rc_Released(RC_BTN_LEFT));
        CHECK(!rc_Held(RC_BTN_ALL));

        GROUP("the direction that lost is released when the player lets go of it");
        rc_InputFeed(RC_BTN_UP);
        break;

    case 12:
        rc_InputFeed(RC_BTN_UP | RC_BTN_DOWN);
        break;

    case 13:
        CHECK(rc_Held(RC_BTN_DOWN));
        CHECK(!rc_Held(RC_BTN_UP));
        CHECK(!rc_Released(RC_BTN_UP));
        rc_InputFeed(RC_BTN_DOWN);              /* now Up is really let go */
        break;

    case 14:
        CHECK(rc_Released(RC_BTN_UP));
        CHECK(rc_Held(RC_BTN_DOWN));
        CHECK(!rc_Pressed(RC_BTN_DOWN));
        rc_InputFeed(0);
        break;

    case 15:
        GROUP("pressed on the same frame: Right beats Left, Down beats Up");
        rc_InputFeed(RC_BTN_LEFT | RC_BTN_RIGHT | RC_BTN_UP | RC_BTN_DOWN | RC_BTN_A);
        break;

    case 16:
        CHECK(rc_Held(RC_BTN_RIGHT));
        CHECK(rc_Held(RC_BTN_DOWN));
        CHECK(!rc_Held(RC_BTN_LEFT));
        CHECK(!rc_Held(RC_BTN_UP));
        CHECK(rc_Held(RC_BTN_A));               /* the two axes and the buttons apart */
        CHECK_EQ(Info().Held, RC_BTN_RIGHT | RC_BTN_DOWN | RC_BTN_A);
        CHECK_EQ(Info().Pressed, RC_BTN_RIGHT | RC_BTN_DOWN | RC_BTN_A);

        GROUP("stopping the feed returns to the devices");
        rc_InputFeedStop();
        break;

    case 17:                                    /* nothing held on the devices */
        CHECK(!rc_Held(RC_BTN_ALL));
        CHECK(rc_Released(RC_BTN_RIGHT | RC_BTN_DOWN));
        CHECK(rc_Released(RC_BTN_A));
        CHECK_EQ(Info().Physical, 0);

        GROUP("a reset turns the feed off");
        rc_InputFeed(RC_BTN_START);
        break;

    case 18:
        CHECK(rc_Held(RC_BTN_START));
        rc_Reset();
        CHECK(!rc_Held(RC_BTN_ALL));
        break;

    case 19:
        CHECK(!rc_Held(RC_BTN_ALL));
        CHECK(!rc_Released(RC_BTN_ALL));
        CHECK_EQ(Info().Physical, 0);
        rc_InputFeed(RC_BTN_LEFT | RC_BTN_RIGHT);   /* the feed works again after it */
        break;

    case 20:
        CHECK(rc_Held(RC_BTN_RIGHT));
        CHECK(!rc_Held(RC_BTN_LEFT));
        break;

    default:
        return false;
    }
    return true;
}
