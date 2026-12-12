/* test_rng.c - the generator: the power-on seed, replaying a seed, clock seeds,
 * bounded draws and an even spread. See USAGE.md section 13. */

#include "rctest.h"

/* Draws n numbers into Out. */
static void Draw(uint32_t *Out, int n)
{
    int i;
    for (i = 0; i < n; i++) Out[i] = rc_Random();
}

bool test_Rng(int Step)
{
    static uint32_t FirstAfterReset;
    uint32_t a[8], b[8], Seed, Seed2, Ones, Zeros;
    int i, v, Min, Max, Negatives, Positives, Counts[6];
    double Chi;

    switch (Step) {
    case 0:
        GROUP("the power-on seed");
        CHECK_EQ(rc_SeedCurrent(), RC_SEED_DEFAULT);
        FirstAfterReset = rc_Random();
        rc_Seed(RC_SEED_DEFAULT);
        CHECK_EQ(rc_Random(), FirstAfterReset);  /* power-on is that seed's sequence */
        rc_Seed(77u);
        rc_Reset();
        CHECK_EQ(rc_SeedCurrent(), RC_SEED_DEFAULT);
        CHECK_EQ(rc_Random(), FirstAfterReset);  /* and so is a reset */

        GROUP("a seed replays its sequence");
        rc_Seed(12345u);
        CHECK_EQ(rc_SeedCurrent(), 12345u);
        Draw(a, 8);
        CHECK_EQ(rc_SeedCurrent(), 12345u);     /* drawing does not change it */
        rc_Seed(12345u);
        Draw(b, 8);
        CHECK(memcmp(a, b, sizeof a) == 0);
        rc_Seed(12346u);
        Draw(b, 8);
        CHECK(memcmp(a, b, sizeof a) != 0);
        /* Every 32-bit value is a valid seed, 0 and the largest included. */
        rc_Seed(0u);
        CHECK_EQ(rc_SeedCurrent(), 0u);
        Draw(b, 8);
        CHECK(b[0] != b[1] || b[1] != b[2]);
        rc_Seed(0xFFFFFFFFu);
        CHECK_EQ(rc_SeedCurrent(), 0xFFFFFFFFu);
        Draw(b, 8);
        CHECK(b[0] != b[1] || b[1] != b[2]);
        break;

    case 1:
        GROUP("seeds from the clock");
        Seed = rc_SeedFromClock();
        CHECK_EQ(rc_SeedCurrent(), Seed);
        Seed2 = rc_SeedFromClock();
        CHECK(Seed2 != Seed);                   /* the same second, still apart */
        CHECK_EQ(rc_SeedCurrent(), Seed2);
        rc_Seed(Seed);                          /* a clock seed replays too */
        Draw(a, 8);
        rc_Seed(Seed);
        Draw(b, 8);
        CHECK(memcmp(a, b, sizeof a) == 0);
        break;

    case 2:
        GROUP("rc_RandomBelow");
        CHECK_EQ(rc_RandomBelow(1), 0);
        CHECK_EQ(rc_RandomBelow(0), 0);         /* below 2 returns 0 */
        CHECK_EQ(rc_RandomBelow(-5), 0);
        Min = 1000;
        Max = -1000;
        for (i = 0; i < 20000; i++) {
            v = rc_RandomBelow(10);
            if (v < Min) Min = v;
            if (v > Max) Max = v;
        }
        CHECK_EQ(Min, 0);
        CHECK_EQ(Max, 9);
        v = rc_RandomBelow(2147483647);
        CHECK(v >= 0);

        GROUP("rc_RandomRange");
        CHECK_EQ(rc_RandomRange(5, 5), 5);
        CHECK_EQ(rc_RandomRange(-7, -7), -7);
        CHECK_EQ(rc_RandomRange(5, 4), 5);      /* Hi below Lo returns Lo */
        CHECK_EQ(rc_RandomRange(-3, -100), -3);
        Min = 1000;
        Max = -1000;
        for (i = 0; i < 20000; i++) {
            v = rc_RandomRange(-3, 4);
            if (v < Min) Min = v;
            if (v > Max) Max = v;
        }
        CHECK_EQ(Min, -3);
        CHECK_EQ(Max, 4);
        /* The whole int range, which does not fit in an int's width. */
        Negatives = 0;
        Positives = 0;
        for (i = 0; i < 2000; i++) {
            if (rc_RandomRange(-2147483647 - 1, 2147483647) < 0) Negatives++;
            else Positives++;
        }
        CHECK(Negatives > 800);
        CHECK(Positives > 800);
        break;

    case 3:
        GROUP("each value as likely as the others");
        /* Six faces over 60,000 rolls. A chi-square over 20.5 with 5 degrees of
         * freedom happens once in a thousand runs of a fair die. */
        memset(Counts, 0, sizeof Counts);
        for (i = 0; i < 60000; i++) Counts[rc_RandomBelow(6)]++;
        Chi = 0.0;
        for (i = 0; i < 6; i++) Chi += (Counts[i] - 10000.0) * (Counts[i] - 10000.0) / 10000.0;
        printf("   a die over 60,000 rolls: %d %d %d %d %d %d, chi-square %.2f\n",
               Counts[0], Counts[1], Counts[2], Counts[3], Counts[4], Counts[5], Chi);
        CHECK(Chi < 20.5);

        /* Every bit of rc_Random() is seen as 1 and as 0. */
        Ones = 0;
        Zeros = 0;
        for (i = 0; i < 2000; i++) {
            uint32_t r = rc_Random();
            Ones |= r;
            Zeros |= ~r;
        }
        CHECK_EQ(Ones, 0xFFFFFFFFu);
        CHECK_EQ(Zeros, 0xFFFFFFFFu);
        break;

    default:
        return false;
    }
    return true;
}
