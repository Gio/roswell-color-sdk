/* test_rng.c - the generator: seeding, replay, clock seeds and even spread. */

#include "rctest.h"

int main(void)
{
    uint32_t a[8], b[8], Seed, Seed2, First;
    int i, Counts[6], v, Min, Max, Negatives, Positives;
    double Expect, Chi;

    rc_InitHeadless();

    GROUP("the seed after a reset");
    CHECK_EQ(rc_SeedCurrent(), RC_SEED_DEFAULT);
    First = rc_Random();
    rc_Reset();
    CHECK_EQ(rc_SeedCurrent(), RC_SEED_DEFAULT);
    CHECK_EQ(rc_Random(), First);

    GROUP("a seed replays its sequence");
    rc_Seed(12345u);
    CHECK_EQ(rc_SeedCurrent(), 12345u);
    for (i = 0; i < 8; i++) a[i] = rc_Random();
    rc_Seed(12345u);
    for (i = 0; i < 8; i++) b[i] = rc_Random();
    CHECK(memcmp(a, b, sizeof a) == 0);

    rc_Seed(12346u);
    for (i = 0; i < 8; i++) b[i] = rc_Random();
    CHECK(memcmp(a, b, sizeof a) != 0);

    /* Seed 0 is as good as any other and must not freeze the generator. */
    rc_Seed(0u);
    for (i = 0; i < 8; i++) b[i] = rc_Random();
    CHECK(b[0] != b[1] || b[2] != b[3]);

    GROUP("seeds from the computer clock");
    Seed = rc_SeedFromClock();
    Seed2 = rc_SeedFromClock();
    CHECK(Seed != Seed2);                   /* same second, different seeds */
    CHECK_EQ(rc_SeedCurrent(), Seed2);
    /* A clock seed is a seed like any other: it replays. */
    rc_Seed(Seed);
    for (i = 0; i < 8; i++) a[i] = rc_Random();
    rc_Seed(Seed);
    for (i = 0; i < 8; i++) b[i] = rc_Random();
    CHECK(memcmp(a, b, sizeof a) == 0);
    /* A reset leaves the clock seed behind. */
    rc_Reset();
    CHECK_EQ(rc_SeedCurrent(), RC_SEED_DEFAULT);

    GROUP("rc_RandomBelow");
    CHECK_EQ(rc_RandomBelow(0), 0);
    CHECK_EQ(rc_RandomBelow(1), 0);
    CHECK_EQ(rc_RandomBelow(-5), 0);
    Min = 99; Max = -99;
    for (i = 0; i < 100000; i++) {
        v = rc_RandomBelow(10);
        if (v < Min) Min = v;
        if (v > Max) Max = v;
    }
    CHECK_EQ(Min, 0);
    CHECK_EQ(Max, 9);

    GROUP("rc_RandomRange");
    CHECK_EQ(rc_RandomRange(5, 4), 5);      /* empty range */
    CHECK_EQ(rc_RandomRange(5, 5), 5);
    CHECK_EQ(rc_RandomRange(-7, -7), -7);
    Min = 1000; Max = -1000;
    for (i = 0; i < 100000; i++) {
        v = rc_RandomRange(-3, 4);
        if (v < Min) Min = v;
        if (v > Max) Max = v;
    }
    CHECK_EQ(Min, -3);
    CHECK_EQ(Max, 4);

    /* The whole int range must not overflow on the way out. */
    Negatives = Positives = 0;
    for (i = 0; i < 1000; i++) {
        v = rc_RandomRange(-2147483647 - 1, 2147483647);
        if (v < 0) Negatives++;
        else Positives++;
    }
    CHECK(Negatives > 300);
    CHECK(Positives > 300);

    GROUP("an even spread");
    memset(Counts, 0, sizeof Counts);
    for (i = 0; i < 60000; i++) Counts[rc_RandomBelow(6)]++;
    Expect = 10000.0;
    Chi = 0.0;
    for (i = 0; i < 6; i++) Chi += (Counts[i] - Expect) * (Counts[i] - Expect) / Expect;
    printf("   die over 60,000 rolls:");
    for (i = 0; i < 6; i++) printf(" %d", Counts[i]);
    printf(", chi-square %.2f (5 df, 20.5 is 1-in-1000)\n", Chi);
    CHECK(Chi < 20.5);

    /* Every bit of the 32-bit output must move. */
    {
        uint32_t Ones = 0, Zeros = 0;
        for (i = 0; i < 2000; i++) {
            uint32_t r = rc_Random();
            Ones |= r;
            Zeros |= ~r;
        }
        CHECK_EQ(Ones, 0xFFFFFFFFu);
        CHECK_EQ(Zeros, 0xFFFFFFFFu);
    }

    return rct_Report("rng");
}
