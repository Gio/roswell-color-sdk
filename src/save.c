/* save.c - the game's save: a block of save RAM and named metadata, kept under
 * the game's UUID and written only with the game's key. See rc_dev.h section 14.
 *
 * A save is stored as one item of text, one field to a line:
 *
 *     RCSAVE 1
 *     id 3f2a9c1e-7b4d-4e8a-9c21-5d6e7f809a1b
 *     key 5a3c
 *     data <the save RAM, base64>
 *     meta title <the entry's value, base64>
 *     meta hiscore <...>
 *
 * The BIOS opens it with bios__SaveOpen(), which reads it into the working copy
 * below, and stamps the console's entries into it with bios__SaveStamp(). The game
 * changes the working copy, and rc_SaveCommit() writes the whole of it back at
 * once. */

#include <stdio.h>
#include <string.h>

#include "internal.h"

#define ID_CHARS       36
#define STORAGE_CHARS  (8 + ID_CHARS)          /* "rc.save." and the id */
#define BASE64_CHARS(n) (4 * (((n) + 2) / 3))

/* Room for the longest record and its terminating zero: the header lines (64
 * characters with the line breaks), the largest save RAM, and every metadata
 * entry at its longest, with room to spare. */
#define RECORD_MAX (80 + BASE64_CHARS(RC_SAVE_SIZE_MAX) + BASE64_CHARS(RC_SAVE_META_BYTES) + \
                    RC_SAVE_META_ENTRIES * (8 + RC_SAVE_NAME_MAX + 4))

/* The console's own metadata entries: every save has them, the BIOS stamps
 * them, and a game can read them but never set them. */
static const char *const RESERVED[RC_SAVE_RESERVED_ENTRIES] = {
    "title", "game_id", "game_version", "company", "platform_code", "year"
};

typedef struct {
    char Name[RC_SAVE_NAME_MAX + 1];
    int  Offset, Length;                       /* the value, in MetaBytes */
} MetaEntry;

/* The working copy, and what the open found. */
static int       Found = RC_SAVE_NOT_OPEN;
static char      OpenId[ID_CHARS + 1];
static uint16_t  OpenKey;
static int       OpenSize;
static uint8_t   Ram[RC_SAVE_SIZE_MAX];
static MetaEntry Meta[RC_SAVE_META_ENTRIES];
static int       MetaCount, MetaUsed;
static uint8_t   MetaBytes[RC_SAVE_META_BYTES];

/* Room to read or build one record, and to decode one value. */
static char      Record[RECORD_MAX];
static uint8_t   Scratch[RC_SAVE_META_BYTES];

/* --- Names and sizes ----------------------------------------------------- */

static int HexValue(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Copies a UUID in its 36-character form to Out, in lowercase. False if it is
 * not one, or if it is the all-zero UUID. */
static bool ReadId(const char *Uuid, char Out[ID_CHARS + 1])
{
    bool AllZero = true;
    int i;

    if (!Uuid) return false;
    for (i = 0; i < ID_CHARS; i++) {
        char c = Uuid[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') return false;
        } else {
            if (HexValue(c) < 0) return false;
            if (c != '0') AllZero = false;
            if (c >= 'A' && c <= 'F') c = (char)(c - 'A' + 'a');
        }
        Out[i] = c;
    }
    Out[ID_CHARS] = '\0';
    return Uuid[ID_CHARS] == '\0' && !AllZero;
}

/* The name a save is stored under. */
static void StorageName(const char *Id, char Out[STORAGE_CHARS + 1])
{
    snprintf(Out, STORAGE_CHARS + 1, "rc.save.%s", Id);
}

/* 1..RC_SAVE_NAME_MAX characters of a-z, 0-9, '_' and '-'. */
static bool NameOk(const char *Name)
{
    int i;

    if (!Name || !Name[0]) return false;
    for (i = 0; Name[i]; i++) {
        char c = Name[i];
        if (i == RC_SAVE_NAME_MAX) return false;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}

static bool IsReserved(const char *Name)
{
    int i;

    for (i = 0; i < RC_SAVE_RESERVED_ENTRIES; i++)
        if (strcmp(Name, RESERVED[i]) == 0) return true;
    return false;
}

/* The save sizes are 0 and the powers of two from RC_SAVE_SIZE_MIN to
 * RC_SAVE_SIZE_MAX. Any other size counts as the next one up, or as the largest. */
static int LegalSize(int Size)
{
    int Legal = RC_SAVE_SIZE_MIN;

    if (Size <= 0) return 0;

    while (Legal < Size && Legal < RC_SAVE_SIZE_MAX) Legal *= 2;
    return Legal;
}

/* --- Base64 -------------------------------------------------------------- */

static const char BASE64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/* Writes Length bytes as base64 and returns the characters written. */
static int Base64Encode(const uint8_t *In, int Length, char *Out)
{
    int i, n = 0;

    for (i = 0; i + 2 < Length; i += 3) {
        uint32_t v = ((uint32_t)In[i] << 16) | ((uint32_t)In[i + 1] << 8) | In[i + 2];
        Out[n++] = BASE64[(v >> 18) & 63];
        Out[n++] = BASE64[(v >> 12) & 63];
        Out[n++] = BASE64[(v >> 6) & 63];
        Out[n++] = BASE64[v & 63];
    }
    if (Length - i == 1) {
        uint32_t v = (uint32_t)In[i] << 16;
        Out[n++] = BASE64[(v >> 18) & 63];
        Out[n++] = BASE64[(v >> 12) & 63];
        Out[n++] = '=';
        Out[n++] = '=';
    } else if (Length - i == 2) {
        uint32_t v = ((uint32_t)In[i] << 16) | ((uint32_t)In[i + 1] << 8);
        Out[n++] = BASE64[(v >> 18) & 63];
        Out[n++] = BASE64[(v >> 12) & 63];
        Out[n++] = BASE64[(v >> 6) & 63];
        Out[n++] = '=';
    }
    return n;
}

static int Base64Value(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

/* Decodes Chars characters of base64, writing at most Max bytes to Out.
 * Returns the length of the whole value, which may be more than Max, or -1 if
 * the text is not base64. */
static int Base64Decode(const char *In, int Chars, uint8_t *Out, int Max)
{
    int i, k, n = 0, Pad = 0;

    if (Chars % 4) return -1;
    if (Chars >= 1 && In[Chars - 1] == '=') Pad++;
    if (Chars >= 2 && In[Chars - 2] == '=') Pad++;

    for (i = 0; i < Chars; i += 4) {
        uint32_t v = 0;
        int Bytes = (i + 4 == Chars) ? 3 - Pad : 3;

        for (k = 0; k < 4; k++) {
            int x = 0;
            if (i + k < Chars - Pad) {
                x = Base64Value(In[i + k]);
                if (x < 0) return -1;
            }
            v = (v << 6) | (uint32_t)x;
        }
        for (k = 0; k < Bytes; k++) {
            if (n < Max) Out[n] = (uint8_t)(v >> (16 - 8 * k));
            n++;
        }
    }
    return n;
}

/* --- Reading a record ---------------------------------------------------- */

/* The next line of the record in Record, from *At. False at the end. */
static bool NextLine(int Length, int *At, const char **Line, int *Chars)
{
    int Start = *At, End = Start;

    if (Start >= Length) return false;
    while (End < Length && Record[End] != '\n') End++;
    *Line = Record + Start;
    *Chars = End - Start;
    if (*Chars > 0 && Record[End - 1] == '\r') (*Chars)--;   /* edited on Windows */
    *At = End + 1;
    return true;
}

/* True if the line is Word, a space, and the rest, which Rest is pointed at. */
static bool Field(const char *Line, int Chars, const char *Word, const char **Rest, int *RestChars)
{
    int n = (int)strlen(Word);

    if (Chars <= n || memcmp(Line, Word, (size_t)n) != 0 || Line[n] != ' ') return false;
    *Rest = Line + n + 1;
    *RestChars = Chars - n - 1;
    return true;
}

/* Splits a metadata value "name base64" into its name, as a string, and its
 * value. False if the name is not a legal one. */
static bool MetaField(const char *Rest, int Chars, char Name[RC_SAVE_NAME_MAX + 1],
                      const char **Value, int *ValueChars)
{
    int n = 0;

    while (n < Chars && Rest[n] != ' ') n++;
    if (n == Chars || n > RC_SAVE_NAME_MAX) return false;
    memcpy(Name, Rest, (size_t)n);
    Name[n] = '\0';
    *Value = Rest + n + 1;
    *ValueChars = Chars - n - 1;
    return NameOk(Name);
}

/* Reads the record of a save into Record. Returns its length, -1 if there is
 * none, or RECORD_MAX if it is too long to be one of ours. */
static int ReadRecord(const char *Id)
{
    char Name[STORAGE_CHARS + 1];
    int Length;

    StorageName(Id, Name);
    Length = rc__PlatformSaveRead(Name, Record, RECORD_MAX);
    return Length >= RECORD_MAX ? RECORD_MAX : Length;
}

/* Checks the record in Record against the save named Id and its key: the
 * header, the id and the key must all be there and readable. Returns
 * RC_SAVE_LOADED if Key may write it, RC_SAVE_LOCKED if it has another key, or
 * RC_SAVE_DAMAGED. */
static int CheckRecord(int Length, const char *Id, uint16_t Key)
{
    const char *Line, *Rest;
    int Chars, RestChars, At = 0, StoredKey = -1, i;
    bool HaveId = false;

    if (Length < 0 || Length >= RECORD_MAX) return RC_SAVE_DAMAGED;
    if (!NextLine(Length, &At, &Line, &Chars) || Chars != 8 || memcmp(Line, "RCSAVE 1", 8) != 0)
        return RC_SAVE_DAMAGED;

    while (NextLine(Length, &At, &Line, &Chars)) {
        if (Field(Line, Chars, "id", &Rest, &RestChars)) {
            if (RestChars != ID_CHARS || memcmp(Rest, Id, ID_CHARS) != 0) return RC_SAVE_DAMAGED;
            HaveId = true;
        } else if (Field(Line, Chars, "key", &Rest, &RestChars)) {
            if (RestChars != 4) return RC_SAVE_DAMAGED;
            StoredKey = 0;
            for (i = 0; i < 4; i++) {
                int x = HexValue(Rest[i]);
                if (x < 0) return RC_SAVE_DAMAGED;
                StoredKey = StoredKey * 16 + x;
            }
        }
    }
    if (!HaveId || StoredKey < 0) return RC_SAVE_DAMAGED;
    return StoredKey == Key ? RC_SAVE_LOADED : RC_SAVE_LOCKED;
}

/* --- The working copy's metadata ----------------------------------------- */

static int FindMeta(const char *Name)
{
    int i;

    for (i = 0; i < MetaCount; i++)
        if (strcmp(Meta[i].Name, Name) == 0) return i;
    return -1;
}

static void RemoveMeta(int Index)
{
    int i, Offset = Meta[Index].Offset, Length = Meta[Index].Length;

    memmove(MetaBytes + Offset, MetaBytes + Offset + Length, (size_t)(MetaUsed - Offset - Length));
    MetaUsed -= Length;
    for (i = Index; i + 1 < MetaCount; i++) Meta[i] = Meta[i + 1];
    MetaCount--;
    for (i = 0; i < MetaCount; i++)
        if (Meta[i].Offset > Offset) Meta[i].Offset -= Length;
}

/* Sets an entry, replacing one of the same name. False, changing nothing, if
 * it does not fit. Name must already be legal. */
static bool PutMeta(const char *Name, const uint8_t *Value, int Length)
{
    int Index = FindMeta(Name);
    int Free = RC_SAVE_META_BYTES - MetaUsed + (Index >= 0 ? Meta[Index].Length : 0);

    if (Length < 0 || Length > Free) return false;
    if (Index < 0 && MetaCount == RC_SAVE_META_ENTRIES) return false;
    if (Index >= 0) RemoveMeta(Index);

    strcpy(Meta[MetaCount].Name, Name);
    Meta[MetaCount].Offset = MetaUsed;
    Meta[MetaCount].Length = Length;
    if (Length > 0) memcpy(MetaBytes + MetaUsed, Value, (size_t)Length);
    MetaUsed += Length;
    MetaCount++;
    return true;
}

/* What the game's own entries take, leaving out the one named Except. */
static void GameUse(const char *Except, int *Count, int *Bytes)
{
    int i;

    *Count = 0;
    *Bytes = 0;
    for (i = 0; i < MetaCount; i++) {
        if (IsReserved(Meta[i].Name) || strcmp(Meta[i].Name, Except) == 0) continue;
        (*Count)++;
        *Bytes += Meta[i].Length;
    }
}

/* Sets a reserved entry to text, unless it already holds exactly that. True if
 * it changed. */
static bool PutText(const char *Name, const char *Text, int Length)
{
    int Index = FindMeta(Name);

    if (Index >= 0 && Meta[Index].Length == Length &&
        memcmp(MetaBytes + Meta[Index].Offset, Text, (size_t)Length) == 0) return false;
    return PutMeta(Name, (const uint8_t *)Text, Length);
}

/* Copies at most Max characters of In to Out as printable ASCII: any other
 * character becomes '?'. NULL is empty. Returns the length. */
static int CleanText(const char *In, int Max, char *Out)
{
    int n = 0;

    if (!In) return 0;
    while (n < Max && In[n]) {
        char c = In[n];
        Out[n++] = (c >= 0x20 && c <= 0x7E) ? c : '?';
    }
    return n;
}

/* Empties the working copy: save RAM zeroed, no metadata. */
static void ClearWorkingCopy(void)
{
    memset(Ram, 0, sizeof Ram);
    MetaCount = 0;
    MetaUsed = 0;
}

/* Loads the save RAM and metadata of the record in Record, already checked,
 * into the working copy. False if any of it cannot be read. */
static bool LoadRecord(int Length)
{
    const char *Line, *Rest, *Value;
    char Name[RC_SAVE_NAME_MAX + 1];
    int Chars, RestChars, ValueChars, At = 0, n;

    NextLine(Length, &At, &Line, &Chars);           /* the header, already checked */
    while (NextLine(Length, &At, &Line, &Chars)) {
        if (Field(Line, Chars, "data", &Rest, &RestChars)) {
            /* A save kept at another size keeps what fits of its save RAM. */
            if (Base64Decode(Rest, RestChars, Ram, OpenSize) < 0) return false;
        } else if (Field(Line, Chars, "meta", &Rest, &RestChars)) {
            if (!MetaField(Rest, RestChars, Name, &Value, &ValueChars)) return false;
            if (OpenSize == 0 && !IsReserved(Name)) continue;   /* a 0K save holds only the console's */
            n = Base64Decode(Value, ValueChars, Scratch, RC_SAVE_META_BYTES);
            if (n < 0 || n > RC_SAVE_META_BYTES || !PutMeta(Name, Scratch, n)) return false;
        }
    }
    return true;
}

/* --- The API ------------------------------------------------------------- */

static bool Writable(void) { return Found == RC_SAVE_NEW || Found == RC_SAVE_LOADED; }

/* Reads the stored save into the working copy, if Key may write it. The working
 * copy is empty otherwise. Returns what it found. */
static int Load(int Length, uint16_t Key)
{
    int State = CheckRecord(Length, OpenId, Key);

    if (State == RC_SAVE_LOADED && !LoadRecord(Length)) State = RC_SAVE_DAMAGED;
    if (State != RC_SAVE_LOADED) ClearWorkingCopy();
    return State;
}

int bios__SaveOpen(const char *Uuid, uint16_t Key, int Size)
{
    int Length;

    ClearWorkingCopy();
    OpenKey = Key;
    OpenSize = LegalSize(Size);
    if (!ReadId(Uuid, OpenId)) {
        OpenId[0] = '\0';
        return Found = RC_SAVE_BAD_ID;
    }

    Length = ReadRecord(OpenId);
    if (Length < 0) return Found = RC_SAVE_NEW;
    return Found = Load(Length, Key);
}

bool bios__SaveStamp(const char *Title, const char *Version, const char *Company, const char *Year)
{
    char Text[RC_SAVE_TITLE_MAX];
    const char *Platform = rc_Dmg() ? "RP" : "RPC";
    bool Changed = false;

    if (!Writable()) return false;
    Changed |= PutText("title", Text, CleanText(Title, RC_SAVE_TITLE_MAX, Text));
    Changed |= PutText("game_id", OpenId, ID_CHARS);
    Changed |= PutText("game_version", Text, CleanText(Version, RC_SAVE_VERSION_MAX, Text));
    Changed |= PutText("company", Text, CleanText(Company, RC_SAVE_COMPANY_MAX, Text));
    Changed |= PutText("platform_code", Platform, (int)strlen(Platform));
    Changed |= PutText("year", Text, CleanText(Year, RC_SAVE_YEAR_CHARS, Text));
    return Changed;
}

int rc_SaveState(void) { return Found; }

int rc_SaveSize(void) { return Found == RC_SAVE_NOT_OPEN ? 0 : OpenSize; }

void *rc_SaveData(void) { return Ram; }

void rc_SaveRevert(void)
{
    int Length;

    if (!Writable()) return;
    ClearWorkingCopy();
    Length = ReadRecord(OpenId);
    if (Length >= 0) Load(Length, OpenKey);
}

bool rc_SaveMetaSet(const char *Name, const void *Data, int Size)
{
    int Count, Bytes;

    if (Found == RC_SAVE_NOT_OPEN || OpenSize == 0) return false;
    if (!NameOk(Name) || IsReserved(Name) || Size < 0 || (Size > 0 && !Data)) return false;

    /* The console's entries keep room of their own, whatever the game sets. */
    GameUse(Name, &Count, &Bytes);
    if (Count + 1 > RC_SAVE_META_ENTRIES - RC_SAVE_RESERVED_ENTRIES) return false;
    if (Bytes + Size > RC_SAVE_META_BYTES - RC_SAVE_RESERVED_BYTES) return false;
    return PutMeta(Name, (const uint8_t *)Data, Size);
}

void rc_SaveMetaClear(const char *Name)
{
    int Index;

    if (!NameOk(Name) || IsReserved(Name)) return;
    Index = FindMeta(Name);
    if (Index >= 0) RemoveMeta(Index);
}

bool rc_SaveCommit(void)
{
    char Name[STORAGE_CHARS + 1];
    int Length, i;

    if (!Writable()) return false;

    /* The key is checked against what is stored now, not only at the open:
     * something else may have written the save since. */
    Length = ReadRecord(OpenId);
    if (Length >= 0 && CheckRecord(Length, OpenId, OpenKey) != RC_SAVE_LOADED) return false;

    Length = snprintf(Record, RECORD_MAX, "RCSAVE 1\nid %s\nkey %04x\ndata ", OpenId, (unsigned)OpenKey);
    Length += Base64Encode(Ram, OpenSize, Record + Length);
    Record[Length++] = '\n';
    for (i = 0; i < MetaCount; i++) {
        Length += snprintf(Record + Length, (size_t)(RECORD_MAX - Length), "meta %s ", Meta[i].Name);
        Length += Base64Encode(MetaBytes + Meta[i].Offset, Meta[i].Length, Record + Length);
        Record[Length++] = '\n';
    }
    Record[Length] = '\0';

    StorageName(OpenId, Name);
    return rc__PlatformSaveWrite(Name, Record, Length);
}

bool rc_SaveExists(const char *Uuid)
{
    char Id[ID_CHARS + 1];

    return ReadId(Uuid, Id) && ReadRecord(Id) >= 0;
}

int rc_SaveMetaGet(const char *Uuid, const char *Name, void *Out, int Size)
{
    const char *Line, *Rest, *Value;
    char Id[ID_CHARS + 1], Found[RC_SAVE_NAME_MAX + 1];
    int Length, Chars, RestChars, ValueChars, At = 0, n;

    if (!ReadId(Uuid, Id) || !NameOk(Name)) return -1;
    Length = ReadRecord(Id);
    if (Length < 0 || Length >= RECORD_MAX) return -1;
    if (!NextLine(Length, &At, &Line, &Chars) || Chars != 8 || memcmp(Line, "RCSAVE 1", 8) != 0)
        return -1;

    while (NextLine(Length, &At, &Line, &Chars)) {
        if (!Field(Line, Chars, "meta", &Rest, &RestChars)) continue;
        if (!MetaField(Rest, RestChars, Found, &Value, &ValueChars) || strcmp(Found, Name) != 0) continue;
        n = Base64Decode(Value, ValueChars, Scratch, RC_SAVE_META_BYTES);
        if (n < 0 || n > RC_SAVE_META_BYTES) return -1;
        if (Out && Size > 0) memcpy(Out, Scratch, (size_t)(Size < n ? Size : n));
        return n;
    }
    return -1;
}
