/* test_input.c - held, pressed and released, and the opposite-direction rule. */

#include "rctest.h"

int main(void)
{
    rc_InputInfo In;

    rc_InitHeadless();

    GROUP("nothing is held to begin with");
    rc_Step();
    CHECK(!rc_Held(RC_BTN_ALL));
    CHECK(!rc_Pressed(RC_BTN_ALL));
    CHECK(!rc_Released(RC_BTN_ALL));
    CHECK(!rc_Held(0));                     /* an empty mask matches nothing */

    GROUP("a press, a hold and a release");
    rc_InputFeed(RC_BTN_A);
    CHECK(!rc_Held(RC_BTN_A));              /* input is polled once per frame */
    rc_Step();
    CHECK(rc_Held(RC_BTN_A));
    CHECK(rc_Pressed(RC_BTN_A));
    CHECK(!rc_Released(RC_BTN_A));
    rc_Step();
    CHECK(rc_Held(RC_BTN_A));
    CHECK(!rc_Pressed(RC_BTN_A));           /* only on the frame it went down */
    rc_InputFeed(0);
    rc_Step();
    CHECK(!rc_Held(RC_BTN_A));
    CHECK(rc_Released(RC_BTN_A));
    rc_Step();
    CHECK(!rc_Released(RC_BTN_A));

    GROUP("a mask matches any of its inputs");
    rc_InputFeed(RC_BTN_A | RC_BTN_B);
    rc_Step();
    CHECK(rc_Held(RC_BTN_A));
    CHECK(rc_Held(RC_BTN_B));
    CHECK(rc_Held(RC_BTN_A | RC_BTN_START));
    CHECK(!rc_Held(RC_BTN_START | RC_BTN_C));
    CHECK(rc_Pressed(RC_BTN_B | RC_BTN_C));
    INPUT_INFO(In);
    CHECK_EQ(In.Held, RC_BTN_A | RC_BTN_B);
    CHECK_EQ(In.Pressed, RC_BTN_A | RC_BTN_B);
    CHECK_EQ(In.Physical, RC_BTN_A | RC_BTN_B);
    /* Bits outside the 8 inputs are dropped. */
    rc_InputFeed(0x1FF);
    rc_Step();
    INPUT_INFO(In);
    CHECK_EQ(In.Physical, RC_BTN_ALL);
    rc_InputFeed(0);
    rc_Step();

    GROUP("the newer of two opposite directions wins");
    rc_InputFeed(RC_BTN_LEFT);
    rc_Step();
    CHECK(rc_Held(RC_BTN_LEFT));
    rc_InputFeed(RC_BTN_LEFT | RC_BTN_RIGHT);
    rc_Step();
    CHECK(rc_Held(RC_BTN_RIGHT));
    CHECK(!rc_Held(RC_BTN_LEFT));
    CHECK(rc_Pressed(RC_BTN_RIGHT));
    CHECK(!rc_Released(RC_BTN_LEFT));       /* the player has not let go */
    INPUT_INFO(In);
    CHECK_EQ(In.Physical, RC_BTN_LEFT | RC_BTN_RIGHT);
    CHECK_EQ(In.Held, RC_BTN_RIGHT);

    /* Letting the winner go hands it back, as held and not as newly pressed. */
    rc_InputFeed(RC_BTN_LEFT);
    rc_Step();
    CHECK(rc_Held(RC_BTN_LEFT));
    CHECK(!rc_Pressed(RC_BTN_LEFT));
    CHECK(rc_Released(RC_BTN_RIGHT));
    rc_InputFeed(0);
    rc_Step();
    CHECK(rc_Released(RC_BTN_LEFT));
    CHECK(!rc_Held(RC_BTN_LEFT));

    GROUP("a direction that lost is released when the player lets go");
    rc_InputFeed(RC_BTN_UP);
    rc_Step();
    CHECK(rc_Held(RC_BTN_UP));
    rc_InputFeed(RC_BTN_UP | RC_BTN_DOWN);
    rc_Step();
    CHECK(rc_Held(RC_BTN_DOWN));
    CHECK(!rc_Released(RC_BTN_UP));
    rc_InputFeed(RC_BTN_DOWN);              /* now Up is really let go */
    rc_Step();
    CHECK(rc_Released(RC_BTN_UP));
    CHECK(rc_Held(RC_BTN_DOWN));
    rc_InputFeed(0);
    rc_Step();

    GROUP("pressed on the same frame: Right beats Left, Down beats Up");
    rc_InputFeed(RC_BTN_LEFT | RC_BTN_RIGHT);
    rc_Step();
    CHECK(rc_Held(RC_BTN_RIGHT));
    CHECK(!rc_Held(RC_BTN_LEFT));
    rc_InputFeed(0);
    rc_Step();
    rc_InputFeed(RC_BTN_UP | RC_BTN_DOWN);
    rc_Step();
    CHECK(rc_Held(RC_BTN_DOWN));
    CHECK(!rc_Held(RC_BTN_UP));
    rc_InputFeed(0);
    rc_Step();

    GROUP("the two axes are independent");
    rc_InputFeed(RC_BTN_LEFT | RC_BTN_RIGHT | RC_BTN_UP | RC_BTN_DOWN | RC_BTN_A);
    rc_Step();
    CHECK(rc_Held(RC_BTN_RIGHT));
    CHECK(rc_Held(RC_BTN_DOWN));
    CHECK(!rc_Held(RC_BTN_LEFT));
    CHECK(!rc_Held(RC_BTN_UP));
    CHECK(rc_Held(RC_BTN_A));
    INPUT_INFO(In);
    CHECK_EQ(In.Held, RC_BTN_RIGHT | RC_BTN_DOWN | RC_BTN_A);

    GROUP("the feed can be switched off again");
    rc_InputFeedStop();
    rc_Step();                              /* no devices in headless mode */
    CHECK(!rc_Held(RC_BTN_ALL));
    CHECK(rc_Released(RC_BTN_RIGHT));
    CHECK(rc_Released(RC_BTN_A));
    rc_Step();
    CHECK(!rc_Released(RC_BTN_ALL));

    GROUP("a reset turns the feed off");
    rc_InputFeed(RC_BTN_START);
    rc_Step();
    CHECK(rc_Held(RC_BTN_START));
    rc_Reset();
    rc_Step();
    CHECK(!rc_Held(RC_BTN_ALL));
    INPUT_INFO(In);
    CHECK_EQ(In.Physical, 0);

    /* And the press order starts over, so neither direction holds a grudge. */
    rc_InputFeed(RC_BTN_LEFT | RC_BTN_RIGHT);
    rc_Step();
    CHECK(rc_Held(RC_BTN_RIGHT));
    CHECK(!rc_Held(RC_BTN_LEFT));

    return rct_Report("input");
}
