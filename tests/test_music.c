/* test_music.c - the music player: event timing, looping and sharing channels. */

#include "rctest.h"

static const uint8_t wave_square[RC_WAVE_BYTES] = {
    0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0,
    0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0 };
static const uint8_t wave_silent[RC_WAVE_BYTES] = { 0 };

/* Six frames on CH1: play, change pitch, pan left, stop. Loops to frame 0. */
static const rc_music_event tune_events[] = {
    { .frame = 0, .channel = RC_CH1, .op = RC_MUSIC_PLAY,
      .voice = { .period = 1000, .volume = 12, .duty = RC_DUTY_50 } },
    { .frame = 2, .channel = RC_CH1, .op = RC_MUSIC_PERIOD, .value = 1500 },
    { .frame = 3, .channel = RC_CH1, .op = RC_MUSIC_PAN, .value = RC_PAN_LEFT },
    { .frame = 4, .channel = RC_CH1, .op = RC_MUSIC_STOP },
};
static const rc_music tune = { tune_events, 4, 6, 0 };

/* The same idea without a loop, and on CH2. */
static const rc_music_event once_events[] = {
    { .frame = 0, .channel = RC_CH2, .op = RC_MUSIC_PLAY,
      .voice = { .period = 1000, .volume = 12, .duty = RC_DUTY_50 } },
};
static const rc_music once = { once_events, 1, 2, RC_MUSIC_NO_LOOP };
static const rc_music bad_loop = { once_events, 1, 2, 99 };

/* Two events on one frame, one of them for a channel that does not exist. */
static const rc_music_event pair_events[] = {
    { .frame = 0, .channel = RC_CH3, .op = RC_MUSIC_WAVE, .wave = wave_square },
    { .frame = 0, .channel = 99, .op = RC_MUSIC_STOP },
    { .frame = 0, .channel = RC_CH3, .op = RC_MUSIC_PLAY,
      .voice = { .period = 1024, .wave_level = RC_WAVE_100 } },
};
static const rc_music pair = { pair_events, 3, 4, RC_MUSIC_NO_LOOP };

/* The same song with a silent wave, to show the wave event is what sounds. */
static const rc_music_event quiet_events[] = {
    { .frame = 0, .channel = RC_CH3, .op = RC_MUSIC_WAVE, .wave = wave_silent },
    { .frame = 0, .channel = RC_CH3, .op = RC_MUSIC_PLAY,
      .voice = { .period = 1024, .wave_level = RC_WAVE_100 } },
};
static const rc_music quiet = { quiet_events, 2, 4, RC_MUSIC_NO_LOOP };

static const rc_music no_data = { NULL, 5, 6, 0 };
static const rc_music no_frames = { tune_events, 4, 0, 0 };
static const rc_music no_events = { NULL, 0, 6, RC_MUSIC_NO_LOOP };

static int peak_left(void)
{
    const int16_t *a = AUDIO();
    int i, best = 0;
    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) {
        int v = a[i * 2];
        if (v < 0) v = -v;
        if (v > best) best = v;
    }
    return best;
}

int main(void)
{
    rc_channel_info c;
    rc_voice v;
    int i;

    rc_init_headless();

    GROUP("events happen on their frame");
    CHECK(!rc_music_playing());
    rc_music_play(&tune);
    CHECK(rc_music_playing());
    CHECK(!rc_audio_active(RC_CH1));        /* nothing has run yet */

    rc_step();                              /* frame 0: play */
    CHECK(rc_audio_active(RC_CH1));
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, 1000);
    CHECK_EQ(c.volume, 12);

    rc_step();                              /* frame 1: nothing */
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, 1000);

    rc_step();                              /* frame 2: a new pitch */
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, 1500);
    CHECK(rc_audio_active(RC_CH1));         /* the note was not restarted */

    rc_step();                              /* frame 3: pan left */
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.pan, RC_PAN_LEFT);

    rc_step();                              /* frame 4: stop */
    CHECK(!rc_audio_active(RC_CH1));
    CHECK(rc_music_playing());

    GROUP("the song loops");
    rc_step();                              /* frame 5: the last frame */
    CHECK(rc_music_playing());
    rc_step();                              /* back to frame 0 */
    CHECK(rc_music_playing());
    CHECK(rc_audio_active(RC_CH1));
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, 1000);
    rc_music_stop();
    CHECK(!rc_music_playing());
    CHECK(!rc_audio_active(RC_CH1));        /* its channels are silenced */
    rc_reset();

    GROUP("a song that does not loop ends");
    rc_music_play(&once);
    rc_step();
    CHECK(rc_audio_active(RC_CH2));
    rc_step();                              /* frame 1 */
    CHECK(rc_music_playing());
    rc_step();                              /* past the end */
    CHECK(!rc_music_playing());
    CHECK(!rc_audio_active(RC_CH2));
    rc_reset();

    /* A loop frame outside the song counts as no loop. */
    rc_music_play(&bad_loop);
    for (i = 0; i < 3; i++) rc_step();
    CHECK(!rc_music_playing());
    rc_reset();

    GROUP("music and sound effects share the channels");
    memset(&v, 0, sizeof v);
    v.period = 500;
    v.volume = 15;
    v.duty = RC_DUTY_50;
    rc_audio_play(RC_CH1, &v);              /* a sound effect on CH1 */
    rc_audio_play(RC_CH4, &v);              /* and one on CH4 */
    rc_music_play(&tune);
    rc_step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.period, 1000);               /* the song took CH1 over */
    CHECK(rc_audio_active(RC_CH4));         /* CH4 is untouched */

    /* Stopping the song silences only the channels it used. */
    rc_music_stop();
    CHECK(!rc_audio_active(RC_CH1));
    CHECK(rc_audio_active(RC_CH4));
    rc_reset();

    /* Starting a song replaces the one before it. */
    rc_music_play(&tune);
    rc_step();
    CHECK(rc_audio_active(RC_CH1));
    rc_music_play(&once);
    CHECK(!rc_audio_active(RC_CH1));        /* the old song let go of CH1 */
    rc_step();
    CHECK(rc_audio_active(RC_CH2));
    CHECK(rc_music_playing());
    rc_reset();

    GROUP("a wave event loads Wave RAM");
    rc_music_play(&pair);                   /* wave, a bad channel, then play */
    rc_step();
    CHECK(rc_audio_active(RC_CH3));
    CHECK(peak_left() > 0);
    rc_reset();

    rc_music_play(&quiet);                  /* the same song, a flat wave */
    rc_step();
    CHECK(rc_audio_active(RC_CH3));
    CHECK_EQ(peak_left(), 0);
    rc_reset();

    GROUP("music data that cannot play");
    rc_music_play(NULL);
    CHECK(!rc_music_playing());
    rc_music_play(&no_data);                /* a count of events but no events */
    CHECK(!rc_music_playing());
    rc_music_play(&no_frames);              /* a song with no frames */
    CHECK(!rc_music_playing());
    rc_music_play(&no_events);              /* no events at all is a silent song */
    CHECK(rc_music_playing());
    for (i = 0; i < 6; i++) rc_step();      /* its 6 frames, the last included */
    CHECK(rc_music_playing());
    rc_step();                              /* the end is seen one frame later */
    CHECK(!rc_music_playing());
    rc_music_stop();                        /* stopping twice is harmless */
    CHECK(!rc_music_playing());

    return rct_report("music");
}
