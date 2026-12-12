/* test_audio.c - the four channels: playing and stopping, clamping, voices that
 * cannot sound, pitch, length, the envelope, the sweep, rc_AudioPeriod, panning,
 * master volume, mixing, Wave RAM and the noise channel. See USAGE.md
 * section 10. Durations are in samples, 735 to a frame. */

#include "rctest.h"

static const uint8_t WAVE_SQUARE[RC_WAVE_BYTES] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
static const uint8_t WAVE_SILENT[RC_WAVE_BYTES] = { 0 };

/* The loudest 50% square one channel makes, at 128 Hz. */
static rc_Voice Square(void)
{
    rc_Voice v;
    memset(&v, 0, sizeof v);
    v.Period = 1024;
    v.Volume = RC_VOLUME_MAX;
    v.Duty = RC_DUTY_50;
    return v;
}

static rc_Voice Noise(int Divisor, int Shift)
{
    rc_Voice v;
    memset(&v, 0, sizeof v);
    v.Volume = RC_VOLUME_MAX;
    v.NoiseDivisor = (uint8_t)Divisor;
    v.NoiseShift = (uint8_t)Shift;
    return v;
}

static rc_Voice Wave(int Level)
{
    rc_Voice v;
    memset(&v, 0, sizeof v);
    v.Period = 1024;
    v.WaveLevel = (uint8_t)Level;
    return v;
}

static rc_ChannelInfo Channel(int Ch)
{
    rc_ChannelInfo c;
    rc_DebugChannel(Ch, &c);
    return c;
}

/* Frequencies are floats: within a thousandth. */
static bool NearHz(float Got, float Want)
{
    float d = Got - Want;
    return (d < 0.0f ? -d : d) <= Want / 1000.0f;
}

/* Two peaks the same but for what the DC filter still holds from before:
 * within 2%. */
static bool Near(int Got, int Want)
{
    int d = Got - Want;
    return (d < 0 ? -d : d) * 50 <= Want;
}

static void StopAll(void)
{
    int Ch;
    for (Ch = RC_CH1; Ch <= RC_CH4; Ch++) rc_AudioStop(Ch);
}

bool test_Audio(int Step)
{
    static int Left, Loud, Quiet, One;
    rc_ChannelInfo c;
    rc_Voice v;
    int Ch;

    switch (Step) {
    case 0:
        GROUP("playing and stopping");
        for (Ch = RC_CH1; Ch <= RC_CH4; Ch++) CHECK(!rc_AudioActive(Ch));
        CHECK(!rc_AudioActive(-1));
        CHECK(!rc_AudioActive(RC_AUDIO_CHANNELS));
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        CHECK(rc_AudioActive(RC_CH1));
        CHECK(!rc_AudioActive(RC_CH2));
        rc_AudioStop(RC_CH1);
        CHECK(!rc_AudioActive(RC_CH1));
        rc_AudioPlay(RC_AUDIO_CHANNELS, &v);    /* no such channel */
        rc_AudioPlay(-1, &v);
        for (Ch = RC_CH1; Ch <= RC_CH4; Ch++) CHECK(!rc_AudioActive(Ch));
        rc_AudioPlay(RC_CH2, &v);
        rc_AudioStop(RC_AUDIO_CHANNELS);        /* no such channel */
        CHECK(rc_AudioActive(RC_CH2));
        rc_AudioStop(RC_CH2);

        GROUP("values out of range are clamped");
        memset(&v, 0, sizeof v);
        v.Period = 9999;
        v.Length = 9999;
        v.Volume = 99;
        v.EnvDir = 99;
        v.EnvPace = 99;
        v.Duty = 99;
        rc_AudioPlay(RC_CH2, &v);
        c = Channel(RC_CH2);
        CHECK_EQ(c.Period, RC_PERIOD_MAX);
        CHECK_EQ(c.LengthLeft, RC_PULSE_LENGTH_MAX);
        CHECK_EQ(c.Volume, RC_VOLUME_MAX);
        CHECK_EQ(c.EnvDir, RC_ENV_UP);
        CHECK_EQ(c.EnvPace, RC_ENV_PACE_MAX);
        CHECK_EQ(c.Duty, RC_DUTY_75);
        v.WaveLevel = 99;
        rc_AudioPlay(RC_CH3, &v);
        c = Channel(RC_CH3);
        CHECK_EQ(c.LengthLeft, RC_WAVE_LENGTH_MAX);     /* the wave channel's is longer */
        CHECK_EQ(c.WaveLevel, RC_WAVE_25);
        v.NoiseWidth = 99;
        v.NoiseShift = 99;
        v.NoiseDivisor = 99;
        rc_AudioPlay(RC_CH4, &v);
        c = Channel(RC_CH4);
        CHECK_EQ(c.LengthLeft, RC_NOISE_LENGTH_MAX);
        CHECK_EQ(c.NoiseWidth, RC_NOISE_7BIT);
        CHECK_EQ(c.NoiseShift, RC_NOISE_SHIFT_MAX);
        CHECK_EQ(c.NoiseDivisor, RC_NOISE_DIVISOR_MAX);
        memset(&v, 0, sizeof v);
        v.Period = 100;
        v.Volume = 8;
        v.SweepPace = 99;
        v.SweepDir = 99;
        v.SweepShift = 99;
        rc_AudioPlay(RC_CH1, &v);
        c = Channel(RC_CH1);
        CHECK_EQ(c.SweepPace, RC_SWEEP_PACE_MAX);
        CHECK_EQ(c.SweepDir, RC_SWEEP_DOWN);
        CHECK_EQ(c.SweepShift, RC_SWEEP_SHIFT_MAX);
        StopAll();

        GROUP("a voice that can never sound does not start");
        memset(&v, 0, sizeof v);
        v.Period = 1024;
        v.EnvDir = RC_ENV_DOWN;                 /* volume 0, going down */
        rc_AudioPlay(RC_CH1, &v);
        rc_AudioPlay(RC_CH2, &v);
        rc_AudioPlay(RC_CH4, &v);
        CHECK(!rc_AudioActive(RC_CH1));
        CHECK(!rc_AudioActive(RC_CH2));
        CHECK(!rc_AudioActive(RC_CH4));
        v.WaveLevel = RC_WAVE_100;
        rc_AudioPlay(RC_CH3, &v);               /* the wave channel has no volume */
        CHECK(rc_AudioActive(RC_CH3));
        v.EnvDir = RC_ENV_UP;                   /* rising from 0 can sound */
        v.EnvPace = 1;
        rc_AudioPlay(RC_CH1, &v);
        CHECK(rc_AudioActive(RC_CH1));
        v.EnvDir = RC_ENV_DOWN;                 /* and it stops what was playing */
        rc_AudioPlay(RC_CH1, &v);
        CHECK(!rc_AudioActive(RC_CH1));
        StopAll();

        GROUP("pitch in Hz");
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        CHECK(NearHz(Channel(RC_CH1).FrequencyHz, 128.0f));     /* 131072 / (2048 - 1024) */
        v.Period = 0;
        rc_AudioPlay(RC_CH2, &v);
        CHECK(NearHz(Channel(RC_CH2).FrequencyHz, 64.0f));
        v = Wave(RC_WAVE_100);
        rc_AudioPlay(RC_CH3, &v);
        CHECK(NearHz(Channel(RC_CH3).FrequencyHz, 64.0f));      /* 65536 / (2048 - 1024) */
        v = Noise(0, 0);
        rc_AudioPlay(RC_CH4, &v);
        CHECK(NearHz(Channel(RC_CH4).FrequencyHz, 524288.0f));  /* divisor 0 counts as 0.5 */
        v = Noise(4, 3);
        rc_AudioPlay(RC_CH4, &v);
        CHECK(NearHz(Channel(RC_CH4).FrequencyHz, 8192.0f));    /* 262144 / (4 * 2^3) */
        StopAll();

        GROUP("a note's length");
        v = Square();
        v.Length = 1;                           /* 1/256 s: 172 samples */
        rc_AudioPlay(RC_CH1, &v);
        v.Length = RC_PULSE_LENGTH_MAX;         /* 64/256 s: 11,025 samples */
        rc_AudioPlay(RC_CH2, &v);
        v = Noise(4, 4);                        /* length 0: until stopped */
        rc_AudioPlay(RC_CH4, &v);
        CHECK_EQ(Channel(RC_CH4).LengthLeft, 0);
        break;

    case 1:                                     /* 735 samples later */
        CHECK(!rc_AudioActive(RC_CH1));
        CHECK(rc_AudioActive(RC_CH2));
        c = Channel(RC_CH2);
        CHECK(c.LengthLeft > 0 && c.LengthLeft < RC_PULSE_LENGTH_MAX);
        rct_NextIn(12);
        break;

    case 2:                                     /* 9,555 samples */
        CHECK(rc_AudioActive(RC_CH2));
        rct_NextIn(4);
        break;

    case 3:                                     /* 12,495 samples */
        CHECK(!rc_AudioActive(RC_CH2));
        CHECK(rc_AudioActive(RC_CH4));
        StopAll();

        GROUP("rc_AudioPeriod changes the pitch, not the note");
        v = Square();
        v.Length = RC_PULSE_LENGTH_MAX;
        rc_AudioPlay(RC_CH1, &v);
        rct_NextIn(2);
        break;

    case 4:
        Left = Channel(RC_CH1).LengthLeft;
        CHECK(Left < RC_PULSE_LENGTH_MAX);
        rc_AudioPeriod(RC_CH1, 1500);
        c = Channel(RC_CH1);
        CHECK_EQ(c.Period, 1500);
        CHECK_EQ(c.LengthLeft, Left);           /* still counting down */
        CHECK(rc_AudioActive(RC_CH1));
        rc_AudioPeriod(RC_CH1, 9999);
        CHECK_EQ(Channel(RC_CH1).Period, RC_PERIOD_MAX);
        rc_AudioPeriod(RC_CH1, -5);
        CHECK_EQ(Channel(RC_CH1).Period, 0);
        v = Wave(RC_WAVE_100);
        rc_AudioPlay(RC_CH3, &v);
        rc_AudioPeriod(RC_CH3, 1500);
        CHECK_EQ(Channel(RC_CH3).Period, 1500);
        v = Noise(4, 4);
        rc_AudioPlay(RC_CH4, &v);
        rc_AudioPeriod(RC_CH4, 1000);           /* the noise channel has no period */
        CHECK_EQ(Channel(RC_CH4).Period, 0);
        CHECK(NearHz(Channel(RC_CH4).FrequencyHz, 262144.0f / 64.0f));
        StopAll();

        GROUP("the volume envelope");
        v = Square();
        v.EnvDir = RC_ENV_DOWN;
        v.EnvPace = 1;                          /* a step every 1/64 s: 689 samples */
        rc_AudioPlay(RC_CH1, &v);
        v.Volume = 0;
        v.EnvDir = RC_ENV_UP;
        rc_AudioPlay(RC_CH2, &v);
        v = Square();                           /* pace 0: no envelope */
        v.Volume = 9;
        v.EnvDir = RC_ENV_DOWN;
        rc_AudioPlay(RC_CH4, &v);
        break;

    case 5:                                     /* 735 samples: one step */
        CHECK_EQ(Channel(RC_CH1).Volume, RC_VOLUME_MAX - 1);
        CHECK_EQ(Channel(RC_CH2).Volume, 1);
        rct_NextIn(2);
        break;

    case 6:                                     /* 2,205 samples: three steps */
        CHECK_EQ(Channel(RC_CH1).Volume, RC_VOLUME_MAX - 3);
        CHECK_EQ(Channel(RC_CH2).Volume, 3);
        rct_NextIn(30);
        break;

    case 7:
        CHECK_EQ(Channel(RC_CH1).Volume, 0);    /* it stops at 0... */
        CHECK(rc_AudioActive(RC_CH1));          /* ...without ending the note */
        CHECK_EQ(Channel(RC_CH2).Volume, RC_VOLUME_MAX);    /* and at 15 */
        CHECK_EQ(Channel(RC_CH4).Volume, 9);
        StopAll();

        GROUP("the frequency sweep");
        v = Square();
        v.Period = RC_PERIOD_MAX;
        v.SweepPace = 1;
        v.SweepShift = 1;
        v.SweepDir = RC_SWEEP_UP;
        rc_AudioPlay(RC_CH1, &v);
        CHECK(!rc_AudioActive(RC_CH1));         /* its first step would pass 2047 */
        v.Period = 1000;
        v.SweepShift = 4;
        rc_AudioPlay(RC_CH1, &v);
        CHECK(rc_AudioActive(RC_CH1));
        break;

    case 8:
        CHECK(Channel(RC_CH1).Period > 1000);
        CHECK(rc_AudioActive(RC_CH1));
        v = Square();
        v.Period = 1000;
        v.SweepPace = 1;
        v.SweepShift = 4;
        v.SweepDir = RC_SWEEP_DOWN;
        rc_AudioPlay(RC_CH1, &v);
        break;

    case 9:
        CHECK(Channel(RC_CH1).Period < 1000);
        v = Square();
        v.Period = 1000;
        v.SweepPace = 1;
        v.SweepShift = 0;                       /* shift 0: no sweep */
        rc_AudioPlay(RC_CH1, &v);
        rct_NextIn(5);
        break;

    case 10:
        CHECK_EQ(Channel(RC_CH1).Period, 1000);
        v = Square();
        v.Period = 1000;
        v.SweepPace = 0;                        /* pace 0: no sweep */
        v.SweepShift = 4;
        rc_AudioPlay(RC_CH1, &v);
        rct_NextIn(5);
        break;

    case 11:
        CHECK_EQ(Channel(RC_CH1).Period, 1000);
        /* Sweeping up runs out of room and ends the note: 2000, 2015, 2030,
         * 2045, and the next step would pass 2047. */
        v = Square();
        v.Period = 2000;
        v.SweepPace = 1;
        v.SweepShift = 7;
        v.SweepDir = RC_SWEEP_UP;
        rc_AudioPlay(RC_CH1, &v);
        CHECK(rc_AudioActive(RC_CH1));
        rct_NextIn(10);
        break;

    case 12:
        CHECK(!rc_AudioActive(RC_CH1));
        /* rc_AudioPeriod on CH1 is where the sweep goes on from. */
        v = Square();
        v.Period = 1000;
        v.SweepPace = 7;                        /* a step every 7/128 s: 2,412 samples */
        v.SweepShift = 7;
        v.SweepDir = RC_SWEEP_DOWN;
        rc_AudioPlay(RC_CH1, &v);
        rc_AudioPeriod(RC_CH1, 1800);
        rct_NextIn(5);                          /* 3,675 samples */
        break;

    case 13:
        CHECK(Channel(RC_CH1).Period < 1800);   /* swept down from 1800, not 1000 */
        CHECK(Channel(RC_CH1).Period > 1750);
        StopAll();

        GROUP("panning");
        CHECK_EQ(Channel(RC_CH1).Pan, RC_PAN_BOTH);     /* power-on: both sides */
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        break;

    case 14:
        CHECK(rct_Peak(0) > 0);
        CHECK(rct_Peak(1) > 0);
        rc_Reset();                             /* a fresh start for the filter */
        rc_AudioPan(RC_CH1, RC_PAN_LEFT);
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        CHECK_EQ(Channel(RC_CH1).Pan, RC_PAN_LEFT);     /* playing keeps the panning */
        break;

    case 15:
        CHECK(rct_Peak(0) > 0);
        CHECK_EQ(rct_Peak(1), 0);
        rc_Reset();
        rc_AudioPan(RC_CH1, RC_PAN_RIGHT);
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        break;

    case 16:
        CHECK_EQ(rct_Peak(0), 0);
        CHECK(rct_Peak(1) > 0);
        rc_Reset();
        rc_AudioPan(RC_CH1, RC_PAN_OFF);
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        break;

    case 17:
        CHECK_EQ(rct_Peak(0), 0);
        CHECK_EQ(rct_Peak(1), 0);
        CHECK(rc_AudioActive(RC_CH1));          /* it plays, to no side */
        rc_AudioPan(RC_CH1, 99);
        CHECK_EQ(Channel(RC_CH1).Pan, RC_PAN_BOTH);
        rc_AudioPan(RC_CH1, -5);
        CHECK_EQ(Channel(RC_CH1).Pan, RC_PAN_OFF);
        rc_AudioPan(RC_AUDIO_CHANNELS, RC_PAN_LEFT);    /* no such channel */
        rc_AudioPan(-1, RC_PAN_LEFT);
        CHECK_EQ(Channel(RC_CH4).Pan, RC_PAN_BOTH);

        GROUP("master volume");
        rc_Reset();
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        break;

    case 18:
        Loud = rct_Peak(0);                     /* power-on: level 7 */
        CHECK(Loud > 0);
        CHECK(Near(rct_Peak(1), Loud));
        rc_Reset();
        rc_AudioMaster(0, 0);
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        break;

    case 19:
        Quiet = rct_Peak(0);
        CHECK(Quiet > 0);                       /* level 0 is 1/8, not silence */
        CHECK(Loud > Quiet * 7 && Loud < Quiet * 9);
        rc_Reset();
        rc_AudioMaster(99, -5);                 /* clamped to 7 and 0 */
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        break;

    case 20:
        CHECK(Near(rct_Peak(0), Loud));
        CHECK(Near(rct_Peak(1), Quiet));

        GROUP("mixing and the DC filter");
        rc_Reset();
        v = Square();
        rc_AudioPlay(RC_CH1, &v);
        break;

    case 21:
        One = rct_Peak(0);
        v = Square();
        rc_AudioPlay(RC_CH2, &v);
        break;

    case 22:
        CHECK(rct_Peak(0) > One);               /* each channel adds its share */
        rct_NextIn(30);
        break;

    case 23:
        CHECK(rct_Mean(0) > -500 && rct_Mean(0) < 500);     /* the offset is gone */

        GROUP("the wave channel");
        rc_Reset();
        rc_AudioWave(WAVE_SQUARE);
        v = Wave(RC_WAVE_MUTE);
        rc_AudioPlay(RC_CH3, &v);
        break;

    case 24:
        CHECK_EQ(rct_Peak(0), 0);               /* muted */
        rc_Reset();
        rc_AudioWave(WAVE_SQUARE);
        v = Wave(RC_WAVE_100);
        rc_AudioPlay(RC_CH3, &v);
        break;

    case 25:
        Loud = rct_Peak(0);
        CHECK(Loud > 0);
        rc_Reset();
        rc_AudioWave(WAVE_SQUARE);
        v = Wave(RC_WAVE_50);
        rc_AudioPlay(RC_CH3, &v);
        break;

    case 26:
        CHECK(rct_Peak(0) > 0);
        CHECK(rct_Peak(0) < Loud);              /* half as loud */
        /* Wave RAM takes effect at once, during the note. */
        rc_AudioWave(WAVE_SILENT);
        rc_AudioWave(NULL);                     /* ignored */
        rct_NextIn(10);
        break;

    case 27:
        CHECK(rct_Peak(0) < Loud / 10);
        CHECK(rc_AudioActive(RC_CH3));          /* the note goes on */

        GROUP("the noise channel");
        rc_Reset();
        v = Noise(4, 4);
        rc_AudioPlay(RC_CH4, &v);
        break;

    case 28:
        Loud = rct_Peak(0);
        CHECK(Loud > 0);
        rc_Reset();
        v = Noise(4, 14);                       /* shifts 14 and 15 freeze it */
        rc_AudioPlay(RC_CH4, &v);
        rct_NextIn(10);
        break;

    case 29:
        CHECK(rct_Peak(0) < Loud / 10);         /* one held level, filtered away */
        CHECK(rc_AudioActive(RC_CH4));
        break;

    default:
        return false;
    }
    return true;
}
