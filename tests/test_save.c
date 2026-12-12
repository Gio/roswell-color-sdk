/* test_save.c - the save: nothing open, UUIDs that are not ones, a new save and
 * a loaded one, the stored record, the working copy, sizes of save RAM, the key,
 * damaged records, metadata names, values and budget, the console's entries,
 * two games' saves, storage that refuses, and the largest save full. See
 * USAGE.md section 15.
 *
 * The suite opens saves with bios__SaveOpen() and stamps them with
 * bios__SaveStamp(), as the BIOS does, and reaches the browser's storage from
 * outside the console to clear, damage, overwrite and refuse it. It clears the
 * saves it uses when it starts and when it ends. */

#include "rctest.h"

#define GAME        BIOS_GAME_UUID
#define KEY         BIOS_GAME_KEY
#define OTHER_KEY   0x1234
#define OTHER       "dc1eb636-0f93-42b3-a7f6-8fd85ca64071"  /* another game */
#define SPARE       "c2d20ca1-5bc7-49e7-9e7b-f3c7a7ab8b50"  /* records written by hand */

#ifdef RC_DMG
#define PLATFORM    "RP"
#else
#define PLATFORM    "RPC"
#endif

static char Record[200000];

static void ClearStorage(void)
{
    rct_StorageRemove(GAME);
    rct_StorageRemove(OTHER);
    rct_StorageRemove(SPARE);
}

static uint8_t *Data(void) { return (uint8_t *)rc_SaveData(); }

static bool AllZero(int Size)
{
    int i;
    for (i = 0; i < Size; i++) if (Data()[i]) return false;
    return true;
}

/* True if a save's committed entry holds exactly Want. */
static bool MetaIs(const char *Uuid, const char *Name, const char *Want)
{
    char Got[RC_SAVE_META_BYTES];
    int n = rc_SaveMetaGet(Uuid, Name, Got, sizeof Got);
    return n == (int)strlen(Want) && memcmp(Got, Want, (size_t)n) == 0;
}

static void Upper(const char *In, char Out[37])
{
    int i;
    for (i = 0; i < 36 && In[i]; i++)
        Out[i] = (In[i] >= 'a' && In[i] <= 'z') ? (char)(In[i] - 'a' + 'A') : In[i];
    Out[i] = '\0';
}

/* Reads the stored record of a save, in lowercase, so hex reads the same
 * either way. */
static int ReadLower(const char *Uuid)
{
    int n = rct_StorageRead(Uuid, Record, sizeof Record), i;
    for (i = 0; i < n && Record[i]; i++)
        if (Record[i] >= 'A' && Record[i] <= 'Z') Record[i] = (char)(Record[i] - 'A' + 'a');
    return n;
}

bool test_Save(int Step)
{
    static const char *const BAD_IDS[] = {
        "00000000-0000-0000-0000-000000000000",     /* all zero */
        "not-a-uuid",
        "7881df48-3ce9-44e2-b29a-8735f595b6f",      /* 35 characters */
        "7881df48-3ce9-44e2-b29a-8735f595b6f2a",    /* 37 */
        "7881df483ce944e2b29a8735f595b6f20000",     /* no dashes */
        "7881df4-83ce9-44e2-b29a-8735f595b6f2",     /* a dash out of place */
        "7881df48-3ce9-44e2-b29a-8735f595b6fg",     /* not hex */
    };
    static const char *const RESERVED[RC_SAVE_RESERVED_ENTRIES] = {
        "title", "game_id", "game_version", "company", "platform_code", "year" };
    char Upper1[37], Name[40], Text[300], Got[16];
    uint32_t Score;
    int i, n;

    switch (Step) {
    case 0:
        ClearStorage();

        GROUP("nothing open yet");
        CHECK_EQ(rc_SaveState(), RC_SAVE_NOT_OPEN);
        CHECK_EQ(rc_SaveSize(), 0);
        CHECK(rc_SaveData() != NULL);
        CHECK(!rc_SaveMetaSet("score", "x", 1));
        CHECK(!rc_SaveCommit());
        CHECK(!bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR));
        CHECK(!rc_SaveExists(GAME));
        CHECK_EQ(rc_SaveMetaGet(GAME, "title", NULL, 0), -1);

        GROUP("UUIDs that are not ones");
        for (i = 0; i < (int)(sizeof BAD_IDS / sizeof BAD_IDS[0]); i++) {
            CHECK_EQ(bios__SaveOpen(BAD_IDS[i], KEY, 8192), RC_SAVE_BAD_ID);
            CHECK_EQ(rc_SaveState(), RC_SAVE_BAD_ID);
            CHECK(!rc_SaveExists(BAD_IDS[i]));
            CHECK_EQ(rc_SaveMetaGet(BAD_IDS[i], "title", NULL, 0), -1);
        }
        CHECK_EQ(bios__SaveOpen(NULL, KEY, 8192), RC_SAVE_BAD_ID);
        CHECK(!bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR));
        CHECK(!rc_SaveCommit());

        GROUP("a new save");
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_NEW);
        CHECK_EQ(rc_SaveState(), RC_SAVE_NEW);
        CHECK_EQ(rc_SaveSize(), 8192);
        CHECK(AllZero(8192));
        CHECK(!rc_SaveExists(GAME));            /* nothing is written until a commit */
        CHECK(bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR));
        CHECK(rc_SaveCommit());
        CHECK(rc_SaveExists(GAME));
        CHECK_EQ(rc_SaveState(), RC_SAVE_NEW);  /* what the open found, still */
        CHECK(MetaIs(GAME, "title", BIOS_GAME_TITLE));
        CHECK(MetaIs(GAME, "game_id", GAME));
        CHECK(MetaIs(GAME, "game_version", BIOS_GAME_VERSION));
        CHECK(MetaIs(GAME, "company", BIOS_GAME_COMPANY));
        CHECK(MetaIs(GAME, "platform_code", PLATFORM));
        CHECK(MetaIs(GAME, "year", BIOS_GAME_YEAR));
        CHECK(!bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR));

        GROUP("the stored record");
        n = ReadLower(GAME);
        CHECK(n > 0);
        CHECK(strncmp(Record, "rcsave 1\n", 9) == 0);
        snprintf(Text, sizeof Text, "\nid %s\n", GAME);
        CHECK(strstr(Record, Text) != NULL);
        snprintf(Text, sizeof Text, "\nkey %04x\n", (unsigned)KEY);
        CHECK(strstr(Record, Text) != NULL);
        CHECK(strstr(Record, "\ndata ") != NULL);
        CHECK(strstr(Record, "\nmeta title ") != NULL);
        break;

    case 1:
        GROUP("a loaded save");
        Data()[0] = 0xA5;
        Data()[5000] = 7;
        Data()[8191] = 0x5A;
        Score = 123456u;
        CHECK(rc_SaveMetaSet("hiscore", &Score, sizeof Score));
        CHECK(rc_SaveCommit());
        Upper(GAME, Upper1);
        CHECK_EQ(bios__SaveOpen(Upper1, KEY, 8192), RC_SAVE_LOADED);    /* any case */
        CHECK_EQ(rc_SaveState(), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 0xA5);
        CHECK_EQ(Data()[5000], 7);
        CHECK_EQ(Data()[8191], 0x5A);
        CHECK(rc_SaveExists(Upper1));
        Score = 0;
        CHECK_EQ(rc_SaveMetaGet(Upper1, "hiscore", &Score, sizeof Score), 4);
        CHECK_EQ(Score, 123456u);
        CHECK(MetaIs(GAME, "title", BIOS_GAME_TITLE));

        GROUP("the working copy");
        Data()[0] = 1;
        rc_SaveRevert();                        /* back to what is stored */
        CHECK_EQ(Data()[0], 0xA5);
        CHECK(rc_SaveMetaSet("temp", "abc", 3));
        CHECK_EQ(rc_SaveMetaGet(GAME, "temp", NULL, 0), -1);    /* reads what is committed */
        rc_SaveRevert();
        CHECK(rc_SaveCommit());
        CHECK_EQ(rc_SaveMetaGet(GAME, "temp", NULL, 0), -1);    /* the revert dropped it */
        Data()[0] = 2;
        rc_Reset();                             /* a reset keeps the working copy */
        CHECK_EQ(Data()[0], 2);
        CHECK_EQ(rc_SaveState(), RC_SAVE_LOADED);
        CHECK_EQ(rc_SaveSize(), 8192);
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);  /* an open drops it */
        CHECK_EQ(Data()[0], 0xA5);
        break;

    case 2:
        GROUP("sizes of save RAM");
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 0), RC_SAVE_LOADED);
        CHECK_EQ(rc_SaveSize(), 0);
        bios__SaveOpen(GAME, KEY, 1);
        CHECK_EQ(rc_SaveSize(), RC_SAVE_SIZE_MIN);  /* the next size up */
        bios__SaveOpen(GAME, KEY, 4096);
        CHECK_EQ(rc_SaveSize(), 4096);
        bios__SaveOpen(GAME, KEY, 5000);
        CHECK_EQ(rc_SaveSize(), 8192);
        bios__SaveOpen(GAME, KEY, 65537);
        CHECK_EQ(rc_SaveSize(), 131072);
        bios__SaveOpen(GAME, KEY, RC_SAVE_SIZE_MAX);
        CHECK_EQ(rc_SaveSize(), RC_SAVE_SIZE_MAX);
        bios__SaveOpen(GAME, KEY, 200000);      /* the largest */
        CHECK_EQ(rc_SaveSize(), RC_SAVE_SIZE_MAX);
        bios__SaveOpen(GAME, KEY, -5);
        CHECK_EQ(rc_SaveSize(), 0);

        GROUP("a save opened at another size keeps what fits");
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 4096), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 0xA5);
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 16384), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 0xA5);
        CHECK_EQ(Data()[5000], 7);
        CHECK_EQ(Data()[8191], 0x5A);
        CHECK_EQ(Data()[8192], 0);              /* the rest starts as zeros */
        CHECK_EQ(Data()[16383], 0);

        GROUP("a save of size 0 holds the console's entries alone");
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 0), RC_SAVE_LOADED);
        CHECK(rc_SaveData() != NULL);
        CHECK(!rc_SaveMetaSet("score", "x", 1));
        CHECK(!bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR));
        CHECK(rc_SaveCommit());
        CHECK_EQ(rc_SaveMetaGet(GAME, "hiscore", NULL, 0), -1);
        CHECK(MetaIs(GAME, "title", BIOS_GAME_TITLE));
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        CHECK(AllZero(8192));                   /* it had no save RAM to keep */
        break;

    case 3:
        GROUP("the key");
        Data()[0] = 0x11;
        CHECK(rc_SaveCommit());
        CHECK_EQ(bios__SaveOpen(GAME, OTHER_KEY, 8192), RC_SAVE_LOCKED);
        CHECK_EQ(rc_SaveState(), RC_SAVE_LOCKED);
        CHECK(AllZero(8192));                   /* nothing was read */
        Data()[0] = 0x22;
        CHECK(!rc_SaveCommit());
        CHECK(!bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR));
        CHECK(rc_SaveExists(GAME));             /* whatever its key */
        CHECK(MetaIs(GAME, "title", BIOS_GAME_TITLE));      /* and anyone reads it */
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 0x11);              /* the locked commit wrote nothing */

        /* Written with another key since the open: the commit is refused. */
        snprintf(Text, sizeof Text, "RCSAVE 1\nid %s\nkey %04x\ndata \n", GAME, (unsigned)OTHER_KEY);
        rct_StorageWrite(GAME, Text);
        CHECK(!rc_SaveCommit());
        rct_StorageRemove(GAME);
        CHECK(rc_SaveCommit());
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 0x11);

        GROUP("records that cannot be read");
        rct_StorageWrite(SPARE, "garbage");
        CHECK_EQ(bios__SaveOpen(SPARE, KEY, 4096), RC_SAVE_DAMAGED);
        CHECK_EQ(rc_SaveState(), RC_SAVE_DAMAGED);
        CHECK(!rc_SaveCommit());
        CHECK(!bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR));
        CHECK(rc_SaveExists(SPARE));
        snprintf(Text, sizeof Text, "RCSAVE 1\nid %s\ndata \n", SPARE);         /* no key */
        rct_StorageWrite(SPARE, Text);
        CHECK_EQ(bios__SaveOpen(SPARE, KEY, 4096), RC_SAVE_DAMAGED);
        snprintf(Text, sizeof Text, "RCSAVE 1\nkey %04x\ndata \n", (unsigned)KEY); /* no id */
        rct_StorageWrite(SPARE, Text);
        CHECK_EQ(bios__SaveOpen(SPARE, KEY, 4096), RC_SAVE_DAMAGED);
        snprintf(Text, sizeof Text, "RCSAVE 1\nid %s\nkey %04x\ndata \n", OTHER, (unsigned)KEY);
        rct_StorageWrite(SPARE, Text);          /* another save's id */
        CHECK_EQ(bios__SaveOpen(SPARE, KEY, 4096), RC_SAVE_DAMAGED);
        snprintf(Text, sizeof Text, "RCSAVE 9\nid %s\nkey %04x\ndata \n", SPARE, (unsigned)KEY);
        rct_StorageWrite(SPARE, Text);          /* another format */
        CHECK_EQ(bios__SaveOpen(SPARE, KEY, 4096), RC_SAVE_DAMAGED);

        GROUP("a record written in the documented format");
        /* AQID is the bytes 1, 2, 3 in base64, and aGk= is "hi". */
        snprintf(Text, sizeof Text, "RCSAVE 1\nid %s\nkey %04x\ndata AQID\nmeta note aGk=\n",
                 SPARE, (unsigned)KEY);
        rct_StorageWrite(SPARE, Text);
        CHECK_EQ(bios__SaveOpen(SPARE, KEY, 4096), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 1);
        CHECK_EQ(Data()[1], 2);
        CHECK_EQ(Data()[2], 3);
        CHECK_EQ(Data()[3], 0);
        CHECK(MetaIs(SPARE, "note", "hi"));
        rct_StorageRemove(SPARE);
        break;

    case 4:
        GROUP("metadata names");
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        CHECK(rc_SaveMetaSet("a", "1", 1));
        CHECK(rc_SaveMetaSet("z_9-x", "1", 1));
        CHECK(rc_SaveMetaSet("abcdefghijklmnopqrstuvwxyz01234", "1", 1));     /* 31 */
        CHECK(!rc_SaveMetaSet("abcdefghijklmnopqrstuvwxyz012345", "1", 1));   /* 32 */
        CHECK(!rc_SaveMetaSet("", "1", 1));
        CHECK(!rc_SaveMetaSet(NULL, "1", 1));
        CHECK(!rc_SaveMetaSet("Hi", "1", 1));
        CHECK(!rc_SaveMetaSet("a b", "1", 1));
        CHECK(!rc_SaveMetaSet("x.y", "1", 1));
        for (i = 0; i < RC_SAVE_RESERVED_ENTRIES; i++) {
            CHECK(!rc_SaveMetaSet(RESERVED[i], "1", 1));    /* the console's own */
            rc_SaveMetaClear(RESERVED[i]);
        }
        CHECK(rc_SaveMetaSet("empty", "", 0));  /* an entry with no bytes */
        CHECK(rc_SaveCommit());
        for (i = 0; i < RC_SAVE_RESERVED_ENTRIES; i++)
            CHECK(rc_SaveMetaGet(GAME, RESERVED[i], NULL, 0) > 0);  /* they stayed */
        CHECK(MetaIs(GAME, "title", BIOS_GAME_TITLE));
        CHECK_EQ(rc_SaveMetaGet(GAME, "empty", NULL, 0), 0);
        CHECK_EQ(rc_SaveMetaGet(GAME, "abcdefghijklmnopqrstuvwxyz01234", NULL, 0), 1);

        GROUP("setting, replacing, clearing and reading entries");
        CHECK(rc_SaveMetaSet("a", "abcdef", 6));    /* replaces the one of that name */
        rc_SaveMetaClear("z_9-x");
        rc_SaveMetaClear("nothing");            /* not there: nothing happens */
        CHECK(rc_SaveCommit());
        CHECK(MetaIs(GAME, "a", "abcdef"));
        CHECK_EQ(rc_SaveMetaGet(GAME, "z_9-x", NULL, 0), -1);
        memset(Got, '#', sizeof Got);
        CHECK_EQ(rc_SaveMetaGet(GAME, "a", Got, 3), 6);     /* the whole length... */
        CHECK(memcmp(Got, "abc#", 4) == 0);                 /* ...and at most 3 bytes */
        CHECK_EQ(rc_SaveMetaGet(GAME, "a", NULL, 0), 6);
        CHECK_EQ(rc_SaveMetaGet(GAME, "missing", Got, 3), -1);
        CHECK_EQ(rc_SaveMetaGet(OTHER, "title", Got, 3), -1);  /* no such save */

        GROUP("the game's share of metadata");
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 0), RC_SAVE_LOADED);
        CHECK(rc_SaveCommit());                 /* leaves the console's six alone */
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        for (i = 0; i < RC_SAVE_META_ENTRIES - RC_SAVE_RESERVED_ENTRIES; i++) {
            snprintf(Name, sizeof Name, "e%02d", i);
            CHECK(rc_SaveMetaSet(Name, "1", 1));
        }
        CHECK(!rc_SaveMetaSet("one-too-many", "1", 1));
        CHECK(rc_SaveMetaSet("e00", "22", 2));  /* replacing still fits */
        for (i = 0; i < RC_SAVE_META_ENTRIES - RC_SAVE_RESERVED_ENTRIES; i++) {
            snprintf(Name, sizeof Name, "e%02d", i);
            rc_SaveMetaClear(Name);
        }
        memset(Record, 'v', RC_SAVE_META_BYTES);
        n = RC_SAVE_META_BYTES - RC_SAVE_RESERVED_BYTES;
        CHECK(rc_SaveMetaSet("big", Record, n));
        CHECK(!rc_SaveMetaSet("small", Record, 1));     /* the bytes are all taken */
        CHECK(rc_SaveMetaSet("big", Record, n));        /* replacing counts once */
        CHECK(!rc_SaveMetaSet("big", Record, n + 1));
        CHECK(rc_SaveCommit());
        CHECK_EQ(rc_SaveMetaGet(GAME, "big", NULL, 0), n);
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        CHECK(!rc_SaveMetaSet("small", Record, 1));     /* still full once loaded */
        rc_SaveMetaClear("big");
        CHECK(rc_SaveMetaSet("small", Record, 1));
        Data()[0] = 0x44;
        CHECK(rc_SaveCommit());
        break;

    case 5:
        GROUP("the console's entries are cut short and printable");
        Upper(OTHER, Upper1);
        CHECK_EQ(bios__SaveOpen(Upper1, OTHER_KEY, 4096), RC_SAVE_NEW);
        memset(Text, 'T', 70);                  /* 70 characters, one a tab */
        Text[5] = '\t';
        Text[70] = '\0';
        CHECK(bios__SaveStamp(Text, "1.2.3.4.5.6.7.8.9", "Big\x7f" "Company Incorporated Limited", "2026-12-11"));
        CHECK(rc_SaveCommit());
        n = rc_SaveMetaGet(OTHER, "title", Record, RC_SAVE_META_BYTES);
        CHECK_EQ(n, RC_SAVE_TITLE_MAX);
        CHECK_EQ(Record[5], '?');
        CHECK_EQ(Record[6], 'T');
        CHECK(MetaIs(OTHER, "game_version", "1.2.3.4.5.6.7.8"));            /* 15 */
        CHECK(MetaIs(OTHER, "company", "Big?Company Incorporated Limite"));  /* 31 */
        CHECK(MetaIs(OTHER, "year", "2026-12-"));                           /* 8 */
        CHECK(MetaIs(OTHER, "game_id", OTHER));     /* lowercase */
        CHECK(MetaIs(OTHER, "platform_code", PLATFORM));
        CHECK(!bios__SaveStamp(Text, "1.2.3.4.5.6.7.8.9", "Big\x7f" "Company Incorporated Limited", "2026-12-11"));
        CHECK(bios__SaveStamp(Text, "2", "Big\x7f" "Company Incorporated Limited", "2026-12-11"));
        CHECK(rc_SaveCommit());
        CHECK(MetaIs(OTHER, "game_version", "2"));

        GROUP("two games' saves are apart");
        Data()[0] = 0x77;
        CHECK(rc_SaveCommit());
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 0x44);
        CHECK_EQ(rc_SaveMetaGet(GAME, "small", NULL, 0), 1);
        CHECK(MetaIs(GAME, "title", BIOS_GAME_TITLE));
        CHECK(MetaIs(OTHER, "game_version", "2"));  /* read from the other game */
        CHECK_EQ(bios__SaveOpen(OTHER, OTHER_KEY, 4096), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 0x77);

        GROUP("storage that refuses");
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        Data()[0] = 0x33;
        rct_StorageRefuse(true);
        CHECK(!rc_SaveCommit());
        rct_StorageRefuse(false);
        CHECK(rc_SaveCommit());
        CHECK_EQ(bios__SaveOpen(GAME, KEY, 8192), RC_SAVE_LOADED);
        CHECK_EQ(Data()[0], 0x33);
        break;

    case 6:
        GROUP("the largest save, full");
        CHECK_EQ(bios__SaveOpen(SPARE, KEY, RC_SAVE_SIZE_MAX), RC_SAVE_NEW);
        for (i = 0; i < RC_SAVE_SIZE_MAX; i++) Data()[i] = (uint8_t)(i * 7 + 3);
        /* 26 entries that use the game's 868 bytes: 25 of 33 and one of 43. */
        for (i = 0; i < RC_SAVE_META_ENTRIES - RC_SAVE_RESERVED_ENTRIES; i++) {
            memset(Text, 'a' + i, 43);
            snprintf(Name, sizeof Name, "entry-%02d", i);
            CHECK(rc_SaveMetaSet(Name, Text, i == 0 ? 43 : 33));
        }
        CHECK(bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR));
        CHECK(rc_SaveCommit());
        memset(rc_SaveData(), 0, RC_SAVE_SIZE_MAX);
        CHECK_EQ(bios__SaveOpen(SPARE, KEY, RC_SAVE_SIZE_MAX), RC_SAVE_LOADED);
        n = 0;
        for (i = 0; i < RC_SAVE_SIZE_MAX; i++) if (Data()[i] != (uint8_t)(i * 7 + 3)) n++;
        CHECK_EQ(n, 0);
        CHECK_EQ(rc_SaveMetaGet(SPARE, "entry-00", NULL, 0), 43);
        CHECK_EQ(rc_SaveMetaGet(SPARE, "entry-25", Got, 1), 33);
        CHECK_EQ(Got[0], 'a' + 25);
        CHECK(MetaIs(SPARE, "title", BIOS_GAME_TITLE));

        ClearStorage();
        break;

    default:
        return false;
    }
    return true;
}
