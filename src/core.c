/* core.c - console lifecycle, the frame, and debug reporting. */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

#define WARN_SITES 256

static bool        Windowed, Headless;
static rc_FrameFn  FrameFn;
static void       *FrameUser;
static bool        InFrame;
static uint32_t    Frames;
static int16_t     Audio[RC_AUDIO_FRAME_SAMPLES * 2];

static bool        Debug, Overlay;
static uint32_t    Warnings;
static struct { const char *File; int Line; uint32_t Hash; } Sites[WARN_SITES];
static int         SiteCount;
static bool        SitesFull;
static uint64_t    LastDropped;

void rc_Reset(void)
{
    rc__DmgReset();             /* before the display, which applies the shades */
    rc__DisplayReset();
    rc__AudioReset();
    rc__InputReset();
    rc__RngReset();
    memset(Audio, 0, sizeof Audio);
    Frames = 0;
    Debug = false;
    Overlay = false;
    Warnings = 0;
    SiteCount = 0;
    SitesFull = false;
    LastDropped = 0;
}

void rc_Init(const char *Title)
{
    if (!Windowed && !Headless) {
        rc__PlatformInit(Title ? Title : "Roswell Color");
        Windowed = true;
    }
    rc_Reset();
}

void rc_InitHeadless(void)
{
    if (!Windowed) Headless = true;
    rc_Reset();
}

/* The same two, for a game built with RC_DMG. The mode is set first so that the
 * reset inside starts the console with the scheme's shades, not black. */
void rc_DmgInit(const char *Title)
{
    rc__DmgModeSet();
    rc_Init(Title);
}

void rc_DmgInitHeadless(void)
{
    rc__DmgModeSet();
    rc_InitHeadless();
}

void rc__FrameBegin(void)
{
    rc__InputUpdate((Windowed && !Headless) ? rc__PlatformPoll() : 0);
}

static void ReportDropped(void)
{
    int List[RC_MAX_SPRITES], n, i;
    uint64_t Now = 0;

    n = rc__DbgDropped(List);
    for (i = 0; i < n; i++) Now |= (uint64_t)1 << List[i];
    if (Now == LastDropped) return;
    LastDropped = Now;

    if (n == 0) {
        printf("[rc] frame %u: no sprites dropped\n", (unsigned)Frames);
        return;
    }
    printf("[rc] frame %u: %d sprite(s) dropped by the 10-per-line limit:", (unsigned)Frames, n);
    for (i = 0; i < n; i++)
        printf(" %d (%d lines)", List[i], rc__DbgSpriteDroppedLines(List[i]));
    printf("\n");
}

void rc__FrameEnd(void)
{
    rc__DisplayCompose();
    rc__AudioFrame(Audio);
    if (Windowed) rc__PlatformAudio(Audio);
    Frames++;
    if (Debug) ReportDropped();
}

void rc__RunGameFrame(void)
{
    rc__FrameBegin();
    InFrame = true;
    FrameFn(FrameUser);
    InFrame = false;
    rc__FrameEnd();
}

void rc_Run(rc_FrameFn Frame, void *User)
{
    if (!Frame || !Windowed || InFrame) return;
    FrameFn = Frame;
    FrameUser = User;
    rc__PlatformRun();
}

void rc_Step(void)
{
    if (InFrame) return;
    rc__FrameBegin();
    rc__FrameEnd();
}

uint32_t rc_FrameCount(void) { return Frames; }

bool rc__Windowed(void) { return Windowed; }

/* --- Debug --------------------------------------------------------------- */

void rc__DbgEnable(void)
{
    Debug = true;
    Overlay = Windowed;
}

void rc__DbgOverlay(bool Show) { Overlay = Show && Windowed; }

const int16_t *rc__DbgAudio(void) { return Audio; }

void rc__DbgWarn(const char *File, int Line, const char *Fmt, ...)
{
    char Text[160];
    va_list Args;
    uint32_t Hash = 2166136261u;
    const char *p;
    int i;

    Warnings++;

    va_start(Args, Fmt);
    vsnprintf(Text, sizeof Text, Fmt, Args);
    va_end(Args);
    for (p = Text; *p; p++) Hash = (Hash ^ (uint8_t)*p) * 16777619u;

    for (i = 0; i < SiteCount; i++)
        if (Sites[i].Line == Line && Sites[i].Hash == Hash && strcmp(Sites[i].File, File) == 0) return;

    if (SiteCount == WARN_SITES) {
        if (!SitesFull) printf("[rc] too many different warnings; the rest are only counted\n");
        SitesFull = true;
        return;
    }
    Sites[SiteCount].File = File;
    Sites[SiteCount].Line = Line;
    Sites[SiteCount].Hash = Hash;
    SiteCount++;

    printf("[rc] %s:%d: %s\n", File, Line, Text);
}

static const char *const CHANNEL_NAMES[RC_AUDIO_CHANNELS] = { "CH1 pulse+", "CH2 pulse ", "CH3 wave  ", "CH4 noise " };
static const char *const PAN_NAMES[4] = { "off", "L", "R", "LR" };

static int InputText(char *Out, int Size, uint8_t Held)
{
    return snprintf(Out, (size_t)Size, "%c%c%c%c %c%c%c %s",
                    Held & RC_BTN_UP ? 'U' : '-', Held & RC_BTN_DOWN ? 'D' : '-',
                    Held & RC_BTN_LEFT ? 'L' : '-', Held & RC_BTN_RIGHT ? 'R' : '-',
                    Held & RC_BTN_A ? 'A' : '-', Held & RC_BTN_B ? 'B' : '-',
                    Held & RC_BTN_C ? 'C' : '-',
                    Held & RC_BTN_START ? "START" : "-----");
}

/* Writes the report used by both the on-screen panel and rc_DebugPrint. */
static int WriteReport(char *Out, int Size)
{
    rc_Usage u;
    rc_InputInfo In;
    rc__Limits Lim;
    char Buttons[32];
    int Ch, n = 0;

    rc__DbgUsage(&u);
    rc__DbgInput(&In);
    rc__DisplayLimits(&Lim);
    InputText(Buttons, sizeof Buttons, In.Held);

#define ADD(...) do { if (n < Size) n += snprintf(Out + n, (size_t)(Size - n), __VA_ARGS__); } while (0)
    ADD("frame %u%s\n", (unsigned)Frames, rc_Dmg() ? "  DMG" : "");
    ADD("banks    %4d/%d\n", u.Banks, Lim.Banks);
    ADD("tiles    %4d/%d loaded, %d reserved\n", u.TilesLoaded, Lim.Tiles, u.TilesReserved);
    ADD("bg tiles %4d/%d\n", u.BgTilesBound, Lim.BgTiles);
    ADD("spr tiles%4d/%d\n", u.SpriteTilesBound, Lim.SpriteTiles);
    ADD("sprites  %4d/%d\n", u.SpritesVisible, RC_MAX_SPRITES);
    ADD("per line %4d/%d (line %d)\n", u.BusiestLineSprites, RC_MAX_SPRITES_PER_LINE, u.BusiestLine);
    ADD("dropped  %4d\n", u.SpritesDropped);
    ADD("colors   %4d/%d\n", u.PaletteColorsShown, Lim.ScreenColors);
    ADD("warnings %4u\n", (unsigned)u.Warnings);
    for (Ch = 0; Ch < RC_AUDIO_CHANNELS; Ch++) {
        rc_ChannelInfo c;
        rc__DbgChannel(Ch, &c);
        if (c.Active)
            ADD("%s %6.0f Hz v%-2d %s\n", CHANNEL_NAMES[Ch], (double)c.FrequencyHz,
                Ch == RC_CH3 ? c.WaveLevel : c.Volume, PAN_NAMES[c.Pan]);
        else
            ADD("%s --\n", CHANNEL_NAMES[Ch]);
    }
    ADD("input %s\n", Buttons);
#undef ADD
    return n;
}

int rc__DebugPanel(char *Out, int Size)
{
    if (!Overlay) return 0;
    WriteReport(Out, Size);
    return 1;
}

void rc__DbgPrint(void)
{
    char Text[1024];
    int List[RC_MAX_SPRITES], n, i;

    WriteReport(Text, sizeof Text);
    fputs(Text, stdout);
    n = rc__DbgDropped(List);
    if (n) {
        printf("dropped sprites:");
        for (i = 0; i < n; i++) printf(" %d", List[i]);
        printf("\n");
    }
    fflush(stdout);
}

uint32_t rc__WarningCount(void) { return Warnings; }
