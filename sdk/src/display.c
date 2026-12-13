/* display.c - palettes, tile banks, maps, sprites and the compositor. */

#include <string.h>

#include "internal.h"

#define GROUP_BG      0
#define GROUP_SPRITE  1

typedef struct { int First, Size; } TileBank;
typedef struct { int Bank, First; } BindSlot;
typedef struct { int16_t x, y; uint8_t Tile, Attr; bool Visible; } SpriteEntry;

static uint8_t      TilePool[RC_MAX_TILES][RC_TILE_BYTES];
static bool         Loaded[RC_MAX_TILES];
static TileBank     Banks[RC_MAX_BANKS];
static int          BankCount;
static BindSlot     Slots[2][RC_BIND_SLOTS];

static rc_Color     BgPal[RC_BG_PALETTES][RC_BG_PALETTE_COLORS];
static rc_Color     SprPal[RC_SPRITE_PALETTES][RC_SPRITE_PALETTE_COLORS];

static rc_MapEntry  Maps[2][RC_MAP_SIZE][RC_MAP_SIZE];
static int          ScrollX, ScrollY;
static int          WinX, WinY;
static bool         WinShow;

static SpriteEntry  Sprites[RC_MAX_SPRITES];
static int          SpriteHeight;

static rc_Color     Frame[RC_SCREEN_HEIGHT][RC_SCREEN_WIDTH];
static uint8_t      Rgba[RC_SCREEN_HEIGHT * RC_SCREEN_WIDTH * 4];

/* Statistics about the last composed frame. */
static uint8_t      LineCount[RC_SCREEN_HEIGHT];
static uint8_t      LineOrder[RC_SCREEN_HEIGHT][RC_MAX_SPRITES];
static uint8_t      DroppedLines[RC_MAX_SPRITES];
static uint64_t     ColorsShown;

static int Clamp16(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }

/* A DMG game reaches half the machine. See USAGE.md section 14. */
static int MaxTiles(void)     { return rc_Dmg() ? RC_DMG_MAX_TILES : RC_MAX_TILES; }
static int MaxBanks(void)     { return rc_Dmg() ? RC_DMG_MAX_BANKS : RC_MAX_BANKS; }
static int BindSlots(void)    { return rc_Dmg() ? RC_DMG_BIND_SLOTS : RC_BIND_SLOTS; }

void rc__DisplayLimits(rc__Limits *Out)
{
    if (!Out) return;
    Out->Tiles           = MaxTiles();
    Out->Banks           = MaxBanks();
    Out->BindSlots       = BindSlots();
    Out->BgTiles         = rc_Dmg() ? RC_DMG_MAX_BG_TILES : RC_MAX_BG_TILES;
    Out->SpriteTiles     = rc_Dmg() ? RC_DMG_MAX_SPRITE_TILES : RC_MAX_SPRITE_TILES;
    Out->BgPalettes      = rc_Dmg() ? RC_DMG_BG_PALETTES : RC_BG_PALETTES;
    Out->SpritePalettes  = rc_Dmg() ? RC_DMG_SPRITE_PALETTES : RC_SPRITE_PALETTES;
    Out->ScreenColors    = rc_Dmg() ? RC_DMG_MAX_SCREEN_COLORS : RC_MAX_SCREEN_COLORS;
}

/* A DMG cell is the tile index alone: the attribute byte is in the VRAM bank a
 * DMG game cannot see, so it is dropped as the cell is written. */
static rc_MapEntry MaskEntry(rc_MapEntry e)
{
    if (rc_Dmg()) e.Attr = 0;
    return e;
}

/* A DMG sprite keeps its flips, RC_SPRITE_BEHIND and one palette bit. */
static uint8_t MaskAttr(uint8_t Attr)
{
    return rc_Dmg() ? (uint8_t)(Attr & ~(uint8_t)(RC_SPRITE_SLOT1 | 0x06)) : Attr;
}

void rc__DisplayReset(void)
{
    int g, s;
    memset(TilePool, 0, sizeof TilePool);
    memset(Loaded, 0, sizeof Loaded);
    memset(Banks, 0, sizeof Banks);
    BankCount = 0;
    for (g = 0; g < 2; g++)
        for (s = 0; s < RC_BIND_SLOTS; s++) { Slots[g][s].Bank = RC_NO_BANK; Slots[g][s].First = 0; }
    memset(BgPal, 0, sizeof BgPal);
    memset(SprPal, 0, sizeof SprPal);
    memset(Maps, 0, sizeof Maps);
    ScrollX = ScrollY = 0;
    WinX = WinY = 0;
    WinShow = false;
    memset(Sprites, 0, sizeof Sprites);
    SpriteHeight = 8;
    memset(LineCount, 0, sizeof LineCount);
    memset(LineOrder, 0, sizeof LineOrder);
    memset(DroppedLines, 0, sizeof DroppedLines);
    ColorsShown = 0;
    rc__DmgApply();             /* DMG mode: the shades reach the palettes */
    rc__DisplayCompose();       /* start from the power-on picture */
    ColorsShown = 0;
}

/* --- Palettes ------------------------------------------------------------ */

void rc__DisplayBgColors(int Palette, const rc_Color *Colors)
{
    int i;
    if (Palette < 0 || Palette >= RC_BG_PALETTES || !Colors) return;
    for (i = 0; i < RC_BG_PALETTE_COLORS; i++) BgPal[Palette][i] = Colors[i] & 0x7FFF;
}

void rc__DisplaySpriteColors(int Palette, const rc_Color *Colors)
{
    int i;
    if (Palette < 0 || Palette >= RC_SPRITE_PALETTES || !Colors) return;
    for (i = 0; i < RC_SPRITE_PALETTE_COLORS; i++) SprPal[Palette][i] = Colors[i] & 0x7FFF;
}

/* A DMG game names no colors: it sets shades and the scheme supplies the rest. */
void rc_BgPalette(int Palette, const rc_Color Colors[RC_BG_PALETTE_COLORS])
{
    if (rc_Dmg()) return;
    rc__DisplayBgColors(Palette, Colors);
}

void rc_SpritePalette(int Palette, const rc_Color Colors[RC_SPRITE_PALETTE_COLORS])
{
    if (rc_Dmg()) return;
    rc__DisplaySpriteColors(Palette, Colors);
}

void rc_PaletteLoad(const rc_PaletteData *Data)
{
    int i, n;
    if (rc_Dmg() || !Data) return;
    if (Data->Bg) {
        n = Data->BgCount > RC_BG_PALETTES ? RC_BG_PALETTES : Data->BgCount;
        for (i = 0; i < n; i++) rc_BgPalette(i, Data->Bg + i * RC_BG_PALETTE_COLORS);
    }
    if (Data->Sprite) {
        n = Data->SpriteCount > RC_SPRITE_PALETTES ? RC_SPRITE_PALETTES : Data->SpriteCount;
        for (i = 0; i < n; i++) rc_SpritePalette(i, Data->Sprite + i * RC_SPRITE_PALETTE_COLORS);
    }
}

/* --- Tile banks ---------------------------------------------------------- */

int rc_BanksSetup(const int *Sizes, int Count)
{
    int i, g, s, Used = 0;

    memset(TilePool, 0, sizeof TilePool);
    memset(Loaded, 0, sizeof Loaded);
    memset(Banks, 0, sizeof Banks);
    BankCount = 0;
    for (g = 0; g < 2; g++)
        for (s = 0; s < RC_BIND_SLOTS; s++) { Slots[g][s].Bank = RC_NO_BANK; Slots[g][s].First = 0; }

    if (!Sizes || Count <= 0) return 0;
    if (Count > MaxBanks()) Count = MaxBanks();

    for (i = 0; i < Count; i++) {
        int Size = Sizes[i] < 0 ? 0 : Sizes[i];
        if (Size > MaxTiles() - Used) Size = MaxTiles() - Used;
        Banks[i].First = Used;
        Banks[i].Size = Size;
        Used += Size;
    }
    BankCount = Count;
    return Count;
}

int rc_BankCount(void) { return BankCount; }

int rc_BankSize(int Bank)
{
    return (Bank < 0 || Bank >= BankCount) ? 0 : Banks[Bank].Size;
}

void rc_BankLoad(int Bank, int First, const uint8_t *Tiles, int Count)
{
    int i, Size = rc_BankSize(Bank);
    if (!Tiles || Count <= 0 || First < 0 || First >= Size) return;
    if (Count > Size - First) Count = Size - First;
    for (i = 0; i < Count; i++) {
        int t = Banks[Bank].First + First + i;
        memcpy(TilePool[t], Tiles + i * RC_TILE_BYTES, RC_TILE_BYTES);
        Loaded[t] = true;
    }
}

void rc_BankClear(int Bank)
{
    int Size = rc_BankSize(Bank);
    if (Size == 0) return;
    memset(TilePool[Banks[Bank].First], 0, (size_t)Size * RC_TILE_BYTES);
    memset(&Loaded[Banks[Bank].First], 0, (size_t)Size * sizeof Loaded[0]);
}

static void Bind(int Group, int Slot, int Bank, int First)
{
    if (Slot < 0 || Slot >= BindSlots()) return;
    if (First < 0 || First >= rc_BankSize(Bank)) {
        Slots[Group][Slot].Bank = RC_NO_BANK;
        Slots[Group][Slot].First = 0;
        return;
    }
    Slots[Group][Slot].Bank = Bank;
    Slots[Group][Slot].First = First;
}

void rc_BgBind(int Slot, int Bank, int First)      { Bind(GROUP_BG, Slot, Bank, First); }
void rc_SpriteBind(int Slot, int Bank, int First)  { Bind(GROUP_SPRITE, Slot, Bank, First); }

static const uint8_t *TileAt(int Group, int Slot, int Index)
{
    const BindSlot *s = &Slots[Group][Slot];
    int Offset;
    if (s->Bank == RC_NO_BANK) return NULL;
    Offset = s->First + Index;
    if (Offset >= Banks[s->Bank].Size) return NULL;
    return TilePool[Banks[s->Bank].First + Offset];
}

/* --- Maps ---------------------------------------------------------------- */

static bool LayerOk(int Layer) { return Layer == RC_LAYER_BG || Layer == RC_LAYER_WINDOW; }
static bool CellOk(int x, int y) { return x >= 0 && x < RC_MAP_SIZE && y >= 0 && y < RC_MAP_SIZE; }

void rc_MapSet(int Layer, int x, int y, rc_MapEntry Entry)
{
    if (LayerOk(Layer) && CellOk(x, y)) Maps[Layer][y][x] = MaskEntry(Entry);
}

rc_MapEntry rc_MapGet(int Layer, int x, int y)
{
    rc_MapEntry Zero = { 0, 0 };
    return (LayerOk(Layer) && CellOk(x, y)) ? Maps[Layer][y][x] : Zero;
}

void rc_MapFill(int Layer, rc_MapEntry Entry)
{
    int x, y;
    if (!LayerOk(Layer)) return;
    Entry = MaskEntry(Entry);
    for (y = 0; y < RC_MAP_SIZE; y++)
        for (x = 0; x < RC_MAP_SIZE; x++) Maps[Layer][y][x] = Entry;
}

void rc_MapLoad(int Layer, int x, int y, const rc_MapData *Map)
{
    int r, c;
    if (!LayerOk(Layer) || !Map || !Map->Entries) return;
    for (r = 0; r < Map->Height; r++)
        for (c = 0; c < Map->Width; c++)
            rc_MapSet(Layer, x + c, y + r, Map->Entries[r * Map->Width + c]);
}

void rc_BgScroll(int x, int y)
{
    ScrollX = x & 255;
    ScrollY = y & 255;
}

void rc_WindowPosition(int x, int y)
{
    WinX = x < -7 ? -7 : x;
    WinY = y;
}

void rc_WindowShow(bool Show) { WinShow = Show; }

/* --- Sprites ------------------------------------------------------------- */

static bool SpriteOk(int i) { return i >= 0 && i < RC_MAX_SPRITES; }

void rc_SpriteSize(int Size)
{
    if (Size == RC_SPRITE_8X8) SpriteHeight = 8;
    else if (Size == RC_SPRITE_8X16) SpriteHeight = 16;
}

void rc_SpriteSet(int Sprite, int x, int y, uint8_t Tile, uint8_t Attr)
{
    if (!SpriteOk(Sprite)) return;
    Sprites[Sprite].x = (int16_t)Clamp16(x);
    Sprites[Sprite].y = (int16_t)Clamp16(y);
    Sprites[Sprite].Tile = Tile;
    Sprites[Sprite].Attr = MaskAttr(Attr);
    Sprites[Sprite].Visible = true;
}

void rc_SpriteMove(int Sprite, int x, int y)
{
    if (!SpriteOk(Sprite)) return;
    Sprites[Sprite].x = (int16_t)Clamp16(x);
    Sprites[Sprite].y = (int16_t)Clamp16(y);
}

void rc_SpriteTile(int Sprite, uint8_t Tile)  { if (SpriteOk(Sprite)) Sprites[Sprite].Tile = Tile; }
void rc_SpriteAttr(int Sprite, uint8_t Attr)  { if (SpriteOk(Sprite)) Sprites[Sprite].Attr = MaskAttr(Attr); }
void rc_SpriteShow(int Sprite, bool Show)     { if (SpriteOk(Sprite)) Sprites[Sprite].Visible = Show; }

void rc_SpritesHideAll(void)
{
    int i;
    for (i = 0; i < RC_MAX_SPRITES; i++) Sprites[i].Visible = false;
}

/* --- Compositor ---------------------------------------------------------- */

static int TilePixel(const uint8_t *Tile, int x, int y)
{
    int Bit = 7 - x;
    if (!Tile) return 0;
    return ((Tile[y * 2] >> Bit) & 1) | (((Tile[y * 2 + 1] >> Bit) & 1) << 1);
}

/* Reads a background/window pixel at map pixel (mx, my). */
static int MapPixel(int Layer, int Mx, int My, uint8_t *Attr)
{
    rc_MapEntry e = Maps[Layer][(My >> 3) & 31][(Mx >> 3) & 31];
    int Px = Mx & 7, Py = My & 7;
    if (e.Attr & RC_FLIP_X) Px = 7 - Px;
    if (e.Attr & RC_FLIP_Y) Py = 7 - Py;
    *Attr = e.Attr;
    return TilePixel(TileAt(GROUP_BG, (e.Attr & RC_MAP_SLOT1) ? 1 : 0, e.Tile), Px, Py);
}

static int SpritePixel(const SpriteEntry *s, int Sx, int Row)
{
    int Tile = s->Tile, Slot = (s->Attr & RC_SPRITE_SLOT1) ? 1 : 0;
    if (s->Attr & RC_FLIP_X) Sx = 7 - Sx;
    if (s->Attr & RC_FLIP_Y) Row = SpriteHeight - 1 - Row;
    if (SpriteHeight == 16) {
        Tile = (Tile & 0xFE) | (Row >= 8 ? 1 : 0);
        Row &= 7;
    }
    return TilePixel(TileAt(GROUP_SPRITE, Slot, Tile), Sx, Row);
}

static void ComposeLine(int Line)
{
    uint8_t BgValue[RC_SCREEN_WIDTH], BgAttr[RC_SCREEN_WIDTH];
    uint8_t SprValue[RC_SCREEN_WIDTH], SprIndex[RC_SCREEN_WIDTH];
    int x, i, Covering = 0, Drawn;

    for (x = 0; x < RC_SCREEN_WIDTH; x++) {
        if (WinShow && Line >= WinY && x >= WinX)
            BgValue[x] = (uint8_t)MapPixel(RC_LAYER_WINDOW, x - WinX, Line - WinY, &BgAttr[x]);
        else
            BgValue[x] = (uint8_t)MapPixel(RC_LAYER_BG, x + ScrollX, Line + ScrollY, &BgAttr[x]);
    }

    /* Check the table in order. Only Y matters, so off-screen X still counts. */
    for (i = 0; i < RC_MAX_SPRITES; i++) {
        const SpriteEntry *s = &Sprites[i];
        if (s->Visible && Line >= s->y && Line < s->y + SpriteHeight) {
            LineOrder[Line][Covering++] = (uint8_t)i;
            if (Covering > RC_MAX_SPRITES_PER_LINE) DroppedLines[i]++;
        }
    }
    LineCount[Line] = (uint8_t)Covering;
    Drawn = Covering > RC_MAX_SPRITES_PER_LINE ? RC_MAX_SPRITES_PER_LINE : Covering;

    /* Draw last to first, so the earliest sprite's opaque pixels win. */
    memset(SprValue, 0, sizeof SprValue);
    memset(SprIndex, 0, sizeof SprIndex);
    for (i = Drawn - 1; i >= 0; i--) {
        int Id = LineOrder[Line][i], Px;
        const SpriteEntry *s = &Sprites[Id];
        for (Px = 0; Px < RC_TILE_PIXELS; Px++) {
            int Sx = s->x + Px, v;
            if (Sx < 0 || Sx >= RC_SCREEN_WIDTH) continue;
            v = SpritePixel(s, Px, Line - s->y);
            if (v) { SprValue[Sx] = (uint8_t)v; SprIndex[Sx] = (uint8_t)Id; }
        }
    }

    for (x = 0; x < RC_SCREEN_WIDTH; x++) {
        bool ShowSprite = SprValue[x] != 0;
        if (ShowSprite && BgValue[x] != 0 &&
            ((BgAttr[x] & RC_MAP_PRIORITY) || (Sprites[SprIndex[x]].Attr & RC_SPRITE_BEHIND)))
            ShowSprite = false;

        if (ShowSprite) {
            int Pal = Sprites[SprIndex[x]].Attr & 7, c = SprValue[x] - 1;
            Frame[Line][x] = SprPal[Pal][c];
            ColorsShown |= (uint64_t)1 << (RC_BG_PALETTES * RC_BG_PALETTE_COLORS + Pal * RC_SPRITE_PALETTE_COLORS + c);
        } else {
            int Pal = BgAttr[x] & 7;
            Frame[Line][x] = BgPal[Pal][BgValue[x]];
            ColorsShown |= (uint64_t)1 << (Pal * RC_BG_PALETTE_COLORS + BgValue[x]);
        }
    }
}

void rc__DisplayCompose(void)
{
    int x, y;
    uint8_t *p = Rgba;

    memset(DroppedLines, 0, sizeof DroppedLines);
    ColorsShown = 0;

    for (y = 0; y < RC_SCREEN_HEIGHT; y++) {
        ComposeLine(y);
        for (x = 0; x < RC_SCREEN_WIDTH; x++) {
            rc_Color c = Frame[y][x];
            int r = RC_COLOR_R(c), g = RC_COLOR_G(c), b = RC_COLOR_B(c);
            *p++ = (uint8_t)((r << 3) | (r >> 2));
            *p++ = (uint8_t)((g << 3) | (g >> 2));
            *p++ = (uint8_t)((b << 3) | (b >> 2));
            *p++ = 255;
        }
    }
}

const uint8_t *rc__DisplayRgba(void) { return Rgba; }

/* --- Debug --------------------------------------------------------------- */

static int CountReachable(int Group)
{
    static bool Seen[RC_MAX_TILES];
    int s, t, n = 0;
    memset(Seen, 0, sizeof Seen);
    for (s = 0; s < BindSlots(); s++) {
        const BindSlot *b = &Slots[Group][s];
        if (b->Bank == RC_NO_BANK) continue;
        for (t = 0; t < RC_SLOT_TILES && b->First + t < Banks[b->Bank].Size; t++) {
            int Id = Banks[b->Bank].First + b->First + t;
            if (!Seen[Id]) { Seen[Id] = true; n++; }
        }
    }
    return n;
}

void rc__DbgUsage(rc_Usage *Out)
{
    int i, Best = 0;
    uint64_t Bits;
    if (!Out) return;
    memset(Out, 0, sizeof *Out);

    Out->Banks = BankCount;
    for (i = 0; i < BankCount; i++) Out->TilesReserved += Banks[i].Size;
    for (i = 0; i < RC_MAX_TILES; i++) if (Loaded[i]) Out->TilesLoaded++;
    Out->BgTilesBound = CountReachable(GROUP_BG);
    Out->SpriteTilesBound = CountReachable(GROUP_SPRITE);

    for (i = 0; i < RC_MAX_SPRITES; i++) {
        if (Sprites[i].Visible) Out->SpritesVisible++;
        if (DroppedLines[i]) Out->SpritesDropped++;
    }

    Out->BusiestLine = -1;
    for (i = 0; i < RC_SCREEN_HEIGHT; i++)
        if (LineCount[i] > Best) { Best = LineCount[i]; Out->BusiestLine = i; }
    Out->BusiestLineSprites = Best;

    for (Bits = ColorsShown; Bits; Bits &= Bits - 1) Out->PaletteColorsShown++;
    Out->Warnings = rc__WarningCount();
}

void rc__DbgLine(int Line, rc_LineInfo *Out)
{
    int i;
    if (!Out) return;
    memset(Out, 0, sizeof *Out);
    if (Line < 0 || Line >= RC_SCREEN_HEIGHT) return;
    Out->Covering = LineCount[Line];
    for (i = 0; i < Out->Covering; i++) {
        if (i < RC_MAX_SPRITES_PER_LINE) Out->Drawn[Out->DrawnCount++] = LineOrder[Line][i];
        else Out->Dropped[Out->DroppedCount++] = LineOrder[Line][i];
    }
}

int rc__DbgDropped(int Out[RC_MAX_SPRITES])
{
    int i, n = 0;
    for (i = 0; i < RC_MAX_SPRITES; i++)
        if (DroppedLines[i]) { if (Out) Out[n] = i; n++; }
    return n;
}

int rc__DbgSpriteDroppedLines(int Sprite)
{
    return SpriteOk(Sprite) ? DroppedLines[Sprite] : 0;
}

rc_Color rc__DbgPixel(int x, int y)
{
    if (x < 0 || x >= RC_SCREEN_WIDTH || y < 0 || y >= RC_SCREEN_HEIGHT) return 0;
    return Frame[y][x];
}
