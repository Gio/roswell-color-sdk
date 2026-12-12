/* rctest.c - the test framework's main(), its frame function, the checks and
 * the helpers. See rctest.h.
 *
 * main() does what the BIOS's main() does at power-on and nothing more: it
 * starts the console as the cartridge header says and takes the frames. There
 * is no boot sequence, no opened save and no rc_GameStart(); the suites make
 * those firmware calls themselves where they test them. */

#include <stdlib.h>

#include <emscripten/emscripten.h>

#include "rctest.h"

#define PASS_COLOR  RC_RGB(0, 24, 0)
#define FAIL_COLOR  RC_RGB(28, 0, 0)

/* Every suite, in the order they run. The DMG suite comes first: it checks the
 * colors a DMG game shows before anything has pushed a ramp, and a reset keeps
 * the ramps the others push. */
static const struct {
    const char *Name;
    rct_SuiteFn Run;
} SUITES[] = {
    { "dmg",     test_Dmg },
    { "core",    test_Core },
    { "rng",     test_Rng },
    { "tiles",   test_Tiles },
    { "map",     test_Map },
    { "sprites", test_Sprites },
    { "audio",   test_Audio },
    { "music",   test_Music },
    { "input",   test_Input },
    { "save",    test_Save },
    { "debug",   test_Debug },
};
#define SUITE_COUNT ((int)(sizeof SUITES / sizeof SUITES[0]))

static int Suite, Step, Skip, FinishStep;
static int Checks, Failures, SuiteChecks, SuiteFailures;

/* --- Running the suites -------------------------------------------------- */

void rct_NextIn(int Frames)
{
    Skip = Frames > 1 ? Frames - 1 : 0;
}

static void RunSuite(void)
{
    if (Skip > 0) {                 /* frames go by while the suite waits */
        Skip--;
        return;
    }
    if (Step == 0) {
        rc_Reset();
        rc_DebugOverlay(false);
        SuiteChecks = 0;
        SuiteFailures = 0;
        printf("\n== %s\n", SUITES[Suite].Name);
    }
    if (SUITES[Suite].Run(Step)) {
        Step++;
        return;
    }
    printf("%s: %d checks, %d failed\n", SUITES[Suite].Name, SuiteChecks, SuiteFailures);
    Suite++;
    Step = 0;
}

/* The report, then the result on screen for a frame, then the exit code, which
 * is what a headless run reads. */
static void Finish(void)
{
    rc_Color Result[RC_BG_PALETTE_COLORS];
    int i;

    if (FinishStep == 0) {
        rc_Reset();
        rc_DebugOverlay(false);
        for (i = 0; i < RC_BG_PALETTE_COLORS; i++) Result[i] = Failures ? FAIL_COLOR : PASS_COLOR;
        rct_BgColors(Result);
        printf("\n%s: %d checks in %d suites, %d failed\n",
               Failures ? "FAILED" : "PASSED", Checks, SUITE_COUNT, Failures);
        FinishStep = 1;
        return;
    }
    fflush(stdout);
    exit(Failures ? 1 : 0);
}

void rct_Frame(void *User)
{
    (void)User;
    if (Suite < SUITE_COUNT) RunSuite();
    else Finish();
}

int main(void)
{
#ifdef RC_DMG
    printf("Roswell Color SDK tests: DMG build (rp_bios.h)\n");
    bios__DmgInit(BIOS_GAME_TITLE);
#else
    printf("Roswell Color SDK tests: color build (rpc_bios.h)\n");
    bios__Init(BIOS_GAME_TITLE);
#endif
    rc_Run(rct_Frame, NULL);
    return 0;
}

/* --- Checks -------------------------------------------------------------- */

void rct_Group(const char *Name)
{
    printf("-- %s\n", Name);
}

static bool Count(bool Ok)
{
    Checks++;
    SuiteChecks++;
    if (!Ok) {
        Failures++;
        SuiteFailures++;
    }
    return Ok;
}

void rct_Check(bool Ok, const char *File, int Line, const char *Text)
{
    if (!Count(Ok)) printf("   FAIL %s:%d: %s\n", File, Line, Text);
}

void rct_CheckEq(long long Got, long long Want, const char *File, int Line, const char *Text)
{
    if (!Count(Got == Want)) printf("   FAIL %s:%d: %s: got %lld, want %lld\n", File, Line, Text, Got, Want);
}

void rct_CheckColor(rc_Color Got, rc_Color Want, const char *File, int Line, const char *Text)
{
    if (!Count(Got == Want))
        printf("   FAIL %s:%d: %s: got RGB(%d,%d,%d), want RGB(%d,%d,%d)\n", File, Line, Text,
               RC_COLOR_R(Got), RC_COLOR_G(Got), RC_COLOR_B(Got),
               RC_COLOR_R(Want), RC_COLOR_G(Want), RC_COLOR_B(Want));
}

/* --- Helpers ------------------------------------------------------------- */

void rct_SolidTile(uint8_t Out[RC_TILE_BYTES], int Value)
{
    int Row;

    for (Row = 0; Row < RC_TILE_PIXELS; Row++) {
        Out[Row * 2]     = (Value & 1) ? 0xFF : 0x00;     /* low bits */
        Out[Row * 2 + 1] = (Value & 2) ? 0xFF : 0x00;     /* high bits */
    }
}

void rct_DotTile(uint8_t Out[RC_TILE_BYTES], int x, int y, int Value)
{
    uint8_t Bit = (uint8_t)(0x80 >> x);         /* bit 7 is the leftmost pixel */

    memset(Out, 0, RC_TILE_BYTES);
    if (Value & 1) Out[y * 2] = Bit;
    if (Value & 2) Out[y * 2 + 1] = Bit;
}

rc_MapEntry rct_Cell(int Tile, int Attr)
{
    rc_MapEntry e;

    e.Tile = (uint8_t)Tile;
    e.Attr = (uint8_t)Attr;
    return e;
}

void rct_BgColors(const rc_Color Colors[RC_BG_PALETTE_COLORS])
{
#ifdef RC_DMG
    bios__DmgBgColors(Colors);
#else
    rc_BgPalette(0, Colors);
#endif
}

void rct_SpriteColors(int Palette, const rc_Color Colors[RC_SPRITE_PALETTE_COLORS])
{
#ifdef RC_DMG
    /* The power-on selectors give pixel values 1..3 shades 1..3. */
    rc_Color Ramp[RC_DMG_SHADES];

    Ramp[0] = 0;
    Ramp[1] = Colors[0];
    Ramp[2] = Colors[1];
    Ramp[3] = Colors[2];
    bios__DmgSpriteColors(Palette, Ramp);
#else
    rc_SpritePalette(Palette, Colors);
#endif
}

int rct_Peak(int Side)
{
    const int16_t *Audio = rc_DebugAudio();
    int i, Best = 0;

    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) {
        int v = Audio[i * 2 + Side];
        if (v < 0) v = -v;
        if (v > Best) Best = v;
    }
    return Best;
}

int rct_Mean(int Side)
{
    const int16_t *Audio = rc_DebugAudio();
    long Sum = 0;
    int i;

    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) Sum += Audio[i * 2 + Side];
    return (int)(Sum / RC_AUDIO_FRAME_SAMPLES);
}

/* --- Storage, from outside the console ----------------------------------- */

EM_JS(void, rct_JsRemove, (const char *Name), {
    var key = "", i;
    for (i = Name; HEAPU8[i]; i++) key += String.fromCharCode(HEAPU8[i]);
    try { window.localStorage.removeItem(key); } catch (err) { }
})

EM_JS(void, rct_JsWrite, (const char *Name, const char *Text), {
    var key = "", text = "", i;
    for (i = Name; HEAPU8[i]; i++) key += String.fromCharCode(HEAPU8[i]);
    for (i = Text; HEAPU8[i]; i++) text += String.fromCharCode(HEAPU8[i]);
    try { window.localStorage.setItem(key, text); } catch (err) { }
})

EM_JS(int, rct_JsRead, (const char *Name, char *Out, int Size), {
    var key = "", text, i, n;
    for (i = Name; HEAPU8[i]; i++) key += String.fromCharCode(HEAPU8[i]);
    try { text = window.localStorage.getItem(key); } catch (err) { return -1; }
    if (text === null) return -1;
    n = Math.min(text.length, Size - 1);
    for (i = 0; i < n; i++) HEAPU8[Out + i] = text.charCodeAt(i) & 255;
    HEAPU8[Out + n] = 0;
    return text.length;
})

/* Storage that refuses every write, as a full or disabled one does. */
EM_JS(void, rct_JsRefuse, (int Refuse), {
    var proto = window.Storage.prototype;
    if (!Module.rctSetItem) Module.rctSetItem = proto.setItem;
    proto.setItem = Refuse ? function() { throw new Error("storage refused by the test"); }
                           : Module.rctSetItem;
})

/* The name a save is stored under: rc.save. and the UUID in lowercase. */
static void StorageName(const char *Uuid, char Out[64])
{
    int i;

    strcpy(Out, "rc.save.");
    for (i = 0; Uuid[i] && i < 48; i++) {
        char c = Uuid[i];
        Out[8 + i] = (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
    }
    Out[8 + i] = '\0';
}

void rct_StorageRemove(const char *Uuid)
{
    char Name[64];

    StorageName(Uuid, Name);
    rct_JsRemove(Name);
}

void rct_StorageWrite(const char *Uuid, const char *Text)
{
    char Name[64];

    StorageName(Uuid, Name);
    rct_JsWrite(Name, Text);
}

int rct_StorageRead(const char *Uuid, char *Out, int Size)
{
    char Name[64];

    StorageName(Uuid, Name);
    return rct_JsRead(Name, Out, Size);
}

void rct_StorageRefuse(bool Refuse)
{
    rct_JsRefuse(Refuse ? 1 : 0);
}
