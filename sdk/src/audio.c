/* audio.c - the five channels, the music and sound effect players and the
 * stereo mixer.
 * Time unit: one sample is CLOCK units, one clock tick RATE units. Each sample
 * averages a channel's level over the time it covers.
 */

#include <string.h>

#include "internal.h"

#define CLOCK       2097152u
#define RATE        ((uint32_t)RC_AUDIO_RATE)
#define DC_BLOCK    0.996f
#define WAVES       3       /* channels with wave RAM: CH3, CH4, CH5 */

/* Each channel has two layers. The effect layer is heard while a sound effect
 * holds the channel, and the base layer plays on underneath. */
enum { BASE, EFFECT, LAYERS };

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
    const uint8_t *Wave; /* this layer's wave RAM */
} ChannelState;

typedef struct {
    const rc_Audio *Data;   /* NULL = idle */
    uint32_t Frame, Next;
    int32_t  LoopFrame;     /* music only */
    uint8_t  Channels;      /* bits: those music has played on, or an effect holds */
} Player;

static const uint8_t DUTY[4][8] = {
    { 0, 0, 0, 0, 0, 0, 0, 1 },
    { 1, 0, 0, 0, 0, 0, 0, 1 },
    { 1, 0, 0, 0, 0, 1, 1, 1 },
    { 0, 1, 1, 1, 1, 1, 1, 0 },
};

static ChannelState Channels[LAYERS][RC_AUDIO_CHANNELS];
static uint8_t      WaveRam[LAYERS][WAVES][RC_WAVE_BYTES];
static uint8_t      Borrowed;   /* bits: channels a sound effect holds */
static int          MasterL, MasterR;
static float        DcInL, DcInR, DcOutL, DcOutR;

static Player       Music, Effects[RC_AUDIO_CHANNELS];

static int Clamp(int v, int Lo, int Hi) { return v < Lo ? Lo : v > Hi ? Hi : v; }

static bool ChannelOk(int Ch) { return Ch >= 0 && Ch < RC_AUDIO_CHANNELS; }

/* Whether a channel's note is a wave. v.Noise is 1 only for noise on CH4, CH5. */
static bool IsWave(int Ch, const ChannelState *c) { return Ch >= RC_CH3 && !c->v.Noise; }

/* Bytes of wave RAM a channel has. */
static int WaveBytes(int Ch)
{
    return Ch == RC_CH3 ? RC_WAVE_BYTES : Ch == RC_CH4 || Ch == RC_CH5 ? RC_WAVE24_BYTES : 0;
}

static uint8_t *WaveAt(int Layer, int Ch) { return WaveRam[Layer][Ch - RC_CH3]; }

/* The layer of a channel that is mixed. */
static ChannelState *Heard(int Ch) { return &Channels[(Borrowed >> Ch) & 1][Ch]; }

void rc__AudioReset(void)
{
    int i;
    memset(Channels, 0, sizeof Channels);
    for (i = 0; i < RC_AUDIO_CHANNELS; i++) Channels[BASE][i].Pan = RC_PAN_BOTH;
    memset(WaveRam, 0, sizeof WaveRam);
    MasterL = MasterR = RC_MASTER_MAX;
    DcInL = DcInR = DcOutL = DcOutR = 0.0f;
    memset(&Music, 0, sizeof Music);
    memset(Effects, 0, sizeof Effects);
    Borrowed = 0;
}

/* Length of one waveform step, in clock ticks. 0 means the channel never steps. */
static uint32_t StepTicks(int Index, const ChannelState *c)
{
    if (c->v.Noise) {
        if (c->v.NoiseShift >= 14) return 0;
        return (c->v.NoiseDivisor ? 8u * c->v.NoiseDivisor : 4u) << c->v.NoiseShift;
    }
    return (Index == RC_CH1 || Index == RC_CH2 ? 2u : 1u) * (uint32_t)(2048 - c->Period);
}

static void Advance(int Index, ChannelState *c)
{
    if (c->v.Noise) {
        unsigned Bit = (c->Lfsr ^ (c->Lfsr >> 1)) & 1u;
        c->Lfsr = (uint16_t)((c->Lfsr >> 1) | (Bit << 14));
        if (c->v.NoiseWidth == RC_NOISE_7BIT)
            c->Lfsr = (uint16_t)((c->Lfsr & ~(1u << 6)) | (Bit << 6));
    } else if (Index == RC_CH3) {
        c->Position = (c->Position + 1) % RC_WAVE_SAMPLES;
    } else if (IsWave(Index, c)) {
        c->Position = (c->Position + 1) % RC_WAVE24_SAMPLES;
    } else {
        c->Position = (c->Position + 1) % 8;
    }
}

static int Level(int Index, const ChannelState *c)
{
    if (c->v.Noise) return (c->Lfsr & 1u) ? 0 : c->Volume;
    if (IsWave(Index, c)) {
        int Byte = c->Wave[c->Position / 2];
        int Sample = (c->Position & 1) ? (Byte & 15) : (Byte >> 4);
        return c->v.WaveLevel == RC_WAVE_MUTE ? 0 : Sample >> (c->v.WaveLevel - 1);
    }
    return DUTY[c->v.Duty][c->Position] ? c->Volume : 0;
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

    if (!IsWave(Index, c) && c->v.EnvPace) {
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

    if (Index <= RC_CH2 && c->v.SweepPace && c->v.SweepShift) {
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

/* Renders one sample, then advances length, envelope and sweep. */
static uint32_t Render(int Index, ChannelState *c)
{
    uint32_t Out;
    if (!c->Active) return 0;
    Out = Waveform(Index, c);
    TickTimers(Index, c);
    return Out;
}

/* --- Channel control ----------------------------------------------------- */

static void Play(int Layer, int Channel, const rc_Voice *Voice)
{
    ChannelState *c;
    int Pan, MaxLength;
    bool Wave;
    rc_Voice v;

    if (!ChannelOk(Channel) || !Voice) return;
    c = &Channels[Layer][Channel];
    Pan = c->Pan;
    v = *Voice;

    v.Noise = (uint8_t)((Channel == RC_CH4 || Channel == RC_CH5) && v.Noise);
    Wave = Channel >= RC_CH3 && !v.Noise;
    MaxLength = Wave ? RC_WAVE_LENGTH_MAX : RC_PULSE_LENGTH_MAX;
    v.Period        = (uint16_t)(v.Noise ? 0 : Clamp(v.Period, 0, RC_PERIOD_MAX));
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
    if (Channel >= RC_CH3) c->Wave = WaveAt(Layer, Channel);
    c->v = v;
    c->Period = v.Period;
    c->Volume = v.Volume;
    c->LengthLeft = v.Length;
    c->Lfsr = 0x7FFF;
    c->Active = true;

    /* A silent envelope that can only go down never starts. */
    if (!Wave && v.Volume == 0 && v.EnvDir == RC_ENV_DOWN) c->Active = false;

    /* The sweep checks for overflow as the note starts. */
    if (Channel <= RC_CH2 && v.SweepPace && v.SweepShift && SweepTarget(c) > RC_PERIOD_MAX)
        c->Active = false;
}

static void Stop(int Layer, int Channel)
{
    if (ChannelOk(Channel)) Channels[Layer][Channel].Active = false;
}

static void SetPeriod(int Layer, int Channel, int Period)
{
    ChannelState *c;
    if (!ChannelOk(Channel)) return;
    c = &Channels[Layer][Channel];
    if (c->v.Noise) return;
    c->Period = Clamp(Period, 0, RC_PERIOD_MAX);
    c->v.Period = (uint16_t)c->Period;
}

static void SetVolume(int Layer, int Channel, int Volume)
{
    ChannelState *c;
    if (!ChannelOk(Channel)) return;
    c = &Channels[Layer][Channel];
    if (IsWave(Channel, c)) c->v.WaveLevel = (uint8_t)Clamp(Volume, RC_WAVE_MUTE, RC_WAVE_25);
    else c->Volume = Clamp(Volume, 0, RC_VOLUME_MAX);
}

static void SetDuty(int Layer, int Channel, int Duty)
{
    if (Channel == RC_CH1 || Channel == RC_CH2)
        Channels[Layer][Channel].v.Duty = (uint8_t)Clamp(Duty, RC_DUTY_12, RC_DUTY_75);
}

static void SetPan(int Layer, int Channel, int Pan)
{
    if (ChannelOk(Channel)) Channels[Layer][Channel].Pan = Clamp(Pan, RC_PAN_OFF, RC_PAN_BOTH);
}

static void SetWave(int Layer, int Channel, const uint8_t *Wave)
{
    int Bytes = WaveBytes(Channel);
    if (Wave && Bytes) memcpy(WaveAt(Layer, Channel), Wave, (size_t)Bytes);
}

void rc_AudioNote(int Channel, const rc_Voice *Voice) { Play(BASE, Channel, Voice); }

void rc_AudioStop(int Channel) { Stop(BASE, Channel); }

void rc_AudioPeriod(int Channel, int Period) { SetPeriod(BASE, Channel, Period); }

void rc_AudioVolume(int Channel, int Volume) { SetVolume(BASE, Channel, Volume); }

void rc_AudioDuty(int Channel, int Duty) { SetDuty(BASE, Channel, Duty); }

void rc_AudioPan(int Channel, int Pan) { SetPan(BASE, Channel, Pan); }

void rc_AudioMaster(int Left, int Right)
{
    MasterL = Clamp(Left, 0, RC_MASTER_MAX);
    MasterR = Clamp(Right, 0, RC_MASTER_MAX);
}

void rc_AudioWave(int Channel, const uint8_t *Wave) { SetWave(BASE, Channel, Wave); }

bool rc_AudioActive(int Channel)
{
    return ChannelOk(Channel) && Heard(Channel)->Active;
}

/* --- Players ------------------------------------------------------------- */

static bool Playable(const rc_Audio *m)
{
    return m && m->FrameCount && (m->Events || !m->EventCount);
}

static void RunEvent(int Layer, const rc_AudioEvent *e)
{
    switch (e->Op) {
    case RC_AUDIO_NOTE:   Play(Layer, e->Channel, &e->Voice); break;
    case RC_AUDIO_STOP:   Stop(Layer, e->Channel); break;
    case RC_AUDIO_PERIOD: SetPeriod(Layer, e->Channel, e->Value); break;
    case RC_AUDIO_PAN:    SetPan(Layer, e->Channel, e->Value); break;
    case RC_AUDIO_WAVE:   SetWave(Layer, e->Channel, e->Wave); break;
    case RC_AUDIO_VOLUME: SetVolume(Layer, e->Channel, e->Value); break;
    case RC_AUDIO_DUTY:   SetDuty(Layer, e->Channel, e->Value); break;
    default: break;
    }
}

void rc_MusicStop(void)
{
    int i;
    if (!Music.Data) return;
    for (i = 0; i < RC_AUDIO_CHANNELS; i++)
        if (Music.Channels & (1u << i)) Stop(BASE, i);
    memset(&Music, 0, sizeof Music);
}

void rc_MusicPlay(const rc_Audio *Audio, int32_t LoopFrame)
{
    rc_MusicStop();
    if (!Playable(Audio)) return;
    Music.Data = Audio;
    Music.LoopFrame = LoopFrame;
}

bool rc_MusicPlaying(void) { return Music.Data != NULL; }

static void MusicTick(void)
{
    const rc_Audio *m = Music.Data;
    if (!m) return;

    /* The end is handled next frame, so the last frame sounds. */
    if (Music.Frame >= m->FrameCount) {
        if (Music.LoopFrame < 0 || (uint32_t)Music.LoopFrame >= m->FrameCount) {
            rc_MusicStop();
            return;
        }
        Music.Frame = (uint32_t)Music.LoopFrame;
        Music.Next = 0;
        while (Music.Next < m->EventCount && m->Events[Music.Next].Frame < Music.Frame)
            Music.Next++;
    }

    while (Music.Next < m->EventCount && m->Events[Music.Next].Frame <= Music.Frame) {
        const rc_AudioEvent *e = &m->Events[Music.Next++];
        if (e->Op != RC_AUDIO_WAVE && ChannelOk(e->Channel))
            Music.Channels |= (uint8_t)(1u << e->Channel);
        RunEvent(BASE, e);
    }
    Music.Frame++;
}

/* Gives an effect's channels back and frees its player. */
static void Release(Player *p)
{
    int i;
    for (i = 0; i < RC_AUDIO_CHANNELS; i++) {
        if (!(p->Channels & (1u << i))) continue;
        Channels[EFFECT][i].Active = false;
        Borrowed &= (uint8_t)~(1u << i);
    }
    memset(p, 0, sizeof *p);
}

void rc_SfxPlay(const rc_Audio *Audio)
{
    Player *p;
    uint32_t n;
    uint8_t Mask = 0;
    int i;

    if (!Playable(Audio)) return;
    for (n = 0; n < Audio->EventCount; n++) {
        int Ch = Audio->Events[n].Channel;
        if (ChannelOk(Ch)) Mask |= (uint8_t)(1u << Ch);
    }
    if (!Mask) return;

    /* The new effect takes its channels from others; one left with none ends. */
    for (i = 0; i < RC_AUDIO_CHANNELS; i++) {
        Effects[i].Channels &= (uint8_t)~Mask;
        if (!Effects[i].Channels) Effects[i].Data = NULL;
    }
    /* There are as many players as channels, so one is free. */
    for (p = Effects; p->Data; p++) { }

    p->Data = Audio;
    p->Frame = p->Next = 0;
    p->Channels = Mask;

    for (i = 0; i < RC_AUDIO_CHANNELS; i++) {
        ChannelState *c = &Channels[EFFECT][i];
        if (!(Mask & (1u << i))) continue;
        memset(c, 0, sizeof *c);
        c->Pan = Channels[BASE][i].Pan;
        if (i >= RC_CH3) memcpy(WaveAt(EFFECT, i), WaveAt(BASE, i), RC_WAVE_BYTES);
    }
    Borrowed |= Mask;
}

void rc_SfxStop(void)
{
    int i;
    for (i = 0; i < RC_AUDIO_CHANNELS; i++) Release(&Effects[i]);
}

bool rc_SfxPlaying(void) { return Borrowed != 0; }

static void SfxTick(Player *p)
{
    const rc_Audio *m = p->Data;
    if (!m) return;

    if (p->Frame >= m->FrameCount) {
        Release(p);
        return;
    }
    while (p->Next < m->EventCount && m->Events[p->Next].Frame <= p->Frame) {
        const rc_AudioEvent *e = &m->Events[p->Next++];
        int Ch = e->Channel;
        if (ChannelOk(Ch) && (p->Channels & (1u << Ch))) RunEvent(EFFECT, e);
    }
    p->Frame++;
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
    for (i = 0; i < RC_AUDIO_CHANNELS; i++) SfxTick(&Effects[i]);

    for (n = 0; n < RC_AUDIO_FRAME_SAMPLES; n++) {
        uint32_t SumL = 0, SumR = 0;
        float l, r, Yl, Yr;

        for (i = 0; i < RC_AUDIO_CHANNELS; i++) {
            int Layer = (Borrowed >> i) & 1;
            uint32_t v[LAYERS];
            v[BASE] = Render(i, &Channels[BASE][i]);
            v[EFFECT] = Render(i, &Channels[EFFECT][i]);
            if (Channels[Layer][i].Pan & RC_PAN_LEFT) SumL += v[Layer];
            if (Channels[Layer][i].Pan & RC_PAN_RIGHT) SumR += v[Layer];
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
    c = Heard(Channel);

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
    Out->Noise = c->v.Noise;
    Out->NoiseWidth = c->v.NoiseWidth;
    Out->NoiseShift = c->v.NoiseShift;
    Out->NoiseDivisor = c->v.NoiseDivisor;

    if (c->v.Noise) {
        float d = c->v.NoiseDivisor ? (float)c->v.NoiseDivisor : 0.5f;
        Out->FrequencyHz = 262144.0f / (d * (float)(1u << c->v.NoiseShift));
    } else {
        float Clock = Channel == RC_CH3 ? 65536.0f : Channel >= RC_CH4 ? 262144.0f / 3.0f : 131072.0f;
        Out->FrequencyHz = Clock / (float)(2048 - c->Period);
    }
}

/* Whether rc_AudioVolume() takes a wave level on a channel: true when the
 * game's note there is a wave. */
bool rc__DbgWaveVolume(int Channel)
{
    return ChannelOk(Channel) && IsWave(Channel, &Channels[BASE][Channel]);
}
