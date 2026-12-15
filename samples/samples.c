/* samples.c - audio samples that run on the Unit, one function each.
 *
 * Up/Down: next/previous sample. Left/Right: section. Z: play. X: stop.
 * A sample's function is called once a frame, f counting from 0, for the number
 * of frames SAMPLES gives it. Build with samples/build.sh.
 */

#include <stdio.h>
#include <string.h>

#include "bios.h"

static const uint8_t TRIANGLE[16] = {
    0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
    0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54, 0x32, 0x10
};
static const uint8_t SAW[16] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF
};
static const uint8_t SQUARE[16] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};
static const uint8_t SINE[16] = {
    0x8A, 0xBC, 0xDE, 0xFF, 0xFF, 0xED, 0xCB, 0xA8,
    0x75, 0x43, 0x21, 0x00, 0x00, 0x12, 0x34, 0x57
};
static const uint8_t ORGAN[16] = {
    0x9C, 0xEF, 0xFE, 0xCB, 0xA9, 0x99, 0x99, 0x98,
    0x76, 0x66, 0x66, 0x65, 0x43, 0x10, 0x01, 0x36
};

static void PulseA4(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1750, .Volume = 12, .Duty = RC_DUTY_50 });
    }
}

static void WaveA3(int f)
{
    if (f == 0) {
        rc_AudioWave(TRIANGLE);
        rc_AudioPlay(RC_CH3, &(rc_Voice){ .Period = 1750, .WaveLevel = RC_WAVE_100 });
    }
}

static void ScaleC4(int f)
{
    static const int P[] = { 1547, 1602, 1650, 1673, 1714, 1750, 1783, 1798 };
    if (f % 18 == 0 && f / 18 < 8)
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = P[f / 18], .Volume = 12, .Duty = RC_DUTY_50 });
}

static void CoarseTop(int f)
{
    static const int P[] = { 2015, 2016, 2017, 2018, 2019, 2020, 2021 };
    if (f % 18 == 0 && f / 18 < 7)
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = P[f / 18], .Volume = 10, .Duty = RC_DUTY_50 });
}

static void Duty12(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1547, .Volume = 12, .Duty = RC_DUTY_12 });
    }
}

static void Duty25(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1547, .Volume = 12, .Duty = RC_DUTY_25 });
    }
}

static void Duty50(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1547, .Volume = 12, .Duty = RC_DUTY_50 });
    }
}

static void Duty75(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1547, .Volume = 12, .Duty = RC_DUTY_75 });
    }
}

static void VolumeSteps(int f)
{
    static const int P[] = { 15, 8, 4, 1 };
    if (f % 30 == 0 && f / 30 < 4)
        rc_AudioPlay(RC_CH2, &(rc_Voice){
            .Period = 1750, .Volume = P[f / 30], .Duty = RC_DUTY_50 });
}

static void FadePace1(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){
            .Period = 1750, .Volume = 15, .EnvPace = 1, .Duty = RC_DUTY_50 });
    }
}

static void FadePace3(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){
            .Period = 1750, .Volume = 15, .EnvPace = 3, .Duty = RC_DUTY_50 });
    }
}

static void FadePace7(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){
            .Period = 1750, .Volume = 15, .EnvPace = 7, .Duty = RC_DUTY_50 });
    }
}

static void Swell(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){
            .Period = 1750, .Volume = 0, .EnvDir = RC_ENV_UP, .EnvPace = 3, .Duty = RC_DUTY_50 });
    }
}

static void Lengths(int f)
{
    static const int P[] = { 64, 16, 4 };
    if (f % 30 == 0 && f / 30 < 3)
        rc_AudioPlay(RC_CH2, &(rc_Voice){
            .Period = 1750, .Length = P[f / 30], .Volume = 12, .Duty = RC_DUTY_50 });
}

static void SweepUp(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH1, &(rc_Voice){
            .Period = 1100, .Length = 16, .Volume = 12, .Duty = RC_DUTY_50, .SweepPace = 1,
            .SweepDir = RC_SWEEP_UP, .SweepShift = 4 });
    }
}

static void SweepDown(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH1, &(rc_Voice){
            .Period = 1850, .Length = 64, .Volume = 12, .Duty = RC_DUTY_50, .SweepPace = 2,
            .SweepDir = RC_SWEEP_DOWN, .SweepShift = 4 });
    }
}

static void SweepSlow(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH1, &(rc_Voice){
            .Period = 1200, .Volume = 12, .Duty = RC_DUTY_50, .SweepPace = 7,
            .SweepDir = RC_SWEEP_UP, .SweepShift = 5 });
    }
}

static void SweepTrap(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH1, &(rc_Voice){
            .Period = 1750, .Volume = 12, .Duty = RC_DUTY_50, .SweepPace = 1,
            .SweepDir = RC_SWEEP_UP, .SweepShift = 3 });
    }
}

static void Triangle(int f)
{
    if (f == 0) {
        rc_AudioWave(TRIANGLE);
        rc_AudioPlay(RC_CH3, &(rc_Voice){ .Period = 1547, .WaveLevel = RC_WAVE_100 });
    }
}

static void Saw(int f)
{
    if (f == 0) {
        rc_AudioWave(SAW);
        rc_AudioPlay(RC_CH3, &(rc_Voice){ .Period = 1547, .WaveLevel = RC_WAVE_100 });
    }
}

static void Square(int f)
{
    if (f == 0) {
        rc_AudioWave(SQUARE);
        rc_AudioPlay(RC_CH3, &(rc_Voice){ .Period = 1547, .WaveLevel = RC_WAVE_100 });
    }
}

static void Sine(int f)
{
    if (f == 0) {
        rc_AudioWave(SINE);
        rc_AudioPlay(RC_CH3, &(rc_Voice){ .Period = 1547, .WaveLevel = RC_WAVE_100 });
    }
}

static void Organ(int f)
{
    if (f == 0) {
        rc_AudioWave(ORGAN);
        rc_AudioPlay(RC_CH3, &(rc_Voice){ .Period = 1547, .WaveLevel = RC_WAVE_100 });
    }
}

static void WaveLevels(int f)
{
    if (f == 0) rc_AudioWave(TRIANGLE);
    static const int P[] = { 1, 2, 3 };
    if (f % 40 == 0 && f / 40 < 3)
        rc_AudioPlay(RC_CH3, &(rc_Voice){ .Period = 1547, .WaveLevel = P[f / 40] });
}

static void WaveChange(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH3, &(rc_Voice){ .Period = 1547, .WaveLevel = RC_WAVE_100 });
    }
    static const uint8_t *const W[] = { SINE, TRIANGLE, ORGAN, SAW, SQUARE };
    if (f % 10 == 0) rc_AudioWave(W[(f / 10) % 5]);
}

static void NoiseHiss(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH4, &(rc_Voice){
            .Volume = 12, .NoiseWidth = RC_NOISE_15BIT, .NoiseShift = 2, .NoiseDivisor = 1 });
    }
}

static void NoiseGrit(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH4, &(rc_Voice){
            .Volume = 12, .NoiseWidth = RC_NOISE_15BIT, .NoiseShift = 5, .NoiseDivisor = 1 });
    }
}

static void NoiseRumble(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH4, &(rc_Voice){
            .Volume = 12, .NoiseWidth = RC_NOISE_15BIT, .NoiseShift = 7, .NoiseDivisor = 2 });
    }
}

static void NoiseMetal(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH4, &(rc_Voice){
            .Volume = 12, .NoiseWidth = RC_NOISE_7BIT, .NoiseShift = 3, .NoiseDivisor = 1 });
    }
}

static void NoiseMotor(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH4, &(rc_Voice){
            .Volume = 12, .NoiseWidth = RC_NOISE_7BIT, .NoiseShift = 5, .NoiseDivisor = 1 });
    }
}

static void DrumKit(int f)
{
    if (f % 60 == 0)  rc_AudioPlay(RC_CH4, &(rc_Voice){
        .Volume = 15, .EnvPace = 1, .NoiseWidth = RC_NOISE_15BIT, .NoiseShift = 7,
        .NoiseDivisor = 2 });
    if (f % 60 == 30) rc_AudioPlay(RC_CH4, &(rc_Voice){
        .Volume = 13, .EnvPace = 1, .NoiseWidth = RC_NOISE_15BIT, .NoiseShift = 3,
        .NoiseDivisor = 1 });
    if (f % 30 == 15) rc_AudioPlay(RC_CH4, &(rc_Voice){
        .Length = 8, .Volume = 7, .NoiseWidth = RC_NOISE_15BIT, .NoiseShift = 1,
        .NoiseDivisor = 1 });
}

static void PanSides(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1750, .Volume = 12, .Duty = RC_DUTY_50 });
    }
    if (f == 0)  rc_AudioPan(RC_CH2, RC_PAN_LEFT);
    if (f == 40) rc_AudioPan(RC_CH2, RC_PAN_RIGHT);
    if (f == 80) rc_AudioPan(RC_CH2, RC_PAN_BOTH);
}

static void MasterVolume(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1750, .Volume = 12, .Duty = RC_DUTY_50 });
    }
    if (f == 40) rc_AudioMaster(3, 3);
    if (f == 80) rc_AudioMaster(0, 0);
}

static void Tune(int f)
{
    static const int LEAD[] = { 1849, 1881, 1849, 1825, 1783, 1825, 1849, 1798 };
    static const int BASS[] = { 1547, 1379 };
    static const int ARP[2][3] = { { 1547, 1650, 1714 }, { 1379, 1517, 1602 } };
    int bar = f / 120 % 2;
    if (f == 0) rc_AudioWave(TRIANGLE);
    if (f >= 240) { rc_AudioStop(RC_CH1); rc_AudioStop(RC_CH2); rc_AudioStop(RC_CH3); return; }
    if (f % 30 == 0)
        rc_AudioPlay(RC_CH1, &(rc_Voice){
            .Period = LEAD[f / 30], .Volume = 10, .EnvPace = 4, .Duty = RC_DUTY_25 });
    if (f % 60 == 0)
        rc_AudioPlay(RC_CH3, &(rc_Voice){
            .Period = BASS[bar], .Length = 200, .WaveLevel = RC_WAVE_100 });
    if (f == 0)
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = ARP[0][0], .Volume = 6, .Duty = RC_DUTY_12 });
    if (f % 3 == 0) rc_AudioPeriod(RC_CH2, ARP[bar][f / 3 % 3]);   /* chord as an arpeggio */
    if (f % 30 == 0)
        rc_AudioPlay(RC_CH4, &(rc_Voice){
            .Volume = 13, .EnvPace = 1, .NoiseWidth = RC_NOISE_15BIT, .NoiseShift = 7,
            .NoiseDivisor = 2 });
    if (f % 30 == 15)
        rc_AudioPlay(RC_CH4, &(rc_Voice){
            .Length = 8, .Volume = 6, .NoiseWidth = RC_NOISE_15BIT, .NoiseShift = 1,
            .NoiseDivisor = 1 });
}

static void Vibrato(int f)
{
    static const int V[] = { 0, 2, 3, 2, 0, -2, -3, -2 };
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1750, .Volume = 12, .Duty = RC_DUTY_50 });
    }
    if (f > 20) rc_AudioPeriod(RC_CH2, 1750 + V[f % 8]);
}

static void Arpeggio(int f)
{
    static const int C[] = { 1798, 1849, 1881 };
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1798, .Volume = 12, .Duty = RC_DUTY_25 });
    }
    rc_AudioPeriod(RC_CH2, C[(f / 2) % 3]);
}

static void Echo(int f)
{
    static const int P[] = { 1798, 1849, 1881, 1923 };
    if (f == 0) { rc_AudioPan(RC_CH1, RC_PAN_LEFT); rc_AudioPan(RC_CH2, RC_PAN_RIGHT); }
    if (f % 20 == 0 && f < 80)
        rc_AudioPlay(RC_CH1, &(rc_Voice){
            .Period = P[f / 20], .Volume = 13, .EnvPace = 1, .Duty = RC_DUTY_25 });
    if (f % 20 == 9 && f < 80)
        rc_AudioPlay(RC_CH2, &(rc_Voice){
            .Period = P[f / 20], .Volume = 5, .EnvPace = 2, .Duty = RC_DUTY_25 });
}

static void EffectCut(int f)
{
    if (f == 0) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){ .Period = 1547, .Volume = 10, .Duty = RC_DUTY_50 });
    }
    if (f == 40) {
        rc_AudioPlay(RC_CH2, &(rc_Voice){
            .Period = 1923, .Length = 40, .Volume = 14, .Duty = RC_DUTY_12 });
    }
}

typedef struct {
    void (*Run)(int f);
    int Frames, Section;
    const char *Name, *Numbers;     /* screen lines, split by '|' */
} Sample;

static const Sample SAMPLES[] = {
    { PulseA4, 60, 0, "PULSE CHANNEL|PERIOD 1750", "131072 / 298|= 439.8 HZ (A4)" },
    { WaveA3, 60, 0, "WAVE CHANNEL|PERIOD 1750", "65536 / 298|= 219.9 HZ" },
    { ScaleC4, 150, 0, "A SCALE, C4 TO C5", "PERIOD 1547 TO 1798|262 TO 524 HZ" },
    { CoarseTop, 130, 0, "THE COARSE TOP", "PERIOD 2015 TO 2021|3972 TO 4855 HZ" },
    { Duty12, 45, 1, "DUTY 12.5%", "THIN AND NASAL" },
    { Duty25, 45, 1, "DUTY 25%", "" },
    { Duty50, 45, 1, "DUTY 50%", "SQUARE: HOLLOW" },
    { Duty75, 45, 1, "DUTY 75%", "SOUNDS THE SAME|AS 25%" },
    { VolumeSteps, 120, 2, "VOLUME 15, 8, 4, 1", "" },
    { FadePace1, 110, 2, "FADE, ENVPACE 1", "15 X 1/64 = 0.23 S" },
    { FadePace3, 110, 2, "FADE, ENVPACE 3", "15 X 3/64 = 0.70 S" },
    { FadePace7, 110, 2, "FADE, ENVPACE 7", "15 X 7/64 = 1.64 S" },
    { Swell, 80, 2, "SWELL, ENVDIR UP", "0 TO 15 IN 0.70 S" },
    { Lengths, 90, 3, "LENGTH 64, 16, 4", "250, 62.5, 15.6 MS" },
    { SweepUp, 30, 4, "SWEEP UP", "PACE 1, SHIFT 4|FROM 1100" },
    { SweepDown, 30, 4, "SWEEP DOWN", "PACE 2, SHIFT 4|FROM 1850" },
    { SweepSlow, 75, 4, "SLOW SWEEP UP", "PACE 7, SHIFT 5|FROM 1200" },
    { SweepTrap, 20, 4, "THE SWEEP TRAP", "SHIFT 3 FROM 1750|LASTS 7.8 MS" },
    { Triangle, 45, 5, "TRIANGLE WAVE", "PERIOD 1547" },
    { Saw, 45, 5, "SAW WAVE", "PERIOD 1547" },
    { Square, 45, 5, "SQUARE WAVE", "PERIOD 1547" },
    { Sine, 45, 5, "SINE WAVE", "PERIOD 1547" },
    { Organ, 45, 5, "ORGAN WAVE", "THREE HARMONICS" },
    { WaveLevels, 120, 5, "WAVE LEVEL", "100%, 50%, 25%" },
    { WaveChange, 100, 5, "CHANGING WAVE RAM", "A NEW WAVE|EVERY 1/6 S" },
    { NoiseHiss, 45, 6, "15-BIT NOISE", "SHIFT 2, DIVISOR 1|CLOCK 65536 HZ" },
    { NoiseGrit, 45, 6, "15-BIT NOISE", "SHIFT 5, DIVISOR 1|CLOCK 8192 HZ" },
    { NoiseRumble, 45, 6, "15-BIT NOISE", "SHIFT 7, DIVISOR 2|CLOCK 1024 HZ" },
    { NoiseMetal, 45, 6, "7-BIT NOISE", "SHIFT 3, DIVISOR 1|TONE 258 HZ" },
    { NoiseMotor, 45, 6, "7-BIT NOISE", "SHIFT 5, DIVISOR 1|TONE 65 HZ" },
    { DrumKit, 120, 6, "A DRUM KIT", "KICK, HAT,|SNARE, HAT" },
    { PanSides, 120, 7, "LEFT, RIGHT, BOTH", "WEAR HEADPHONES" },
    { MasterVolume, 120, 7, "MASTER 7, 3, 0", "GAIN 1, 1/2, 1/8" },
    { Tune, 260, 8, "A SHORT TUNE", "LEAD, ARPEGGIO,|BASS AND DRUMS" },
    { Vibrato, 120, 9, "VIBRATO", "PERIOD 1750 +/- 3" },
    { Arpeggio, 90, 9, "ARPEGGIO", "C, E, G|2 FRAMES EACH" },
    { Echo, 120, 9, "ECHO", "CH2 REPEATS CH1|9 FRAMES LATER" },
    { EffectCut, 100, 9, "EFFECT CUTS MUSIC", "THE HELD NOTE|NEVER COMES BACK" },
};

#define COUNT       ((int)(sizeof SAMPLES / sizeof SAMPLES[0]))

static const char *const SECTION_NAMES[] = {
    "1 PITCH", "2 DUTY", "3 VOLUME, ENVELOPE", "4 LENGTH", "5 SWEEP", "6 WAVE CHANNEL", "7 NOISE",
    "8 STEREO, MASTER", "9 ALL FOUR", "10 TRICKS"
};

static const char CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,:%/-+=()";
/* 5x7 glyphs in the order of CHARS. */
static const uint8_t GLYPHS[][7] = {
    { 0, 0, 0, 0, 0, 0, 0 },
    { 14, 17, 17, 31, 17, 17, 17 },
    { 30, 17, 17, 30, 17, 17, 30 },
    { 14, 17, 16, 16, 16, 17, 14 },
    { 30, 17, 17, 17, 17, 17, 30 },
    { 31, 16, 16, 30, 16, 16, 31 },
    { 31, 16, 16, 30, 16, 16, 16 },
    { 14, 17, 16, 23, 17, 17, 14 },
    { 17, 17, 17, 31, 17, 17, 17 },
    { 14, 4, 4, 4, 4, 4, 14 },
    { 7, 2, 2, 2, 2, 18, 12 },
    { 17, 18, 20, 24, 20, 18, 17 },
    { 16, 16, 16, 16, 16, 16, 31 },
    { 17, 27, 21, 21, 17, 17, 17 },
    { 17, 25, 21, 19, 17, 17, 17 },
    { 14, 17, 17, 17, 17, 17, 14 },
    { 30, 17, 17, 30, 16, 16, 16 },
    { 14, 17, 17, 17, 21, 18, 13 },
    { 30, 17, 17, 30, 20, 18, 17 },
    { 15, 16, 16, 14, 1, 1, 30 },
    { 31, 4, 4, 4, 4, 4, 4 },
    { 17, 17, 17, 17, 17, 17, 14 },
    { 17, 17, 17, 17, 17, 10, 4 },
    { 17, 17, 17, 21, 21, 27, 17 },
    { 17, 17, 10, 4, 10, 17, 17 },
    { 17, 17, 10, 4, 4, 4, 4 },
    { 31, 1, 2, 4, 8, 16, 31 },
    { 14, 17, 19, 21, 25, 17, 14 },
    { 4, 12, 4, 4, 4, 4, 14 },
    { 14, 17, 1, 2, 4, 8, 31 },
    { 30, 1, 1, 14, 1, 1, 30 },
    { 2, 6, 10, 18, 31, 2, 2 },
    { 31, 16, 30, 1, 1, 17, 14 },
    { 6, 8, 16, 30, 17, 17, 14 },
    { 31, 1, 2, 4, 8, 8, 8 },
    { 14, 17, 17, 14, 17, 17, 14 },
    { 14, 17, 17, 15, 1, 2, 12 },
    { 0, 0, 0, 0, 0, 12, 12 },
    { 0, 0, 0, 0, 12, 4, 8 },
    { 0, 12, 12, 0, 12, 12, 0 },
    { 24, 25, 2, 4, 8, 19, 3 },
    { 0, 1, 2, 4, 8, 16, 0 },
    { 0, 0, 0, 31, 0, 0, 0 },
    { 0, 4, 4, 31, 4, 4, 0 },
    { 0, 0, 31, 0, 31, 0, 0 },
    { 2, 4, 8, 8, 8, 4, 2 },
    { 8, 4, 2, 2, 2, 4, 8 },
};

static int  Current, T;
static bool Playing;

static void Print(int x, int y, const char *Text)
{
    rc_MapEntry Cell;
    Cell.Attr = 0;
    for (; *Text && *Text != '|' && x < 20; Text++, x++) {
        const char *At = strchr(CHARS, *Text);
        Cell.Tile = (uint8_t)(At ? At - CHARS : 0);
        rc_MapSet(RC_LAYER_BG, x, y, Cell);
    }
}

/* Prints |-separated lines from row y down. */
static void Lines(int y, const char *Text)
{
    while (Text) {
        Print(0, y++, Text);
        Text = strchr(Text, '|');
        if (Text) Text++;
    }
}

static void Silence(void)
{
    int i;
    for (i = 0; i < RC_AUDIO_CHANNELS; i++) {
        rc_AudioStop(i);
        rc_AudioPan(i, RC_PAN_BOTH);
    }
    rc_AudioMaster(RC_MASTER_MAX, RC_MASTER_MAX);
    Playing = false;
}

static void Show(void)
{
    const Sample *s = &SAMPLES[Current];
    rc_MapEntry Blank = { 0, 0 };
    char Number[21];

    rc_MapFill(RC_LAYER_BG, Blank);
    snprintf(Number, sizeof Number, "SAMPLE %d/%d", Current + 1, COUNT);
    Print(0, 0, Number);
    Print(0, 2, SECTION_NAMES[s->Section]);
    Lines(4, s->Name);
    Lines(7, s->Numbers);
    Print(0, 16, "ARROWS PICK");
    Print(0, 17, "Z PLAY  X STOP");
}

/* Shows and plays sample Index, wrapping around. */
static void Select(int Index)
{
    Silence();
    Current = (Index + COUNT) % COUNT;
    Show();
    T = 0;
    Playing = true;
}

/* The first sample of the section holding sample Index. */
static int SectionStart(int Index)
{
    while (Index > 0 && SAMPLES[Index - 1].Section == SAMPLES[Index].Section) Index--;
    return Index;
}

/* The channels as the sound generator reports them. */
static void Channels(void)
{
    int i;
    for (i = 0; i < RC_AUDIO_CHANNELS; i++) {
        rc_ChannelInfo c;
        char Line[32];
        char Side;

        rc_DebugChannel(i, &c);
        Side = c.Pan == RC_PAN_LEFT ? 'L' : c.Pan == RC_PAN_RIGHT ? 'R' : ' ';
        if (!c.Active)
            snprintf(Line, sizeof Line, "%d -                 ", i + 1);
        else if (i == RC_CH4)
            snprintf(Line, sizeof Line, "4%c S%-2d D%d V%-2d%5dHZ", Side, c.NoiseShift, c.NoiseDivisor,
                     c.Volume, (int)(c.FrequencyHz + 0.5f));
        else if (i == RC_CH3)
            snprintf(Line, sizeof Line, "3%c P%-4d L%d  %5dHZ", Side, c.Period, c.WaveLevel,
                     (int)(c.FrequencyHz + 0.5f));
        else
            snprintf(Line, sizeof Line, "%d%c P%-4d V%-2d %5dHZ", i + 1, Side, c.Period, c.Volume,
                     (int)(c.FrequencyHz + 0.5f));
        Print(0, 11 + i, "                    ");
        Print(0, 11 + i, Line);
    }
}

static void Frame(void *User)
{
    int i;
    (void)User;

    if (rc_Pressed(RC_BTN_UP)) Select(Current + 1);
    else if (rc_Pressed(RC_BTN_DOWN)) Select(Current - 1);
    else if (rc_Pressed(RC_BTN_RIGHT)) {
        for (i = Current; i < COUNT && SAMPLES[i].Section == SAMPLES[Current].Section; i++) { }
        Select(i);
    } else if (rc_Pressed(RC_BTN_LEFT))
        Select(SectionStart((SectionStart(Current) + COUNT - 1) % COUNT));
    else if (rc_Pressed(RC_BTN_A)) Select(Current);
    else if (rc_Pressed(RC_BTN_B)) Silence();

    if (Playing) {
        if (T < SAMPLES[Current].Frames) SAMPLES[Current].Run(T++);
        else Silence();
    }
    Channels();
}

void rc_GameStart(void)
{
    static uint8_t Tiles[sizeof GLYPHS / sizeof GLYPHS[0] * RC_TILE_BYTES];
    const int Count = (int)(sizeof GLYPHS / sizeof GLYPHS[0]);
    const int Bank[1] = { sizeof GLYPHS / sizeof GLYPHS[0] };
    const rc_Color Colors[4] = { RC_RGB(2, 3, 7), RC_RGB(8, 12, 18), RC_RGB(18, 22, 26), RC_RGB(31, 31, 31) };
    int g, y;

    for (g = 0; g < Count; g++)
        for (y = 0; y < 7; y++)
            Tiles[g * 16 + y * 2] = Tiles[g * 16 + y * 2 + 1] = (uint8_t)(GLYPHS[g][y] << 2);

    rc_BanksSetup(Bank, 1);
    rc_BankLoad(0, 0, Tiles, Count);
    rc_BgBind(0, 0, 0);
    rc_BgPalette(0, Colors);
    rc_DebugOverlay(false);
    Current = 0;
    Playing = false;
    Show();
    rc_Run(Frame, NULL);
}
