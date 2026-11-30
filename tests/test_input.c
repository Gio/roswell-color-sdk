/* test_input.c - held, pressed and released, and the opposite-direction rule. */

#include "rctest.h"

int main(void)
{
    rc_input_info in;

    rc_init_headless();

    GROUP("nothing is held to begin with");
    rc_step();
    CHECK(!rc_held(RC_BTN_ALL));
    CHECK(!rc_pressed(RC_BTN_ALL));
    CHECK(!rc_released(RC_BTN_ALL));
    CHECK(!rc_held(0));                     /* an empty mask matches nothing */

    GROUP("a press, a hold and a release");
    rc_input_feed(RC_BTN_A);
    CHECK(!rc_held(RC_BTN_A));              /* input is polled once per frame */
    rc_step();
    CHECK(rc_held(RC_BTN_A));
    CHECK(rc_pressed(RC_BTN_A));
    CHECK(!rc_released(RC_BTN_A));
    rc_step();
    CHECK(rc_held(RC_BTN_A));
    CHECK(!rc_pressed(RC_BTN_A));           /* only on the frame it went down */
    rc_input_feed(0);
    rc_step();
    CHECK(!rc_held(RC_BTN_A));
    CHECK(rc_released(RC_BTN_A));
    rc_step();
    CHECK(!rc_released(RC_BTN_A));

    GROUP("a mask matches any of its inputs");
    rc_input_feed(RC_BTN_A | RC_BTN_B);
    rc_step();
    CHECK(rc_held(RC_BTN_A));
    CHECK(rc_held(RC_BTN_B));
    CHECK(rc_held(RC_BTN_A | RC_BTN_START));
    CHECK(!rc_held(RC_BTN_START | RC_BTN_C));
    CHECK(rc_pressed(RC_BTN_B | RC_BTN_C));
    INPUT_INFO(in);
    CHECK_EQ(in.held, RC_BTN_A | RC_BTN_B);
    CHECK_EQ(in.pressed, RC_BTN_A | RC_BTN_B);
    CHECK_EQ(in.physical, RC_BTN_A | RC_BTN_B);
    /* Bits outside the 8 inputs are dropped. */
    rc_input_feed(0x1FF);
    rc_step();
    INPUT_INFO(in);
    CHECK_EQ(in.physical, RC_BTN_ALL);
    rc_input_feed(0);
    rc_step();

    GROUP("the newer of two opposite directions wins");
    rc_input_feed(RC_BTN_LEFT);
    rc_step();
    CHECK(rc_held(RC_BTN_LEFT));
    rc_input_feed(RC_BTN_LEFT | RC_BTN_RIGHT);
    rc_step();
    CHECK(rc_held(RC_BTN_RIGHT));
    CHECK(!rc_held(RC_BTN_LEFT));
    CHECK(rc_pressed(RC_BTN_RIGHT));
    CHECK(!rc_released(RC_BTN_LEFT));       /* the player has not let go */
    INPUT_INFO(in);
    CHECK_EQ(in.physical, RC_BTN_LEFT | RC_BTN_RIGHT);
    CHECK_EQ(in.held, RC_BTN_RIGHT);

    /* Letting the winner go hands it back, as held and not as newly pressed. */
    rc_input_feed(RC_BTN_LEFT);
    rc_step();
    CHECK(rc_held(RC_BTN_LEFT));
    CHECK(!rc_pressed(RC_BTN_LEFT));
    CHECK(rc_released(RC_BTN_RIGHT));
    rc_input_feed(0);
    rc_step();
    CHECK(rc_released(RC_BTN_LEFT));
    CHECK(!rc_held(RC_BTN_LEFT));

    GROUP("a direction that lost is released when the player lets go");
    rc_input_feed(RC_BTN_UP);
    rc_step();
    CHECK(rc_held(RC_BTN_UP));
    rc_input_feed(RC_BTN_UP | RC_BTN_DOWN);
    rc_step();
    CHECK(rc_held(RC_BTN_DOWN));
    CHECK(!rc_released(RC_BTN_UP));
    rc_input_feed(RC_BTN_DOWN);             /* now Up is really let go */
    rc_step();
    CHECK(rc_released(RC_BTN_UP));
    CHECK(rc_held(RC_BTN_DOWN));
    rc_input_feed(0);
    rc_step();

    GROUP("pressed on the same frame: Right beats Left, Down beats Up");
    rc_input_feed(RC_BTN_LEFT | RC_BTN_RIGHT);
    rc_step();
    CHECK(rc_held(RC_BTN_RIGHT));
    CHECK(!rc_held(RC_BTN_LEFT));
    rc_input_feed(0);
    rc_step();
    rc_input_feed(RC_BTN_UP | RC_BTN_DOWN);
    rc_step();
    CHECK(rc_held(RC_BTN_DOWN));
    CHECK(!rc_held(RC_BTN_UP));
    rc_input_feed(0);
    rc_step();

    GROUP("the two axes are independent");
    rc_input_feed(RC_BTN_LEFT | RC_BTN_RIGHT | RC_BTN_UP | RC_BTN_DOWN | RC_BTN_A);
    rc_step();
    CHECK(rc_held(RC_BTN_RIGHT));
    CHECK(rc_held(RC_BTN_DOWN));
    CHECK(!rc_held(RC_BTN_LEFT));
    CHECK(!rc_held(RC_BTN_UP));
    CHECK(rc_held(RC_BTN_A));
    INPUT_INFO(in);
    CHECK_EQ(in.held, RC_BTN_RIGHT | RC_BTN_DOWN | RC_BTN_A);

    GROUP("the feed can be switched off again");
    rc_input_feed_stop();
    rc_step();                              /* no devices in headless mode */
    CHECK(!rc_held(RC_BTN_ALL));
    CHECK(rc_released(RC_BTN_RIGHT));
    CHECK(rc_released(RC_BTN_A));
    rc_step();
    CHECK(!rc_released(RC_BTN_ALL));

    GROUP("a reset turns the feed off");
    rc_input_feed(RC_BTN_START);
    rc_step();
    CHECK(rc_held(RC_BTN_START));
    rc_reset();
    rc_step();
    CHECK(!rc_held(RC_BTN_ALL));
    INPUT_INFO(in);
    CHECK_EQ(in.physical, 0);

    /* And the press order starts over, so neither direction holds a grudge. */
    rc_input_feed(RC_BTN_LEFT | RC_BTN_RIGHT);
    rc_step();
    CHECK(rc_held(RC_BTN_RIGHT));
    CHECK(!rc_held(RC_BTN_LEFT));

    return rct_report("input");
}
