/* test_music.c - the music player: event timing, looping and sharing channels. */

#include "rctest.h"

static const uint8_t WaveSquare[RC_WAVE_BYTES] = {
    0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0,
    0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0 };
static const uint8_t WaveSilent[RC_WAVE_BYTES] = { 0 };

/* Six frames on CH1: play, change pitch, pan left, stop. Loops to frame 0. */
static const rc_MusicEvent TuneEvents[] = {
    { .Frame = 0, .Channel = RC_CH1, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1000, .Volume = 12, .Duty = RC_DUTY_50 } },
    { .Frame = 2, .Channel = RC_CH1, .Op = RC_MUSIC_PERIOD, .Value = 1500 },
    { .Frame = 3, .Channel = RC_CH1, .Op = RC_MUSIC_PAN, .Value = RC_PAN_LEFT },
    { .Frame = 4, .Channel = RC_CH1, .Op = RC_MUSIC_STOP },
};
static const rc_Music Tune = { TuneEvents, 4, 6, 0 };

/* The same idea without a loop, and on CH2. */
static const rc_MusicEvent OnceEvents[] = {
    { .Frame = 0, .Channel = RC_CH2, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1000, .Volume = 12, .Duty = RC_DUTY_50 } },
};
static const rc_Music Once = { OnceEvents, 1, 2, RC_MUSIC_NO_LOOP };
static const rc_Music BadLoop = { OnceEvents, 1, 2, 99 };

/* Two events on one frame, one of them for a channel that does not exist. */
static const rc_MusicEvent PairEvents[] = {
    { .Frame = 0, .Channel = RC_CH3, .Op = RC_MUSIC_WAVE, .Wave = WaveSquare },
    { .Frame = 0, .Channel = 99, .Op = RC_MUSIC_STOP },
    { .Frame = 0, .Channel = RC_CH3, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1024, .WaveLevel = RC_WAVE_100 } },
};
static const rc_Music Pair = { PairEvents, 3, 4, RC_MUSIC_NO_LOOP };

/* The same song with a silent wave, to show the wave event is what sounds. */
static const rc_MusicEvent QuietEvents[] = {
    { .Frame = 0, .Channel = RC_CH3, .Op = RC_MUSIC_WAVE, .Wave = WaveSilent },
    { .Frame = 0, .Channel = RC_CH3, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1024, .WaveLevel = RC_WAVE_100 } },
};
static const rc_Music Quiet = { QuietEvents, 2, 4, RC_MUSIC_NO_LOOP };

static const rc_Music NoData = { NULL, 5, 6, 0 };
static const rc_Music NoFrames = { TuneEvents, 4, 0, 0 };
static const rc_Music NoEvents = { NULL, 0, 6, RC_MUSIC_NO_LOOP };

static int PeakLeft(void)
{
    const int16_t *a = AUDIO();
    int i, Best = 0;
    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) {
        int v = a[i * 2];
        if (v < 0) v = -v;
        if (v > Best) Best = v;
    }
    return Best;
}

int main(void)
{
    rc_ChannelInfo c;
    rc_Voice v;
    int i;

    rc_InitHeadless();

    GROUP("events happen on their frame");
    CHECK(!rc_MusicPlaying());
    rc_MusicPlay(&Tune);
    CHECK(rc_MusicPlaying());
    CHECK(!rc_AudioActive(RC_CH1));         /* nothing has run yet */

    rc_Step();                              /* frame 0: play */
    CHECK(rc_AudioActive(RC_CH1));
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, 1000);
    CHECK_EQ(c.Volume, 12);

    rc_Step();                              /* frame 1: nothing */
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, 1000);

    rc_Step();                              /* frame 2: a new pitch */
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, 1500);
    CHECK(rc_AudioActive(RC_CH1));          /* the note was not restarted */

    rc_Step();                              /* frame 3: pan left */
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Pan, RC_PAN_LEFT);

    rc_Step();                              /* frame 4: stop */
    CHECK(!rc_AudioActive(RC_CH1));
    CHECK(rc_MusicPlaying());

    GROUP("the song loops");
    rc_Step();                              /* frame 5: the last frame */
    CHECK(rc_MusicPlaying());
    rc_Step();                              /* back to frame 0 */
    CHECK(rc_MusicPlaying());
    CHECK(rc_AudioActive(RC_CH1));
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, 1000);
    rc_MusicStop();
    CHECK(!rc_MusicPlaying());
    CHECK(!rc_AudioActive(RC_CH1));         /* its channels are silenced */
    rc_Reset();

    GROUP("a song that does not loop ends");
    rc_MusicPlay(&Once);
    rc_Step();
    CHECK(rc_AudioActive(RC_CH2));
    rc_Step();                              /* frame 1 */
    CHECK(rc_MusicPlaying());
    rc_Step();                              /* past the end */
    CHECK(!rc_MusicPlaying());
    CHECK(!rc_AudioActive(RC_CH2));
    rc_Reset();

    /* A loop frame outside the song counts as no loop. */
    rc_MusicPlay(&BadLoop);
    for (i = 0; i < 3; i++) rc_Step();
    CHECK(!rc_MusicPlaying());
    rc_Reset();

    GROUP("music and sound effects share the channels");
    memset(&v, 0, sizeof v);
    v.Period = 500;
    v.Volume = 15;
    v.Duty = RC_DUTY_50;
    rc_AudioPlay(RC_CH1, &v);               /* a sound effect on CH1 */
    rc_AudioPlay(RC_CH4, &v);               /* and one on CH4 */
    rc_MusicPlay(&Tune);
    rc_Step();
    CHANNEL(RC_CH1, c);
    CHECK_EQ(c.Period, 1000);               /* the song took CH1 over */
    CHECK(rc_AudioActive(RC_CH4));          /* CH4 is untouched */

    /* Stopping the song silences only the channels it used. */
    rc_MusicStop();
    CHECK(!rc_AudioActive(RC_CH1));
    CHECK(rc_AudioActive(RC_CH4));
    rc_Reset();

    /* Starting a song replaces the one before it. */
    rc_MusicPlay(&Tune);
    rc_Step();
    CHECK(rc_AudioActive(RC_CH1));
    rc_MusicPlay(&Once);
    CHECK(!rc_AudioActive(RC_CH1));         /* the old song let go of CH1 */
    rc_Step();
    CHECK(rc_AudioActive(RC_CH2));
    CHECK(rc_MusicPlaying());
    rc_Reset();

    GROUP("a wave event loads Wave RAM");
    rc_MusicPlay(&Pair);                    /* wave, a bad channel, then play */
    rc_Step();
    CHECK(rc_AudioActive(RC_CH3));
    CHECK(PeakLeft() > 0);
    rc_Reset();

    rc_MusicPlay(&Quiet);                   /* the same song, a flat wave */
    rc_Step();
    CHECK(rc_AudioActive(RC_CH3));
    CHECK_EQ(PeakLeft(), 0);
    rc_Reset();

    GROUP("music data that cannot play");
    rc_MusicPlay(NULL);
    CHECK(!rc_MusicPlaying());
    rc_MusicPlay(&NoData);                  /* a count of events but no events */
    CHECK(!rc_MusicPlaying());
    rc_MusicPlay(&NoFrames);                /* a song with no frames */
    CHECK(!rc_MusicPlaying());
    rc_MusicPlay(&NoEvents);                /* no events at all is a silent song */
    CHECK(rc_MusicPlaying());
    for (i = 0; i < 6; i++) rc_Step();      /* its 6 frames, the last included */
    CHECK(rc_MusicPlaying());
    rc_Step();                              /* the end is seen one frame later */
    CHECK(!rc_MusicPlaying());
    rc_MusicStop();                         /* stopping twice is harmless */
    CHECK(!rc_MusicPlaying());

    return rct_Report("music");
}
