/* rng.c - the pseudorandom generator, and seeds taken from the computer clock. */

#include <time.h>

#include "internal.h"

/* PCG32: a 64-bit linear congruential generator whose output is permuted down
 * to 32 bits. Small, fast, and the same sequence on every machine and build. */
#define MULT 6364136223846793005ULL
#define INC  1442695040888963407ULL

static uint64_t g_state;
static uint32_t g_seed;
static bool     g_seeded;

static uint32_t step(void)
{
    uint64_t prev = g_state;
    uint32_t xorshifted, rot;

    g_state = prev * MULT + INC;
    xorshifted = (uint32_t)(((prev >> 18) ^ prev) >> 27);
    rot = (uint32_t)(prev >> 59);
    return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
}

static void seed_state(uint32_t seed)
{
    g_seed = seed;
    g_seeded = true;
    g_state = 0;
    step();
    g_state += (uint64_t)seed;
    step();
}

/* Lets rc_random() work before rc_init(), from the same seed a reset gives. */
static void ensure_seeded(void)
{
    if (!g_seeded) seed_state(RC_SEED_DEFAULT);
}

/* A value below bound, with no modulo bias. bound 0 means the whole 32 bits. */
static uint32_t below(uint32_t bound)
{
    uint32_t threshold, v;

    if (bound == 0) return step();
    threshold = (0u - bound) % bound;    /* 2^32 mod bound */
    do v = step(); while (v < threshold);
    return v % bound;
}

/* Mixes a value until every input bit has moved every output bit (SplitMix64's
 * finalizer). Clock readings count up in small steps, which a generator seeded
 * with them straight would show as similar first numbers. */
static uint32_t mix(uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    x ^= x >> 31;
    return (uint32_t)(x ^ (x >> 32));
}

void rc__rng_reset(void)
{
    seed_state(RC_SEED_DEFAULT);
}

void rc_seed(uint32_t seed)
{
    seed_state(seed);
}

uint32_t rc_seed_from_clock(void)
{
    static uint32_t calls;
    uint64_t seconds = (uint64_t)time(NULL);
    uint64_t ticks = (uint64_t)clock();
    uint32_t seed;

    /* time() names the second, clock() tells runs inside that second apart, and
     * the call count separates calls the two clocks cannot. */
    seed = mix(seconds * 0x9E3779B97F4A7C15ULL ^ (ticks + 1) * 0xD6E8FEB86659FD93ULL ^ calls++);
    seed_state(seed);
    return seed;
}

uint32_t rc_seed_current(void)
{
    ensure_seeded();
    return g_seed;
}

uint32_t rc_random(void)
{
    ensure_seeded();
    return step();
}

int rc_random_below(int n)
{
    ensure_seeded();
    if (n < 2) return 0;
    return (int)below((uint32_t)n);
}

int rc_random_range(int lo, int hi)
{
    ensure_seeded();
    if (hi <= lo) return lo;
    /* The span is computed in 64 bits: lo..hi may cover the whole int range. */
    return (int)((int64_t)lo + (int64_t)below((uint32_t)((int64_t)hi - (int64_t)lo + 1)));
}
