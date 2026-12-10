/* test_save.c - the save: opening, the working copy, commits, the key, save RAM
 * sizes, and metadata read by another game. A headless program keeps its saves
 * in memory, so every save here starts out missing. */

#include "rctest.h"

#define GAME_UUID   "3f2a9c1e-7b4d-4e8a-9c21-5d6e7f809a1b"
#define GAME_KEY    0x5A3C
#define OTHER_UUID  "0b1c2d3e-4f50-4617-8829-3a4b5c6d7e8f"
#define OTHER_KEY   0x1234

/* True if Size bytes of save RAM, from First, are all zero. */
static bool Zeros(int First, int Size)
{
    const uint8_t *Ram = rc_SaveData();
    int i;

    for (i = First; i < First + Size; i++)
        if (Ram[i]) return false;
    return true;
}

int main(void)
{
    char LongName[RC_SAVE_NAME_MAX + 2];
    uint8_t Big[RC_SAVE_META_BYTES + 1], *Ram;
    uint32_t Score = 123456u, Read;
    char Name[16];
    int i;

    rc_InitHeadless();
    memset(Big, 7, sizeof Big);

    GROUP("before the first open");
    CHECK(rc_SaveData() != NULL);
    CHECK_EQ(rc_SaveSize(), 0);
    CHECK(!rc_SaveMetaSet("score", &Score, sizeof Score));
    CHECK(!rc_SaveCommit());
    CHECK(!rc_SaveExists(GAME_UUID));
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "score", &Read, sizeof Read), -1);

    GROUP("a UUID that is not one");
    CHECK_EQ(rc_SaveOpen(NULL, GAME_KEY, 4096), RC_SAVE_BAD_ID);
    CHECK_EQ(rc_SaveOpen("", GAME_KEY, 4096), RC_SAVE_BAD_ID);
    CHECK_EQ(rc_SaveOpen("3f2a9c1e7b4d4e8a9c215d6e7f809a1b", GAME_KEY, 4096), RC_SAVE_BAD_ID);
    CHECK_EQ(rc_SaveOpen("3f2a9c1e-7b4d-4e8a-9c21-5d6e7f809a1g", GAME_KEY, 4096), RC_SAVE_BAD_ID);
    CHECK_EQ(rc_SaveOpen(GAME_UUID "0", GAME_KEY, 4096), RC_SAVE_BAD_ID);
    CHECK_EQ(rc_SaveOpen("00000000-0000-0000-0000-000000000000", GAME_KEY, 4096), RC_SAVE_BAD_ID);
    CHECK(!rc_SaveCommit());
    CHECK(!rc_SaveExists("not a uuid"));

    GROUP("sizes of save RAM");
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, 4096), RC_SAVE_NEW);
    CHECK_EQ(rc_SaveSize(), 4096);
    rc_SaveOpen(GAME_UUID, GAME_KEY, 131072);
    CHECK_EQ(rc_SaveSize(), 131072);
    rc_SaveOpen(GAME_UUID, GAME_KEY, 5000);             /* the next one up */
    CHECK_EQ(rc_SaveSize(), 8192);
    rc_SaveOpen(GAME_UUID, GAME_KEY, 0);
    CHECK_EQ(rc_SaveSize(), 4096);
    rc_SaveOpen(GAME_UUID, GAME_KEY, -1);
    CHECK_EQ(rc_SaveSize(), 4096);
    rc_SaveOpen(GAME_UUID, GAME_KEY, 1 << 20);          /* the largest */
    CHECK_EQ(rc_SaveSize(), 131072);

    GROUP("a new save");
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, 8192), RC_SAVE_NEW);
    CHECK(Zeros(0, 8192));
    CHECK(!rc_SaveExists(GAME_UUID));                   /* nothing until a commit */
    Ram = rc_SaveData();
    Ram[0] = 0xA5;
    Ram[100] = 0x01;
    Ram[5000] = 0x02;
    Ram[8191] = 0xFF;
    CHECK(rc_SaveMetaSet("score", &Score, sizeof Score));
    CHECK(rc_SaveCommit());
    CHECK(rc_SaveExists(GAME_UUID));
    CHECK(rc_SaveCommit());                             /* again: the same key */

    GROUP("opening it again with its key");
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, 8192), RC_SAVE_LOADED);
    Ram = rc_SaveData();
    CHECK_EQ(Ram[0], 0xA5);
    CHECK_EQ(Ram[100], 0x01);
    CHECK_EQ(Ram[5000], 0x02);
    CHECK_EQ(Ram[8191], 0xFF);
    /* The UUID in capitals names the same save. */
    CHECK_EQ(rc_SaveOpen("3F2A9C1E-7B4D-4E8A-9C21-5D6E7F809A1B", GAME_KEY, 8192), RC_SAVE_LOADED);
    CHECK_EQ(((uint8_t *)rc_SaveData())[0], 0xA5);

    GROUP("the working copy");
    Ram = rc_SaveData();
    Ram[0] = 0x11;                                      /* never committed */
    CHECK(rc_SaveMetaSet("score", "\0\0\0\0", 4));
    rc_Reset();                                         /* a reset keeps it... */
    CHECK_EQ(Ram[0], 0x11);
    CHECK_EQ(rc_SaveSize(), 8192);
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, 8192), RC_SAVE_LOADED);
    CHECK_EQ(((uint8_t *)rc_SaveData())[0], 0xA5);      /* ...an open drops it */
    Read = 0;
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "score", &Read, sizeof Read), 4);
    CHECK_EQ(Read, Score);

    GROUP("the wrong key");
    CHECK_EQ(rc_SaveOpen(GAME_UUID, OTHER_KEY, 8192), RC_SAVE_LOCKED);
    CHECK(Zeros(0, 8192));                          /* nothing was read */
    ((uint8_t *)rc_SaveData())[0] = 0x77;
    CHECK(!rc_SaveCommit());
    /* Anyone may still read the metadata. */
    Read = 0;
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "score", &Read, sizeof Read), 4);
    CHECK_EQ(Read, Score);
    /* And the save is as it was. */
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, 8192), RC_SAVE_LOADED);
    CHECK_EQ(((uint8_t *)rc_SaveData())[0], 0xA5);

    GROUP("a save kept at another size");
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, 4096), RC_SAVE_LOADED);
    CHECK_EQ(((uint8_t *)rc_SaveData())[100], 0x01);    /* what fits is kept */
    CHECK(rc_SaveCommit());                             /* now kept at 4 KB */
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, 8192), RC_SAVE_LOADED);
    CHECK_EQ(((uint8_t *)rc_SaveData())[100], 0x01);
    CHECK_EQ(((uint8_t *)rc_SaveData())[5000], 0x00);   /* the rest starts as zeros */
    CHECK(Zeros(4096, 4096));

    GROUP("metadata names");
    CHECK(!rc_SaveMetaSet(NULL, &Score, 4));
    CHECK(!rc_SaveMetaSet("", &Score, 4));
    CHECK(!rc_SaveMetaSet("HiScore", &Score, 4));
    CHECK(!rc_SaveMetaSet("hi score", &Score, 4));
    CHECK(!rc_SaveMetaSet("hi.score", &Score, 4));
    for (i = 0; i < RC_SAVE_NAME_MAX; i++) LongName[i] = 'a';
    LongName[RC_SAVE_NAME_MAX] = '\0';
    CHECK(rc_SaveMetaSet(LongName, &Score, 4));         /* the longest */
    LongName[RC_SAVE_NAME_MAX] = 'a';
    LongName[RC_SAVE_NAME_MAX + 1] = '\0';
    CHECK(!rc_SaveMetaSet(LongName, &Score, 4));        /* one too long */
    CHECK(rc_SaveMetaSet("a-0_z", &Score, 4));
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "HiScore", NULL, 0), -1);

    GROUP("metadata values");
    CHECK(!rc_SaveMetaSet("bad", NULL, 4));
    CHECK(!rc_SaveMetaSet("bad", &Score, -1));
    CHECK(rc_SaveMetaSet("empty", NULL, 0));            /* an entry with no bytes */
    CHECK(rc_SaveMetaSet("odd", "abcde", 5));           /* base64 with padding */
    CHECK(rc_SaveMetaSet("score", &Score, sizeof Score));
    Score = 654321u;
    CHECK(rc_SaveMetaSet("score", &Score, sizeof Score));   /* replaces */
    CHECK(rc_SaveCommit());
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "empty", NULL, 0), 0);
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "score", NULL, 0), 4);
    Read = 0;
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "score", &Read, sizeof Read), 4);
    CHECK_EQ(Read, Score);
    memset(Name, 0, sizeof Name);
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "odd", Name, 3), 5);     /* the full length... */
    CHECK(memcmp(Name, "abc\0", 4) == 0);                       /* ...but 3 copied */
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "nothing", NULL, 0), -1);
    CHECK_EQ(rc_SaveMetaGet(OTHER_UUID, "score", NULL, 0), -1);

    rc_SaveMetaClear("odd");
    rc_SaveMetaClear("nothing");                        /* not there: no effect */
    rc_SaveMetaClear("Not A Name");
    CHECK(rc_SaveCommit());
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "odd", NULL, 0), -1);
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "score", NULL, 0), 4);   /* the others stay */
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, "empty", NULL, 0), 0);

    GROUP("metadata limits");
    CHECK_EQ(rc_SaveOpen(OTHER_UUID, OTHER_KEY, 4096), RC_SAVE_NEW);
    CHECK(!rc_SaveMetaSet("big", Big, RC_SAVE_META_BYTES + 1));
    CHECK(rc_SaveMetaSet("big", Big, RC_SAVE_META_BYTES));      /* all of it */
    CHECK(!rc_SaveMetaSet("more", Big, 1));
    CHECK(rc_SaveMetaSet("big", Big, 10));              /* a replacement frees room */
    CHECK(rc_SaveMetaSet("more", Big, 1));
    rc_SaveMetaClear("big");
    rc_SaveMetaClear("more");
    for (i = 0; i < RC_SAVE_META_ENTRIES; i++) {
        snprintf(Name, sizeof Name, "e%d", i);
        CHECK(rc_SaveMetaSet(Name, &i, sizeof i));
    }
    CHECK(!rc_SaveMetaSet("one-more", &i, sizeof i));   /* no entry left */
    CHECK(rc_SaveMetaSet("e0", &i, sizeof i));          /* replacing needs none */
    CHECK(rc_SaveCommit());
    Read = 0;
    CHECK_EQ(rc_SaveMetaGet(OTHER_UUID, "e31", &Read, sizeof Read), 4);
    CHECK_EQ(Read, 31u);
    CHECK_EQ(rc_SaveMetaGet(OTHER_UUID, "e0", &Read, sizeof Read), 4);
    CHECK_EQ(Read, (uint32_t)RC_SAVE_META_ENTRIES);

    GROUP("two games' saves are apart");
    CHECK_EQ(rc_SaveOpen(OTHER_UUID, OTHER_KEY, 4096), RC_SAVE_LOADED);
    CHECK(Zeros(0, 4096));
    CHECK_EQ(rc_SaveMetaGet(OTHER_UUID, "score", NULL, 0), -1);
    CHECK_EQ(rc_SaveOpen(GAME_UUID, OTHER_KEY, 8192), RC_SAVE_LOCKED);
    CHECK_EQ(rc_SaveOpen(OTHER_UUID, GAME_KEY, 4096), RC_SAVE_LOCKED);

    GROUP("the largest save, full");
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, RC_SAVE_SIZE_MAX), RC_SAVE_LOADED);
    memset(rc_SaveData(), 0xEE, RC_SAVE_SIZE_MAX);
    LongName[RC_SAVE_NAME_MAX] = '\0';                  /* the 31 a's from above */
    rc_SaveMetaClear(LongName);
    rc_SaveMetaClear("a-0_z");
    rc_SaveMetaClear("empty");
    rc_SaveMetaClear("score");
    /* Every entry, every name at its longest, every byte of value. */
    for (i = 0; i < RC_SAVE_META_ENTRIES; i++) {
        snprintf(LongName, sizeof LongName, "%031d", i);
        CHECK(rc_SaveMetaSet(LongName, Big, i == 0 ? RC_SAVE_META_BYTES - (RC_SAVE_META_ENTRIES - 1) : 1));
    }
    CHECK(rc_SaveCommit());
    CHECK_EQ(rc_SaveOpen(GAME_UUID, GAME_KEY, RC_SAVE_SIZE_MAX), RC_SAVE_LOADED);
    Ram = rc_SaveData();
    CHECK_EQ(Ram[0], 0xEE);
    CHECK_EQ(Ram[RC_SAVE_SIZE_MAX - 1], 0xEE);
    snprintf(LongName, sizeof LongName, "%031d", 0);
    CHECK_EQ(rc_SaveMetaGet(GAME_UUID, LongName, NULL, 0), RC_SAVE_META_BYTES - (RC_SAVE_META_ENTRIES - 1));

    return rct_Report("save");
}
