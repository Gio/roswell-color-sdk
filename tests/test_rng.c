/* test_rng.c - the generator: seeding, replay, clock seeds and even spread. */

#include "rctest.h"

int main(void)
{
    uint32_t a[8], b[8], seed, seed2, first;
    int i, counts[6], v, min, max, negatives, positives;
    double expect, chi;

    rc_init_headless();

    GROUP("the seed after a reset");
    CHECK_EQ(rc_seed_current(), RC_SEED_DEFAULT);
    first = rc_random();
    rc_reset();
    CHECK_EQ(rc_seed_current(), RC_SEED_DEFAULT);
    CHECK_EQ(rc_random(), first);

    GROUP("a seed replays its sequence");
    rc_seed(12345u);
    CHECK_EQ(rc_seed_current(), 12345u);
    for (i = 0; i < 8; i++) a[i] = rc_random();
    rc_seed(12345u);
    for (i = 0; i < 8; i++) b[i] = rc_random();
    CHECK(memcmp(a, b, sizeof a) == 0);

    rc_seed(12346u);
    for (i = 0; i < 8; i++) b[i] = rc_random();
    CHECK(memcmp(a, b, sizeof a) != 0);

    /* Seed 0 is as good as any other and must not freeze the generator. */
    rc_seed(0u);
    for (i = 0; i < 8; i++) b[i] = rc_random();
    CHECK(b[0] != b[1] || b[2] != b[3]);

    GROUP("seeds from the computer clock");
    seed = rc_seed_from_clock();
    seed2 = rc_seed_from_clock();
    CHECK(seed != seed2);                   /* same second, different seeds */
    CHECK_EQ(rc_seed_current(), seed2);
    /* A clock seed is a seed like any other: it replays. */
    rc_seed(seed);
    for (i = 0; i < 8; i++) a[i] = rc_random();
    rc_seed(seed);
    for (i = 0; i < 8; i++) b[i] = rc_random();
    CHECK(memcmp(a, b, sizeof a) == 0);
    /* A reset leaves the clock seed behind. */
    rc_reset();
    CHECK_EQ(rc_seed_current(), RC_SEED_DEFAULT);

    GROUP("rc_random_below");
    CHECK_EQ(rc_random_below(0), 0);
    CHECK_EQ(rc_random_below(1), 0);
    CHECK_EQ(rc_random_below(-5), 0);
    min = 99; max = -99;
    for (i = 0; i < 100000; i++) {
        v = rc_random_below(10);
        if (v < min) min = v;
        if (v > max) max = v;
    }
    CHECK_EQ(min, 0);
    CHECK_EQ(max, 9);

    GROUP("rc_random_range");
    CHECK_EQ(rc_random_range(5, 4), 5);     /* empty range */
    CHECK_EQ(rc_random_range(5, 5), 5);
    CHECK_EQ(rc_random_range(-7, -7), -7);
    min = 1000; max = -1000;
    for (i = 0; i < 100000; i++) {
        v = rc_random_range(-3, 4);
        if (v < min) min = v;
        if (v > max) max = v;
    }
    CHECK_EQ(min, -3);
    CHECK_EQ(max, 4);

    /* The whole int range must not overflow on the way out. */
    negatives = positives = 0;
    for (i = 0; i < 1000; i++) {
        v = rc_random_range(-2147483647 - 1, 2147483647);
        if (v < 0) negatives++;
        else positives++;
    }
    CHECK(negatives > 300);
    CHECK(positives > 300);

    GROUP("an even spread");
    memset(counts, 0, sizeof counts);
    for (i = 0; i < 60000; i++) counts[rc_random_below(6)]++;
    expect = 10000.0;
    chi = 0.0;
    for (i = 0; i < 6; i++) chi += (counts[i] - expect) * (counts[i] - expect) / expect;
    printf("   die over 60,000 rolls:");
    for (i = 0; i < 6; i++) printf(" %d", counts[i]);
    printf(", chi-square %.2f (5 df, 20.5 is 1-in-1000)\n", chi);
    CHECK(chi < 20.5);

    /* Every bit of the 32-bit output must move. */
    {
        uint32_t ones = 0, zeros = 0;
        for (i = 0; i < 2000; i++) {
            uint32_t r = rc_random();
            ones |= r;
            zeros |= ~r;
        }
        CHECK_EQ(ones, 0xFFFFFFFFu);
        CHECK_EQ(zeros, 0xFFFFFFFFu);
    }

    return rct_report("rng");
}
