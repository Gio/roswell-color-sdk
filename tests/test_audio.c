/* test_audio.c - the four channels: clamping, length, envelope, sweep, mixing. */

#include "rctest.h"

/* The loudest 50% square that one channel can make, about one cycle per frame. */
static rc_voice square(void)
{
    rc_voice v;
    memset(&v, 0, sizeof v);
    v.period = 1024;            /* 131072 / 1024 = 128 Hz */
    v.volume = RC_VOLUME_MAX;
    v.duty = RC_DUTY_50;
    return v;
}

static int peak(int side)
{
    const int16_t *a = AUDIO();
    int i, best = 0;
    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) {
        int v = a[i * 2 + side];
        if (v < 0) v = -v;
        if (v > best) best = v;
    }
    return best;
}

static int mean(int side)
{
    const int16_t *a = AUDIO();
    long sum = 0;
    int i;
    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) sum += a[i * 2 + side];
    return (int)(sum / RC_AUDIO_FRAME_SAMPLES);
}

/* Frequencies are floats, so they are compared with a little room. */
static int near_hz(float got, float want)
{
    float d = got - want;
    if (d < 0.0f) d = -d;
    return d <= want / 1000.0f;
}

int main(void)
{
    rc_channel_info c;
    rc_voice v;
    int ch, i, peak_loud, peak_quiet, peak_one, peak_two, left;
    static const uint8_t wave_square[RC_WAVE_BYTES] = {
        0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0,
        0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0 };
    static const uint8_t wave_silent[RC_WAVE_BYTES] = { 0 };

    rc_init_headless();

    GROUP("playing and stopping");
    for (ch = RC_CH1; ch <= RC_CH4; ch++) CHECK(!rc_audio_active(ch));
    CHECK(!rc_audio_active(-1));
    CHECK(!rc_audio_active(RC_AUDIO_CHANNELS));

    v = square();
    rc_audio_play(RC_CH1, &v);
    CHECK(rc_audio_active(RC_CH1));
    CHECK(!rc_audio_active(RC_CH2));
    rc_audio_stop(RC_CH1);
    CHECK(!rc_audio_active(RC_CH1));

    CHANNEL(9, c);
    CHECK(!c.active);
    CHECK_EQ(c.period, 0);

    GROUP("values out of range are clamped");
    memset(&v, 0, sizeof v);
    v.period = 9999;
    v.length = 9999;
    v.volume = 99;
    v.env_dir = 99;
    v.env_pace = 99;
    v.duty = 99;
    rc_audio_play(RC_CH2, &v);
    CHANNEL(RC_CH2, c);
    CHECK_EQ(c.period, RC_PERIOD_MAX);
    CHECK_EQ(c.length_left, RC_PULSE_LENGTH_MAX);
    CHECK_EQ(c.volume, RC_VOLUME_MAX);
    CHECK_EQ(c.env_dir, RC_ENV_UP);
    CHECK_EQ(c.env_pace, RC_ENV_PACE_MAX);
    CHECK_EQ(c.duty, RC_DUTY_75);

    v.length = 9999;
    v.wave_level = 99;
    rc_audio_play(RC_CH3, &v);
    CHANNEL(RC_CH3, c);
    CHECK_EQ(c.length_left, RC_WAVE_LENGTH_MAX);    /* the wave channel is longer */
    CHECK_EQ(c.wave_level, RC_WAVE_25);

    memset(&v, 0, sizeof v);
    v.volume = RC_VOLUME_MAX;
    v.noise_width = 99;
    v.noise_shift = 99;
    v.noise_divisor = 99;
    rc_audio_play(RC_CH4, &v);
    CHANNEL(RC_CH4, c);
    CHECK_EQ(c.noise_width, RC_NOISE_7BIT);
    CHECK_EQ(c.noise_shift, RC_NOISE_SHIFT_MAX);
    CHECK_EQ(c.noise_divisor, RC_NOISE_DIVISOR_MAX);

    memset(&v, 0, sizeof v);
    v.period = 100;
    v.volume = 8;
    v.sweep_pace = 99;
    v.sweep_dir = 99;
    v.sweep_shift = 99;
    rc_audio_play(RC_CH1, &v);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.sweep_pace, RC_SWEEP_PACE_MAX);
    CHECK_EQ(c.sweep_dir, RC_SWEEP_DOWN);
    CHECK_EQ(c.sweep_shift, RC_SWEEP_SHIFT_MAX);
    rc_reset();

    GROUP("a voice that can never sound does not start");
    memset(&v, 0, sizeof v);
    v.period = 1024;
    v.volume = 0;
    v.env_dir = RC_ENV_DOWN;
    rc_audio_play(RC_CH1, &v);
    CHECK(!rc_audio_active(RC_CH1));
    rc_audio_play(RC_CH2, &v);
    CHECK(!rc_audio_active(RC_CH2));
    rc_audio_play(RC_CH4, &v);
    CHECK(!rc_audio_active(RC_CH4));
    /* And it silences whatever that channel was playing. */
    rc_audio_play(RC_CH1, (v = square(), &v));
    CHECK(rc_audio_active(RC_CH1));
    memset(&v, 0, sizeof v);
    v.period = 1024;
    rc_audio_play(RC_CH1, &v);
    CHECK(!rc_audio_active(RC_CH1));
    /* The wave channel has no volume field, so it still starts. */
    memset(&v, 0, sizeof v);
    v.period = 1024;
    v.wave_level = RC_WAVE_100;
    rc_audio_play(RC_CH3, &v);
    CHECK(rc_audio_active(RC_CH3));
    /* Rising from zero can sound, so it starts too. */
    memset(&v, 0, sizeof v);
    v.period = 1024;
    v.volume = 0;
    v.env_dir = RC_ENV_UP;
    v.env_pace = 1;
    rc_audio_play(RC_CH1, &v);
    CHECK(rc_audio_active(RC_CH1));
    rc_reset();

    GROUP("pitch in real Hz");
    v = square();
    v.period = 1024;
    rc_audio_play(RC_CH1, &v);
    CHANNEL(RC_CH1, c);
    CHECK(near_hz(c.frequency_hz, 128.0f));         /* 131072 / (2048 - 1024) */
    v.period = 0;
    rc_audio_play(RC_CH2, &v);
    CHANNEL(RC_CH2, c);
    CHECK(near_hz(c.frequency_hz, 64.0f));
    memset(&v, 0, sizeof v);
    v.period = 1024;
    v.wave_level = RC_WAVE_100;
    rc_audio_play(RC_CH3, &v);
    CHANNEL(RC_CH3, c);
    CHECK(near_hz(c.frequency_hz, 64.0f));          /* 65536 / (2048 - 1024) */
    memset(&v, 0, sizeof v);
    v.volume = 8;
    v.noise_divisor = 0;
    v.noise_shift = 0;
    rc_audio_play(RC_CH4, &v);
    CHANNEL(RC_CH4, c);
    CHECK(near_hz(c.frequency_hz, 524288.0f));      /* divisor 0 counts as 0.5 */
    v.noise_divisor = 4;
    v.noise_shift = 3;
    rc_audio_play(RC_CH4, &v);
    CHANNEL(RC_CH4, c);
    CHECK(near_hz(c.frequency_hz, 8192.0f));        /* 262144 / (4 * 8) */
    rc_reset();

    GROUP("rc_audio_period does not restart the note");
    v = square();
    v.length = RC_PULSE_LENGTH_MAX;
    rc_audio_play(RC_CH1, &v);
    rc_step();
    rc_step();
    CHANNEL(RC_CH1, c);
    left = c.length_left;
    CHECK(left < RC_PULSE_LENGTH_MAX);
    rc_audio_period(RC_CH1, 1500);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, 1500);
    CHECK_EQ(c.length_left, left);              /* the note kept counting down */
    CHECK(rc_audio_active(RC_CH1));
    rc_audio_period(RC_CH1, 9999);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, RC_PERIOD_MAX);
    rc_audio_period(RC_CH1, -5);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, 0);
    /* The noise channel has no period to change. */
    memset(&v, 0, sizeof v);
    v.volume = 8;
    rc_audio_play(RC_CH4, &v);
    rc_audio_period(RC_CH4, 1000);
    CHANNEL(RC_CH4, c);
    CHECK_EQ(c.period, 0);
    rc_reset();

    GROUP("length stops the note");
    v = square();
    v.length = 1;                               /* 1/256 s, under one frame */
    rc_audio_play(RC_CH1, &v);
    rc_step();
    CHECK(!rc_audio_active(RC_CH1));

    v.length = RC_PULSE_LENGTH_MAX;             /* 64/256 s = 11,025 samples */
    rc_audio_play(RC_CH1, &v);
    for (i = 0; i < 14; i++) rc_step();         /* 10,290 samples */
    CHECK(rc_audio_active(RC_CH1));
    rc_step();                                  /* 11,025 samples */
    CHECK(!rc_audio_active(RC_CH1));
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.length_left, 0);

    v.length = 0;                               /* until stopped */
    rc_audio_play(RC_CH1, &v);
    for (i = 0; i < 30; i++) rc_step();
    CHECK(rc_audio_active(RC_CH1));
    rc_reset();

    GROUP("the volume envelope");
    v = square();
    v.env_dir = RC_ENV_DOWN;
    v.env_pace = 1;                             /* a step every 1/64 s */
    rc_audio_play(RC_CH1, &v);
    rc_step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.volume, RC_VOLUME_MAX - 1);
    rc_step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.volume, RC_VOLUME_MAX - 2);
    for (i = 0; i < 40; i++) rc_step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.volume, 0);                      /* it stops at 0 */
    CHECK(rc_audio_active(RC_CH1));             /* without ending the note */

    v = square();
    v.volume = 0;
    v.env_dir = RC_ENV_UP;
    v.env_pace = 1;
    rc_audio_play(RC_CH1, &v);
    rc_step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.volume, 1);
    for (i = 0; i < 40; i++) rc_step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.volume, RC_VOLUME_MAX);          /* and at 15 */

    v = square();
    v.env_pace = 0;                             /* no envelope at all */
    rc_audio_play(RC_CH1, &v);
    for (i = 0; i < 10; i++) rc_step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.volume, RC_VOLUME_MAX);
    rc_reset();

    GROUP("the frequency sweep");
    v = square();
    v.period = RC_PERIOD_MAX;
    v.sweep_pace = 1;
    v.sweep_shift = 1;
    v.sweep_dir = RC_SWEEP_UP;
    rc_audio_play(RC_CH1, &v);
    CHECK(!rc_audio_active(RC_CH1));            /* the first step would overflow */

    v.period = 1000;
    v.sweep_shift = 4;
    rc_audio_play(RC_CH1, &v);
    rc_step();
    CHANNEL(RC_CH1, c);
    CHECK(c.period > 1000);
    CHECK(rc_audio_active(RC_CH1));

    v.sweep_dir = RC_SWEEP_DOWN;
    rc_audio_play(RC_CH1, &v);
    rc_step();
    CHANNEL(RC_CH1, c);
    CHECK(c.period < 1000);

    v.sweep_shift = 0;                          /* shift 0 means no sweep */
    rc_audio_play(RC_CH1, &v);
    for (i = 0; i < 5; i++) rc_step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, 1000);

    /* A sweep up runs out of room and ends the note. */
    v.period = 2000;
    v.sweep_dir = RC_SWEEP_UP;
    v.sweep_pace = 1;
    v.sweep_shift = 7;
    rc_audio_play(RC_CH1, &v);
    for (i = 0; i < 10 && rc_audio_active(RC_CH1); i++) rc_step();
    CHECK(!rc_audio_active(RC_CH1));
    rc_reset();

    GROUP("panning");
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.pan, RC_PAN_BOTH);               /* both sides by default */
    v = square();
    rc_audio_play(RC_CH1, &v);
    rc_step();
    CHECK(peak(0) > 0);
    CHECK(peak(1) > 0);

    rc_reset();
    rc_audio_pan(RC_CH1, RC_PAN_LEFT);
    v = square();
    rc_audio_play(RC_CH1, &v);                  /* playing keeps the panning */
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.pan, RC_PAN_LEFT);
    rc_step();
    CHECK(peak(0) > 0);
    CHECK_EQ(peak(1), 0);

    rc_reset();
    rc_audio_pan(RC_CH1, RC_PAN_OFF);
    rc_audio_play(RC_CH1, (v = square(), &v));
    rc_step();
    CHECK_EQ(peak(0), 0);
    CHECK_EQ(peak(1), 0);
    rc_audio_pan(RC_CH1, 99);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.pan, RC_PAN_BOTH);
    rc_audio_pan(RC_CH1, -5);
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.pan, RC_PAN_OFF);
    rc_reset();

    GROUP("master volume");
    v = square();
    rc_audio_play(RC_CH1, &v);
    rc_step();
    peak_loud = peak(0);
    rc_reset();
    rc_audio_master(0, 0);
    rc_audio_play(RC_CH1, (v = square(), &v));
    rc_step();
    peak_quiet = peak(0);
    CHECK(peak_quiet > 0);                      /* level 0 is 1/8, not silence */
    CHECK(peak_loud > peak_quiet * 3);
    rc_reset();

    GROUP("mixing and the DC filter");
    v = square();
    rc_audio_play(RC_CH1, &v);
    rc_step();
    peak_one = peak(0);
    rc_audio_play(RC_CH2, &v);
    rc_step();
    peak_two = peak(0);
    CHECK(peak_two > peak_one);                 /* each channel adds its share */

    /* After a few frames the constant offset is gone. */
    for (i = 0; i < 30; i++) rc_step();
    CHECK(mean(0) < 500 && mean(0) > -500);
    rc_reset();

    GROUP("the wave channel");
    rc_audio_wave(wave_square);
    memset(&v, 0, sizeof v);
    v.period = 1024;
    v.wave_level = RC_WAVE_MUTE;
    rc_audio_play(RC_CH3, &v);
    rc_step();
    CHECK_EQ(peak(0), 0);                       /* muted makes no sound */

    v.wave_level = RC_WAVE_100;
    rc_audio_play(RC_CH3, &v);
    rc_step();
    peak_loud = peak(0);
    CHECK(peak_loud > 0);

    v.wave_level = RC_WAVE_50;
    rc_audio_play(RC_CH3, &v);
    rc_step();
    CHECK(peak(0) > 0);
    CHECK(peak(0) < peak_loud);                 /* half as loud */

    /* Wave RAM takes effect during a note. */
    v.wave_level = RC_WAVE_100;
    rc_audio_play(RC_CH3, &v);
    rc_step();
    CHECK(peak(0) > 0);
    rc_audio_wave(wave_silent);
    for (i = 0; i < 5; i++) rc_step();
    CHECK_EQ(peak(0), 0);
    CHECK(rc_audio_active(RC_CH3));             /* the note is still running */
    rc_audio_wave(NULL);                        /* ignored, and keeps the note */
    CHECK(rc_audio_active(RC_CH3));
    rc_reset();

    GROUP("the noise channel");
    memset(&v, 0, sizeof v);
    v.volume = RC_VOLUME_MAX;
    v.noise_divisor = 4;
    v.noise_shift = 4;
    rc_audio_play(RC_CH4, &v);
    rc_step();
    CHECK(peak(0) > 0);
    /* Shifts 14 and 15 freeze the generator, so it holds one level. */
    v.noise_shift = 14;
    rc_audio_play(RC_CH4, &v);
    for (i = 0; i < 10; i++) rc_step();
    CHECK(peak(0) < 500);                       /* a frozen level is filtered out */
    CHECK(rc_audio_active(RC_CH4));

    return rct_report("audio");
}
