/* audio.c - the four channels, music player and stereo mixer.
 *
 * Channel timers run on a 2,097,152 Hz clock, the rate that makes every channel
 * period a whole number of ticks. Each output sample averages a channel's level
 * over the exact time that sample covers, so high pitches don't alias badly.
 *
 * Time unit: one output sample is CLOCK units and one clock tick is RATE units,
 * so all timer arithmetic stays exact.
 */

#include <string.h>

#include "internal.h"

#define CLOCK       2097152u
#define RATE        ((uint32_t)RC_AUDIO_RATE)
#define DC_BLOCK    0.996f

typedef struct {
    bool     Active;
    rc_Voice v;
    int      Period;       /* current period, moved by sweep */
    int      Volume;       /* current envelope volume */
    uint64_t Timer;        /* units until the next waveform step */
    uint32_t Position;     /* duty or wave step */
    uint16_t Lfsr;
    int      LengthLeft;   /* 1/256 s ticks; 0 = no limit */
    uint32_t LengthAcc;
    uint32_t EnvAcc;
    int      EnvCount;
    uint32_t SweepAcc;
    int      SweepCount;
    int      Pan;
} ChannelState;

static const uint8_t DUTY[4][8] = {
    { 0, 0, 0, 0, 0, 0, 0, 1 },
    { 1, 0, 0, 0, 0, 0, 0, 1 },
    { 1, 0, 0, 0, 0, 1, 1, 1 },
    { 0, 1, 1, 1, 1, 1, 1, 0 },
};

static ChannelState Channels[RC_AUDIO_CHANNELS];
static uint8_t      WaveRam[RC_WAVE_BYTES];
static int          MasterL, MasterR;
static float        DcInL, DcInR, DcOutL, DcOutR;

static const rc_Music *Song;
static uint32_t     MusicFrame, MusicNext;
static uint8_t      MusicUsed;

static int Clamp(int v, int Lo, int Hi) { return v < Lo ? Lo : v > Hi ? Hi : v; }

void rc__AudioReset(void)
{
    int i;
    memset(Channels, 0, sizeof Channels);
    for (i = 0; i < RC_AUDIO_CHANNELS; i++) Channels[i].Pan = RC_PAN_BOTH;
    memset(WaveRam, 0, sizeof WaveRam);
    MasterL = MasterR = RC_MASTER_MAX;
    DcInL = DcInR = DcOutL = DcOutR = 0.0f;
    Song = NULL;
    MusicFrame = MusicNext = 0;
    MusicUsed = 0;
}

/* Length of one waveform step, in clock ticks. 0 means the channel never steps. */
static uint32_t StepTicks(int Index, const ChannelState *c)
{
    switch (Index) {
    case RC_CH1:
    case RC_CH2: return 2u * (uint32_t)(2048 - c->Period);
    case RC_CH3: return (uint32_t)(2048 - c->Period);
    default:
        if (c->v.NoiseShift >= 14) return 0;
        return (c->v.NoiseDivisor ? 8u * c->v.NoiseDivisor : 4u) << c->v.NoiseShift;
    }
}

static void Advance(int Index, ChannelState *c)
{
    if (Index == RC_CH4) {
        unsigned Bit = (c->Lfsr ^ (c->Lfsr >> 1)) & 1u;
        c->Lfsr = (uint16_t)((c->Lfsr >> 1) | (Bit << 14));
        if (c->v.NoiseWidth == RC_NOISE_7BIT)
            c->Lfsr = (uint16_t)((c->Lfsr & ~(1u << 6)) | (Bit << 6));
    } else if (Index == RC_CH3) {
        c->Position = (c->Position + 1) % RC_WAVE_SAMPLES;
    } else {
        c->Position = (c->Position + 1) % 8;
    }
}

static int Level(int Index, const ChannelState *c)
{
    switch (Index) {
    case RC_CH1:
    case RC_CH2:
        return DUTY[c->v.Duty][c->Position] ? c->Volume : 0;
    case RC_CH3: {
        int Byte = WaveRam[c->Position / 2];
        int Sample = (c->Position & 1) ? (Byte & 15) : (Byte >> 4);
        return c->v.WaveLevel == RC_WAVE_MUTE ? 0 : Sample >> (c->v.WaveLevel - 1);
    }
    default:
        return (c->Lfsr & 1u) ? 0 : c->Volume;
    }
}

static int SweepTarget(const ChannelState *c)
{
    int Delta = c->Period >> c->v.SweepShift;
    return c->v.SweepDir == RC_SWEEP_DOWN ? c->Period - Delta : c->Period + Delta;
}

static void TickTimers(int Index, ChannelState *c)
{
    if (c->LengthLeft > 0) {
        c->LengthAcc += 256;
        if (c->LengthAcc >= RATE) {
            c->LengthAcc -= RATE;
            if (--c->LengthLeft == 0) { c->Active = false; return; }
        }
    }

    if (Index != RC_CH3 && c->v.EnvPace) {
        c->EnvAcc += 64;
        if (c->EnvAcc >= RATE) {
            c->EnvAcc -= RATE;
            if (++c->EnvCount >= c->v.EnvPace) {
                c->EnvCount = 0;
                if (c->v.EnvDir == RC_ENV_UP) { if (c->Volume < RC_VOLUME_MAX) c->Volume++; }
                else if (c->Volume > 0) c->Volume--;
            }
        }
    }

    if (Index == RC_CH1 && c->v.SweepPace && c->v.SweepShift) {
        c->SweepAcc += 128;
        if (c->SweepAcc >= RATE) {
            c->SweepAcc -= RATE;
            if (++c->SweepCount >= c->v.SweepPace) {
                int Next = SweepTarget(c);
                c->SweepCount = 0;
                if (Next > RC_PERIOD_MAX) { c->Active = false; return; }
                c->Period = Next;
                if (SweepTarget(c) > RC_PERIOD_MAX) { c->Active = false; return; }
            }
        }
    }
}

/* Returns the waveform's level integrated over one sample (0..15 * CLOCK). */
static uint32_t Waveform(int Index, ChannelState *c)
{
    uint64_t Step, Sum = 0;
    uint32_t Remaining = CLOCK, Ticks;
    int Lvl;

    Lvl = Level(Index, c);
    Ticks = StepTicks(Index, c);
    if (Ticks == 0) return (uint32_t)Lvl * CLOCK;

    Step = (uint64_t)Ticks * RATE;
    if (c->Timer == 0 || c->Timer > Step) c->Timer = Step;

    while (c->Timer <= Remaining) {
        Sum += (uint64_t)Lvl * c->Timer;
        Remaining -= (uint32_t)c->Timer;
        c->Timer = Step;
        Advance(Index, c);
        Lvl = Level(Index, c);
    }
    Sum += (uint64_t)Lvl * Remaining;
    c->Timer -= Remaining;
    return (uint32_t)Sum;
}

/* Renders one sample, then advances length, envelope and sweep. A note of
 * length L therefore sounds for exactly ceil(L * 44100 / 256) samples. */
static uint32_t Render(int Index, ChannelState *c)
{
    uint32_t Out;
    if (!c->Active) return 0;
    Out = Waveform(Index, c);
    TickTimers(Index, c);
    return Out;
}

/* --- Channel control ----------------------------------------------------- */

static bool ChannelOk(int Ch) { return Ch >= 0 && Ch < RC_AUDIO_CHANNELS; }

void rc_AudioPlay(int Channel, const rc_Voice *Voice)
{
    ChannelState *c;
    int Pan, MaxLength;
    rc_Voice v;

    if (!ChannelOk(Channel) || !Voice) return;
    c = &Channels[Channel];
    Pan = c->Pan;
    v = *Voice;

    MaxLength = Channel == RC_CH3 ? RC_WAVE_LENGTH_MAX : RC_PULSE_LENGTH_MAX;
    v.Period        = (uint16_t)Clamp(v.Period, 0, RC_PERIOD_MAX);
    v.Length        = (uint16_t)Clamp(v.Length, 0, MaxLength);
    v.Volume        = (uint8_t)Clamp(v.Volume, 0, RC_VOLUME_MAX);
    v.EnvDir        = (uint8_t)Clamp(v.EnvDir, RC_ENV_DOWN, RC_ENV_UP);
    v.EnvPace       = (uint8_t)Clamp(v.EnvPace, 0, RC_ENV_PACE_MAX);
    v.Duty          = (uint8_t)Clamp(v.Duty, RC_DUTY_12, RC_DUTY_75);
    v.SweepPace     = (uint8_t)Clamp(v.SweepPace, 0, RC_SWEEP_PACE_MAX);
    v.SweepDir      = (uint8_t)Clamp(v.SweepDir, RC_SWEEP_UP, RC_SWEEP_DOWN);
    v.SweepShift    = (uint8_t)Clamp(v.SweepShift, 0, RC_SWEEP_SHIFT_MAX);
    v.WaveLevel     = (uint8_t)Clamp(v.WaveLevel, RC_WAVE_MUTE, RC_WAVE_25);
    v.NoiseWidth    = (uint8_t)Clamp(v.NoiseWidth, RC_NOISE_15BIT, RC_NOISE_7BIT);
    v.NoiseShift    = (uint8_t)Clamp(v.NoiseShift, 0, RC_NOISE_SHIFT_MAX);
    v.NoiseDivisor  = (uint8_t)Clamp(v.NoiseDivisor, 0, RC_NOISE_DIVISOR_MAX);

    memset(c, 0, sizeof *c);
    c->Pan = Pan;
    c->v = v;
    c->Period = v.Period;
    c->Volume = v.Volume;
    c->LengthLeft = v.Length;
    c->Lfsr = 0x7FFF;
    c->Active = true;

    /* A silent envelope that can only go down never starts. */
    if (Channel != RC_CH3 && v.Volume == 0 && v.EnvDir == RC_ENV_DOWN) c->Active = false;

    /* The sweep checks for overflow as the note starts. */
    if (Channel == RC_CH1 && v.SweepPace && v.SweepShift && SweepTarget(c) > RC_PERIOD_MAX)
        c->Active = false;
}

void rc_AudioStop(int Channel)
{
    if (ChannelOk(Channel)) Channels[Channel].Active = false;
}

void rc_AudioPeriod(int Channel, int Period)
{
    if (Channel < RC_CH1 || Channel > RC_CH3) return;
    Channels[Channel].Period = Clamp(Period, 0, RC_PERIOD_MAX);
    Channels[Channel].v.Period = (uint16_t)Channels[Channel].Period;
}

void rc_AudioPan(int Channel, int Pan)
{
    if (ChannelOk(Channel)) Channels[Channel].Pan = Clamp(Pan, RC_PAN_OFF, RC_PAN_BOTH);
}

void rc_AudioMaster(int Left, int Right)
{
    MasterL = Clamp(Left, 0, RC_MASTER_MAX);
    MasterR = Clamp(Right, 0, RC_MASTER_MAX);
}

void rc_AudioWave(const uint8_t Wave[RC_WAVE_BYTES])
{
    if (Wave) memcpy(WaveRam, Wave, RC_WAVE_BYTES);
}

bool rc_AudioActive(int Channel)
{
    return ChannelOk(Channel) && Channels[Channel].Active;
}

/* --- Music --------------------------------------------------------------- */

static void MusicSilence(void)
{
    int i;
    for (i = 0; i < RC_AUDIO_CHANNELS; i++)
        if (MusicUsed & (1u << i)) rc_AudioStop(i);
    MusicUsed = 0;
}

void rc_MusicStop(void)
{
    if (Song) MusicSilence();
    Song = NULL;
}

void rc_MusicPlay(const rc_Music *Music)
{
    rc_MusicStop();
    if (!Music || Music->FrameCount == 0 || (!Music->Events && Music->EventCount)) return;
    Song = Music;
    MusicFrame = 0;
    MusicNext = 0;
}

bool rc_MusicPlaying(void) { return Song != NULL; }

static void MusicEvent(const rc_MusicEvent *e)
{
    if (e->Op == RC_MUSIC_WAVE) { rc_AudioWave(e->Wave); return; }
    if (!ChannelOk(e->Channel)) return;
    MusicUsed |= (uint8_t)(1u << e->Channel);
    switch (e->Op) {
    case RC_MUSIC_PLAY:   rc_AudioPlay(e->Channel, &e->Voice); break;
    case RC_MUSIC_STOP:   rc_AudioStop(e->Channel); break;
    case RC_MUSIC_PERIOD: rc_AudioPeriod(e->Channel, e->Value); break;
    case RC_MUSIC_PAN:    rc_AudioPan(e->Channel, e->Value); break;
    default: break;
    }
}

static void MusicTick(void)
{
    const rc_Music *m = Song;
    if (!m) return;

    /* The end is handled on the following frame, so the last frame still sounds. */
    if (MusicFrame >= m->FrameCount) {
        if (m->LoopFrame < 0 || (uint32_t)m->LoopFrame >= m->FrameCount) {
            rc_MusicStop();
            return;
        }
        MusicFrame = (uint32_t)m->LoopFrame;
        MusicNext = 0;
        while (MusicNext < m->EventCount && m->Events[MusicNext].Frame < MusicFrame)
            MusicNext++;
    }

    while (MusicNext < m->EventCount && m->Events[MusicNext].Frame <= MusicFrame)
        MusicEvent(&m->Events[MusicNext++]);
    MusicFrame++;
}

/* --- Mixer --------------------------------------------------------------- */

static int16_t ToS16(float v)
{
    v *= 32767.0f;
    if (v > 32767.0f) return 32767;
    if (v < -32768.0f) return -32768;
    return (int16_t)v;
}

void rc__AudioFrame(int16_t Out[RC_AUDIO_FRAME_SAMPLES * 2])
{
    const float FullScale = (float)RC_AUDIO_CHANNELS * (float)RC_VOLUME_MAX * (float)CLOCK;
    int n, i;

    MusicTick();

    for (n = 0; n < RC_AUDIO_FRAME_SAMPLES; n++) {
        uint32_t SumL = 0, SumR = 0;
        float l, r, Yl, Yr;

        for (i = 0; i < RC_AUDIO_CHANNELS; i++) {
            uint32_t v = Render(i, &Channels[i]);
            if (Channels[i].Pan & RC_PAN_LEFT) SumL += v;
            if (Channels[i].Pan & RC_PAN_RIGHT) SumR += v;
        }

        l = ((float)SumL / FullScale) * (float)(MasterL + 1) / 8.0f;
        r = ((float)SumR / FullScale) * (float)(MasterR + 1) / 8.0f;

        Yl = l - DcInL + DC_BLOCK * DcOutL;
        Yr = r - DcInR + DC_BLOCK * DcOutR;
        DcInL = l;      DcInR = r;
        DcOutL = Yl; DcOutR = Yr;

        Out[n * 2]     = ToS16(Yl);
        Out[n * 2 + 1] = ToS16(Yr);
    }
}

/* --- Debug --------------------------------------------------------------- */

void rc__DbgChannel(int Channel, rc_ChannelInfo *Out)
{
    const ChannelState *c;
    if (!Out) return;
    memset(Out, 0, sizeof *Out);
    if (!ChannelOk(Channel)) return;
    c = &Channels[Channel];

    Out->Active = c->Active;
    Out->Period = c->Period;
    Out->Volume = c->Volume;
    Out->Duty = c->v.Duty;
    Out->EnvDir = c->v.EnvDir;
    Out->EnvPace = c->v.EnvPace;
    Out->LengthLeft = c->Active ? c->LengthLeft : 0;
    Out->Pan = c->Pan;
    Out->SweepPace = c->v.SweepPace;
    Out->SweepDir = c->v.SweepDir;
    Out->SweepShift = c->v.SweepShift;
    Out->WaveLevel = c->v.WaveLevel;
    Out->NoiseWidth = c->v.NoiseWidth;
    Out->NoiseShift = c->v.NoiseShift;
    Out->NoiseDivisor = c->v.NoiseDivisor;

    if (Channel == RC_CH4) {
        float d = c->v.NoiseDivisor ? (float)c->v.NoiseDivisor : 0.5f;
        Out->FrequencyHz = 262144.0f / (d * (float)(1u << c->v.NoiseShift));
    } else {
        Out->FrequencyHz = (Channel == RC_CH3 ? 65536.0f : 131072.0f) / (float)(2048 - c->Period);
    }
}
