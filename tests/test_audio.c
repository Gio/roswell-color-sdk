/* test_audio.c - the four channels: clamping, length, envelope, sweep, mixing. */

#include "rctest.h"

/* The loudest 50% square that one channel can make, about one cycle per frame. */
static rc_Voice Square(void)
{
    rc_Voice v;
    memset(&v, 0, sizeof v);
    v.Period = 1024;            /* 131072 / 1024 = 128 Hz */
    v.Volume = RC_VOLUME_MAX;
    v.Duty = RC_DUTY_50;
    return v;
}

static int Peak(int Side)
{
    const int16_t *a = AUDIO();
    int i, Best = 0;
    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) {
        int v = a[i * 2 + Side];
        if (v < 0) v = -v;
        if (v > Best) Best = v;
    }
    return Best;
}

static int Mean(int Side)
{
    const int16_t *a = AUDIO();
    long Sum = 0;
    int i;
    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) Sum += a[i * 2 + Side];
    return (int)(Sum / RC_AUDIO_FRAME_SAMPLES);
}

/* Frequencies are floats, so they are compared with a little room. */
static int NearHz(float Got, float Want)
{
    float d = Got - Want;
    if (d < 0.0f) d = -d;
    return d <= Want / 1000.0f;
}

int main(void)
{
    rc_ChannelInfo c;
    rc_Voice v;
    int Ch, i, PeakLoud, PeakQuiet, PeakOne, PeakTwo, Left;
    static const uint8_t WaveSquare[RC_WAVE_BYTES] = {
        0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0,
        0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0 };
    static const uint8_t WaveSilent[RC_WAVE_BYTES] = { 0 };

    rc_InitHeadless();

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

    CHANNEL(9, c);
    CHECK(!c.Active);
    CHECK_EQ(c.Period, 0);

    GROUP("values out of range are clamped");
    memset(&v, 0, sizeof v);
    v.Period = 9999;
    v.Length = 9999;
    v.Volume = 99;
    v.EnvDir = 99;
    v.EnvPace = 99;
    v.Duty = 99;
    rc_AudioPlay(RC_CH2, &v);
    CHANNEL(RC_CH2, c);
    CHECK_EQ(c.Period, RC_PERIOD_MAX);
    CHECK_EQ(c.LengthLeft, RC_PULSE_LENGTH_MAX);
    CHECK_EQ(c.Volume, RC_VOLUME_MAX);
    CHECK_EQ(c.EnvDir, RC_ENV_UP);
    CHECK_EQ(c.EnvPace, RC_ENV_PACE_MAX);
    CHECK_EQ(c.Duty, RC_DUTY_75);

    v.Length = 9999;
    v.WaveLevel = 99;
    rc_AudioPlay(RC_CH3, &v);
    CHANNEL(RC_CH3, c);
    CHECK_EQ(c.LengthLeft, RC_WAVE_LENGTH_MAX);     /* the wave channel is longer */
    CHECK_EQ(c.WaveLevel, RC_WAVE_25);

    memset(&v, 0, sizeof v);
    v.Volume = RC_VOLUME_MAX;
    v.NoiseWidth = 99;
    v.NoiseShift = 99;
    v.NoiseDivisor = 99;
    rc_AudioPlay(RC_CH4, &v);
    CHANNEL(RC_CH4, c);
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
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.SweepPace, RC_SWEEP_PACE_MAX);
    CHECK_EQ(c.SweepDir, RC_SWEEP_DOWN);
    CHECK_EQ(c.SweepShift, RC_SWEEP_SHIFT_MAX);
    rc_Reset();

    GROUP("a voice that can never sound does not start");
    memset(&v, 0, sizeof v);
    v.Period = 1024;
    v.Volume = 0;
    v.EnvDir = RC_ENV_DOWN;
    rc_AudioPlay(RC_CH1, &v);
    CHECK(!rc_AudioActive(RC_CH1));
    rc_AudioPlay(RC_CH2, &v);
    CHECK(!rc_AudioActive(RC_CH2));
    rc_AudioPlay(RC_CH4, &v);
    CHECK(!rc_AudioActive(RC_CH4));
    /* And it silences whatever that channel was playing. */
    rc_AudioPlay(RC_CH1, (v = Square(), &v));
    CHECK(rc_AudioActive(RC_CH1));
    memset(&v, 0, sizeof v);
    v.Period = 1024;
    rc_AudioPlay(RC_CH1, &v);
    CHECK(!rc_AudioActive(RC_CH1));
    /* The wave channel has no volume field, so it still starts. */
    memset(&v, 0, sizeof v);
    v.Period = 1024;
    v.WaveLevel = RC_WAVE_100;
    rc_AudioPlay(RC_CH3, &v);
    CHECK(rc_AudioActive(RC_CH3));
    /* Rising from zero can sound, so it starts too. */
    memset(&v, 0, sizeof v);
    v.Period = 1024;
    v.Volume = 0;
    v.EnvDir = RC_ENV_UP;
    v.EnvPace = 1;
    rc_AudioPlay(RC_CH1, &v);
    CHECK(rc_AudioActive(RC_CH1));
    rc_Reset();

    GROUP("pitch in real Hz");
    v = Square();
    v.Period = 1024;
    rc_AudioPlay(RC_CH1, &v);
    CHANNEL(RC_CH1, c);
    CHECK(NearHz(c.FrequencyHz, 128.0f));           /* 131072 / (2048 - 1024) */
    v.Period = 0;
    rc_AudioPlay(RC_CH2, &v);
    CHANNEL(RC_CH2, c);
    CHECK(NearHz(c.FrequencyHz, 64.0f));
    memset(&v, 0, sizeof v);
    v.Period = 1024;
    v.WaveLevel = RC_WAVE_100;
    rc_AudioPlay(RC_CH3, &v);
    CHANNEL(RC_CH3, c);
    CHECK(NearHz(c.FrequencyHz, 64.0f));            /* 65536 / (2048 - 1024) */
    memset(&v, 0, sizeof v);
    v.Volume = 8;
    v.NoiseDivisor = 0;
    v.NoiseShift = 0;
    rc_AudioPlay(RC_CH4, &v);
    CHANNEL(RC_CH4, c);
    CHECK(NearHz(c.FrequencyHz, 524288.0f));        /* divisor 0 counts as 0.5 */
    v.NoiseDivisor = 4;
    v.NoiseShift = 3;
    rc_AudioPlay(RC_CH4, &v);
    CHANNEL(RC_CH4, c);
    CHECK(NearHz(c.FrequencyHz, 8192.0f));          /* 262144 / (4 * 8) */
    rc_Reset();

    GROUP("rc_AudioPeriod does not restart the note");
    v = Square();
    v.Length = RC_PULSE_LENGTH_MAX;
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    rc_Step();
    CHANNEL(RC_CH1, c);
    Left = c.LengthLeft;
    CHECK(Left < RC_PULSE_LENGTH_MAX);
    rc_AudioPeriod(RC_CH1, 1500);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, 1500);
    CHECK_EQ(c.LengthLeft, Left);               /* the note kept counting down */
    CHECK(rc_AudioActive(RC_CH1));
    rc_AudioPeriod(RC_CH1, 9999);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, RC_PERIOD_MAX);
    rc_AudioPeriod(RC_CH1, -5);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, 0);
    /* The noise channel has no period to change. */
    memset(&v, 0, sizeof v);
    v.Volume = 8;
    rc_AudioPlay(RC_CH4, &v);
    rc_AudioPeriod(RC_CH4, 1000);
    CHANNEL(RC_CH4, c);
    CHECK_EQ(c.Period, 0);
    rc_Reset();

    GROUP("length stops the note");
    v = Square();
    v.Length = 1;                               /* 1/256 s, under one frame */
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    CHECK(!rc_AudioActive(RC_CH1));

    v.Length = RC_PULSE_LENGTH_MAX;             /* 64/256 s = 11,025 samples */
    rc_AudioPlay(RC_CH1, &v);
    for (i = 0; i < 14; i++) rc_Step();         /* 10,290 samples */
    CHECK(rc_AudioActive(RC_CH1));
    rc_Step();                                  /* 11,025 samples */
    CHECK(!rc_AudioActive(RC_CH1));
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.LengthLeft, 0);

    v.Length = 0;                               /* until stopped */
    rc_AudioPlay(RC_CH1, &v);
    for (i = 0; i < 30; i++) rc_Step();
    CHECK(rc_AudioActive(RC_CH1));
    rc_Reset();

    GROUP("the volume envelope");
    v = Square();
    v.EnvDir = RC_ENV_DOWN;
    v.EnvPace = 1;                              /* a step every 1/64 s */
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Volume, RC_VOLUME_MAX - 1);
    rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Volume, RC_VOLUME_MAX - 2);
    for (i = 0; i < 40; i++) rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Volume, 0);                      /* it stops at 0 */
    CHECK(rc_AudioActive(RC_CH1));              /* without ending the note */

    v = Square();
    v.Volume = 0;
    v.EnvDir = RC_ENV_UP;
    v.EnvPace = 1;
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Volume, 1);
    for (i = 0; i < 40; i++) rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Volume, RC_VOLUME_MAX);          /* and at 15 */

    v = Square();
    v.EnvPace = 0;                              /* no envelope at all */
    rc_AudioPlay(RC_CH1, &v);
    for (i = 0; i < 10; i++) rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Volume, RC_VOLUME_MAX);
    rc_Reset();

    GROUP("the frequency sweep");
    v = Square();
    v.Period = RC_PERIOD_MAX;
    v.SweepPace = 1;
    v.SweepShift = 1;
    v.SweepDir = RC_SWEEP_UP;
    rc_AudioPlay(RC_CH1, &v);
    CHECK(!rc_AudioActive(RC_CH1));             /* the first step would overflow */

    v.Period = 1000;
    v.SweepShift = 4;
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK(c.Period > 1000);
    CHECK(rc_AudioActive(RC_CH1));

    v.SweepDir = RC_SWEEP_DOWN;
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK(c.Period < 1000);

    v.SweepShift = 0;                           /* shift 0 means no sweep */
    rc_AudioPlay(RC_CH1, &v);
    for (i = 0; i < 5; i++) rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, 1000);

    /* A sweep up runs out of room and ends the note. */
    v.Period = 2000;
    v.SweepDir = RC_SWEEP_UP;
    v.SweepPace = 1;
    v.SweepShift = 7;
    rc_AudioPlay(RC_CH1, &v);
    for (i = 0; i < 10 && rc_AudioActive(RC_CH1); i++) rc_Step();
    CHECK(!rc_AudioActive(RC_CH1));
    rc_Reset();

    GROUP("panning");
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Pan, RC_PAN_BOTH);               /* both sides by default */
    v = Square();
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    CHECK(Peak(0) > 0);
    CHECK(Peak(1) > 0);

    rc_Reset();
    rc_AudioPan(RC_CH1, RC_PAN_LEFT);
    v = Square();
    rc_AudioPlay(RC_CH1, &v);                   /* playing keeps the panning */
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Pan, RC_PAN_LEFT);
    rc_Step();
    CHECK(Peak(0) > 0);
    CHECK_EQ(Peak(1), 0);

    rc_Reset();
    rc_AudioPan(RC_CH1, RC_PAN_OFF);
    rc_AudioPlay(RC_CH1, (v = Square(), &v));
    rc_Step();
    CHECK_EQ(Peak(0), 0);
    CHECK_EQ(Peak(1), 0);
    rc_AudioPan(RC_CH1, 99);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Pan, RC_PAN_BOTH);
    rc_AudioPan(RC_CH1, -5);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Pan, RC_PAN_OFF);
    rc_Reset();

    GROUP("master volume");
    v = Square();
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    PeakLoud = Peak(0);
    rc_Reset();
    rc_AudioMaster(0, 0);
    rc_AudioPlay(RC_CH1, (v = Square(), &v));
    rc_Step();
    PeakQuiet = Peak(0);
    CHECK(PeakQuiet > 0);                       /* level 0 is 1/8, not silence */
    CHECK(PeakLoud > PeakQuiet * 3);
    rc_Reset();

    GROUP("mixing and the DC filter");
    v = Square();
    rc_AudioPlay(RC_CH1, &v);
    rc_Step();
    PeakOne = Peak(0);
    rc_AudioPlay(RC_CH2, &v);
    rc_Step();
    PeakTwo = Peak(0);
    CHECK(PeakTwo > PeakOne);                   /* each channel adds its share */

    /* After a few frames the constant offset is gone. */
    for (i = 0; i < 30; i++) rc_Step();
    CHECK(Mean(0) < 500 && Mean(0) > -500);
    rc_Reset();

    GROUP("the wave channel");
    rc_AudioWave(WaveSquare);
    memset(&v, 0, sizeof v);
    v.Period = 1024;
    v.WaveLevel = RC_WAVE_MUTE;
    rc_AudioPlay(RC_CH3, &v);
    rc_Step();
    CHECK_EQ(Peak(0), 0);                       /* muted makes no sound */

    v.WaveLevel = RC_WAVE_100;
    rc_AudioPlay(RC_CH3, &v);
    rc_Step();
    PeakLoud = Peak(0);
    CHECK(PeakLoud > 0);

    v.WaveLevel = RC_WAVE_50;
    rc_AudioPlay(RC_CH3, &v);
    rc_Step();
    CHECK(Peak(0) > 0);
    CHECK(Peak(0) < PeakLoud);                  /* half as loud */

    /* Wave RAM takes effect during a note. */
    v.WaveLevel = RC_WAVE_100;
    rc_AudioPlay(RC_CH3, &v);
    rc_Step();
    CHECK(Peak(0) > 0);
    rc_AudioWave(WaveSilent);
    for (i = 0; i < 5; i++) rc_Step();
    CHECK_EQ(Peak(0), 0);
    CHECK(rc_AudioActive(RC_CH3));              /* the note is still running */
    rc_AudioWave(NULL);                         /* ignored, and keeps the note */
    CHECK(rc_AudioActive(RC_CH3));
    rc_Reset();

    GROUP("the noise channel");
    memset(&v, 0, sizeof v);
    v.Volume = RC_VOLUME_MAX;
    v.NoiseDivisor = 4;
    v.NoiseShift = 4;
    rc_AudioPlay(RC_CH4, &v);
    rc_Step();
    CHECK(Peak(0) > 0);
    /* Shifts 14 and 15 freeze the generator, so it holds one level. */
    v.NoiseShift = 14;
    rc_AudioPlay(RC_CH4, &v);
    for (i = 0; i < 10; i++) rc_Step();
    CHECK(Peak(0) < 500);                       /* a frozen level is filtered out */
    CHECK(rc_AudioActive(RC_CH4));

    return rct_Report("audio");
}
