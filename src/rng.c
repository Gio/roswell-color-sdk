/* rng.c - the pseudorandom generator, and seeds taken from the computer clock. */

#include <time.h>

#include "internal.h"

/* PCG32: a 64-bit linear congruential generator whose output is permuted down
 * to 32 bits. Small, fast, and the same sequence on every machine and build. */
#define MULT 6364136223846793005ULL
#define INC  1442695040888963407ULL

static uint64_t State;
static uint32_t CurrentSeed;
static bool     Seeded;

static uint32_t Step(void)
{
    uint64_t Prev = State;
    uint32_t Xorshifted, Rot;

    State = Prev * MULT + INC;
    Xorshifted = (uint32_t)(((Prev >> 18) ^ Prev) >> 27);
    Rot = (uint32_t)(Prev >> 59);
    return (Xorshifted >> Rot) | (Xorshifted << ((32u - Rot) & 31u));
}

static void SeedState(uint32_t Seed)
{
    CurrentSeed = Seed;
    Seeded = true;
    State = 0;
    Step();
    State += (uint64_t)Seed;
    Step();
}

/* Lets rc_Random() work before the console starts, from the same seed a reset gives. */
static void EnsureSeeded(void)
{
    if (!Seeded) SeedState(RC_SEED_DEFAULT);
}

/* A value below bound, with no modulo bias. bound 0 means the whole 32 bits. */
static uint32_t Below(uint32_t Bound)
{
    uint32_t Threshold, v;

    if (Bound == 0) return Step();
    Threshold = (0u - Bound) % Bound;    /* 2^32 mod bound */
    do v = Step(); while (v < Threshold);
    return v % Bound;
}

/* Mixes a value until every input bit has moved every output bit (SplitMix64's
 * finalizer). Clock readings count up in small steps, which a generator seeded
 * with them straight would show as similar first numbers. */
static uint32_t Mix(uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    x ^= x >> 31;
    return (uint32_t)(x ^ (x >> 32));
}

void rc__RngReset(void)
{
    SeedState(RC_SEED_DEFAULT);
}

void rc_Seed(uint32_t Seed)
{
    SeedState(Seed);
}

uint32_t rc_SeedFromClock(void)
{
    static uint32_t Calls;
    uint64_t Seconds = (uint64_t)time(NULL);
    uint64_t Ticks = (uint64_t)clock();
    uint32_t Seed;

    /* time() names the second, clock() tells runs inside that second apart, and
     * the call count separates calls the two clocks cannot. */
    Seed = Mix(Seconds * 0x9E3779B97F4A7C15ULL ^ (Ticks + 1) * 0xD6E8FEB86659FD93ULL ^ Calls++);
    SeedState(Seed);
    return Seed;
}

uint32_t rc_SeedCurrent(void)
{
    EnsureSeeded();
    return CurrentSeed;
}

uint32_t rc_Random(void)
{
    EnsureSeeded();
    return Step();
}

int rc_RandomBelow(int n)
{
    EnsureSeeded();
    if (n < 2) return 0;
    return (int)Below((uint32_t)n);
}

int rc_RandomRange(int Lo, int Hi)
{
    EnsureSeeded();
    if (Hi <= Lo) return Lo;
    /* The span is computed in 64 bits: lo..hi may cover the whole int range. */
    return (int)((int64_t)Lo + (int64_t)Below((uint32_t)((int64_t)Hi - (int64_t)Lo + 1)));
}
