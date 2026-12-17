/* bios.c - the firmware: main(), the boot sequence, and the hand-over to
 * rc_GameStart(). Compile it with the game's files.
 */

#include "bios.h"

/* Text too long for the save makes a size of -1, which does not build. */
typedef char TitleFits  [sizeof BIOS_GAME_TITLE   - 1 <= RC_SAVE_TITLE_MAX   ? 1 : -1];
typedef char VersionFits[sizeof BIOS_GAME_VERSION - 1 <= RC_SAVE_VERSION_MAX ? 1 : -1];
typedef char CompanyFits[sizeof BIOS_GAME_COMPANY - 1 <= RC_SAVE_COMPANY_MAX ? 1 : -1];
typedef char YearFits   [sizeof BIOS_GAME_YEAR    - 1 <= RC_SAVE_YEAR_MAX    ? 1 : -1];

/* Schemes to pick from: a DMG game's, if named. */
#if defined(RC_DMG) && defined(BIOS_SCHEMES)
#define SCHEME_COUNT BIOS_SCHEME_COUNT
#else
#define SCHEME_COUNT 0
#endif

/* The boot sequence, in frames. */
#define FADE    30
#define HOLD    90
#define TOTAL   (FADE + HOLD + FADE)

#define LOGO_X   7      /* wordmark, in map cells */
#define LOGO_Y   8
#define SWATCH_X 8      /* shade ramp, in map cells */
#define SWATCH_Y 11
#define LETTERS  6

/* Tiles 0..3: solid shades 0..3. Tiles 4..8: letters, value 3 on 0. */
static const uint8_t TILES[] = {
    /* 0: shade 0 */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    /* 1: shade 1 */
    0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00,
    /* 2: shade 2 */
    0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF,
    /* 3: shade 3 */
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    /* 4: Z */
    0x7E, 0x7E, 0x06, 0x06, 0x0C, 0x0C, 0x18, 0x18, 0x30, 0x30, 0x60, 0x60, 0x7E, 0x7E, 0x00, 0x00,
    /* 5: E */
    0x7E, 0x7E, 0x60, 0x60, 0x60, 0x60, 0x7C, 0x7C, 0x60, 0x60, 0x60, 0x60, 0x7E, 0x7E, 0x00, 0x00,
    /* 6: N */
    0x63, 0x63, 0x73, 0x73, 0x7B, 0x7B, 0x6F, 0x6F, 0x67, 0x67, 0x63, 0x63, 0x63, 0x63, 0x00, 0x00,
    /* 7: T */
    0x7E, 0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x00,
    /* 8: C */
    0x3C, 0x3C, 0x66, 0x66, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x66, 0x66, 0x3C, 0x3C, 0x00, 0x00,
};
#define TILE_COUNT ((int)(sizeof TILES / RC_TILE_BYTES))

static const uint8_t WORD[LETTERS] = { 4, 5, 6, 7, 5, 8 };      /* Z E N T E C */

/* The wordmark's colors, in a color game. */
static const rc_Color COLORS[RC_BG_PALETTE_COLORS] = {
    RC_RGB(31, 31, 31), RC_RGB(12, 20, 26), RC_RGB(4, 9, 15), RC_RGB(0, 0, 0)
};

/* The DMG fade's shade selectors, in four steps. */
static const uint8_t STEPS[4][RC_DMG_SHADES] = {
    { 0, 0, 0, 0 }, { 0, 1, 1, 1 }, { 0, 1, 2, 2 }, { 0, 1, 2, 3 }
};

static int  Now = -1;       /* frame of the sequence, -1 before the first */
static int  Scheme;
static bool Done;           /* handed over */

static rc_Color Mix(rc_Color From, rc_Color To, int Level)
{
    int r = (RC_COLOR_R(From) * (255 - Level) + RC_COLOR_R(To) * Level) / 255;
    int g = (RC_COLOR_G(From) * (255 - Level) + RC_COLOR_G(To) * Level) / 255;
    int b = (RC_COLOR_B(From) * (255 - Level) + RC_COLOR_B(To) * Level) / 255;
    return RC_RGB(r, g, b);
}

/* Level 0 blank, 255 full. */
static void Paint(int Level)
{
    rc_Color c[RC_BG_PALETTE_COLORS];
    int i;

    if (rc_Dmg()) {
        const uint8_t *s = STEPS[Level * 4 / 256];
        rc_DmgBgShades(s[0], s[1], s[2], s[3]);
        return;
    }
    for (i = 0; i < RC_BG_PALETTE_COLORS; i++)
        c[i] = Mix(COLORS[0], COLORS[i], Level);
    rc_BgPalette(0, c);
}

/* Loads the wordmark's tiles and map, and the shade ramp if Picker. */
static void Setup(bool Picker)
{
    const int Bank[1] = { TILE_COUNT };
    rc_MapEntry Cell;
    int i;

    rc_BanksSetup(Bank, 1);
    rc_BankLoad(0, 0, TILES, TILE_COUNT);
    rc_BgBind(0, 0, 0);
    Cell.Tile = 0;
    Cell.Attr = 0;
    rc_MapFill(RC_LAYER_BG, Cell);
    for (i = 0; i < LETTERS; i++) {
        Cell.Tile = WORD[i];
        rc_MapSet(RC_LAYER_BG, LOGO_X + i, LOGO_Y, Cell);
    }
    if (Picker)
        for (i = 0; i < RC_DMG_SHADES; i++) {
            Cell.Tile = (uint8_t)i;     /* tile i is shade i */
            rc_MapSet(RC_LAYER_BG, SWATCH_X + i, SWATCH_Y, Cell);
        }
}

/* Pushes scheme k's colors. */
static void Apply(int k)
{
#if SCHEME_COUNT > 0
    bios__DmgBgColors(BIOS_SCHEMES[k].Bg);
    bios__DmgSpriteColors(0, BIOS_SCHEMES[k].Obp0);
    bios__DmgSpriteColors(1, BIOS_SCHEMES[k].Obp1);
#else
    (void)k;
#endif
}

/* One frame of the boot sequence. False when it is over. */
static bool Step(void)
{
    bool Picking = false;
    int Level;

    if (Now < 0) {
        rc_Reset();     /* keeps the pushed scheme colors */
        Setup(SCHEME_COUNT > 1);
        Now = 0;
        if (SCHEME_COUNT > 0) Apply(Scheme);
    }

    /* A+B+C held: Up/Down cycles the scheme. */
#if SCHEME_COUNT > 1
    Picking = rc_Held(RC_BTN_A) && rc_Held(RC_BTN_B) && rc_Held(RC_BTN_C);
    if (Picking) {
        int d = rc_Pressed(RC_BTN_UP) ? 1 : rc_Pressed(RC_BTN_DOWN) ? -1 : 0;
        if (d) {
            Scheme = (Scheme + d + SCHEME_COUNT) % SCHEME_COUNT;
            Apply(Scheme);
        }
    }
#endif

    if (rc_Pressed(RC_BTN_START))
        Now = TOTAL;
    if (Now >= TOTAL) return false;
    Level = Now < FADE ? Now * 255 / FADE :
            Now < FADE + HOLD ? 255 : (TOTAL - 1 - Now) * 255 / FADE;
    Paint(Level);
    if (!(Picking && Now >= FADE && Now < FADE + HOLD))
        Now++;                              /* the hold pauses while picking */
    return true;
}

/* Resets the console, opens the save, and starts the game. */
static void HandOver(void)
{
    rc_Reset();         /* keeps the pushed scheme colors */
    bios__SaveOpen(BIOS_GAME_UUID, BIOS_GAME_KEY, BIOS_SAVE_SIZE);
    if (bios__SaveStamp(BIOS_GAME_TITLE, BIOS_GAME_VERSION, BIOS_GAME_COMPANY, BIOS_GAME_YEAR))
        rc_SaveCommit();
    rc_GameStart();     /* installs the game's frame function */
}

/* The frame function until the game installs its own. */
static void Boot(void *User)
{
    (void)User;
    if (Done || Step()) return;
    Done = true;
    HandOver();
}

int bios_Scheme(void)
{
    return Scheme;
}

void bios_Again(void)
{
    Now = -1;
    Done = false;
    rc_Run(Boot, NULL);
}

int main(void)
{
#ifdef RC_DMG
    bios__DmgInit(BIOS_GAME_TITLE);
#else
    bios__Init(BIOS_GAME_TITLE);
#endif
    rc_Run(Boot, NULL);
    return 0;
}
