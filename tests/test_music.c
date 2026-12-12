/* test_music.c - the music player: each event on its frame, looping and ending,
 * sharing the channels with sound effects, replacing a song, the wave event,
 * and a song without events. See USAGE.md sections 10 and 12.
 *
 * Music advances once per frame, after the frame function, so a song started in
 * one step has its frame f done by the step f + 1 frames later. */

#include "rctest.h"

static const uint8_t WAVE_SQUARE[RC_WAVE_BYTES] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
static const uint8_t WAVE_FLAT[RC_WAVE_BYTES] = {
    0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88,
    0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88 };

/* Six frames on CH1: play, a new pitch, pan left, stop. It loops to frame 0. */
static const rc_MusicEvent TUNE_EVENTS[] = {
    { .Frame = 0, .Channel = RC_CH1, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1000, .Volume = 12, .Duty = RC_DUTY_50 } },
    { .Frame = 2, .Channel = RC_CH1, .Op = RC_MUSIC_PERIOD, .Value = 1500 },
    { .Frame = 3, .Channel = RC_CH1, .Op = RC_MUSIC_PAN, .Value = RC_PAN_LEFT },
    { .Frame = 4, .Channel = RC_CH1, .Op = RC_MUSIC_STOP },
};
static const rc_Music TUNE = { TUNE_EVENTS, 4, 6, 0 };

/* Two frames on CH2, once. */
static const rc_MusicEvent ONCE_EVENTS[] = {
    { .Frame = 0, .Channel = RC_CH2, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1000, .Volume = 12, .Duty = RC_DUTY_50 } },
};
static const rc_Music ONCE = { ONCE_EVENTS, 1, 2, RC_MUSIC_NO_LOOP };

/* A wave, an event for a channel that does not exist, and a note on CH3, all on
 * frame 0 of a second-long song. The wave event ignores its channel. */
static const rc_MusicEvent SQUARE_EVENTS[] = {
    { .Frame = 0, .Channel = 99, .Op = RC_MUSIC_WAVE, .Wave = WAVE_SQUARE },
    { .Frame = 0, .Channel = 99, .Op = RC_MUSIC_STOP },
    { .Frame = 0, .Channel = RC_CH3, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1024, .WaveLevel = RC_WAVE_100 } },
};
static const rc_Music SQUARE_SONG = { SQUARE_EVENTS, 3, 60, RC_MUSIC_NO_LOOP };

/* The same with a flat wave, which the DC filter takes away. */
static const rc_MusicEvent FLAT_EVENTS[] = {
    { .Frame = 0, .Channel = RC_CH3, .Op = RC_MUSIC_WAVE, .Wave = WAVE_FLAT },
    { .Frame = 0, .Channel = RC_CH3, .Op = RC_MUSIC_PLAY,
      .Voice = { .Period = 1024, .WaveLevel = RC_WAVE_100 } },
};
static const rc_Music FLAT_SONG = { FLAT_EVENTS, 2, 60, RC_MUSIC_NO_LOOP };

/* Six silent frames. */
static const rc_Music SILENT = { NULL, 0, 6, RC_MUSIC_NO_LOOP };

static rc_ChannelInfo Channel(int Ch)
{
    rc_ChannelInfo c;
    rc_DebugChannel(Ch, &c);
    return c;
}

bool test_Music(int Step)
{
    static int Loud;
    rc_Voice v;

    switch (Step) {
    case 0:
        GROUP("each event on its frame");
        CHECK(!rc_MusicPlaying());              /* power-on: no song */
        rc_MusicPlay(&TUNE);
        CHECK(rc_MusicPlaying());
        CHECK(!rc_AudioActive(RC_CH1));         /* nothing has run yet */
        break;

    case 1:                                     /* frame 0: play */
        CHECK(rc_AudioActive(RC_CH1));
        CHECK_EQ(Channel(RC_CH1).Period, 1000);
        CHECK_EQ(Channel(RC_CH1).Volume, 12);
        break;

    case 2:                                     /* frame 1: nothing */
        CHECK_EQ(Channel(RC_CH1).Period, 1000);
        CHECK_EQ(Channel(RC_CH1).Pan, RC_PAN_BOTH);
        break;

    case 3:                                     /* frame 2: a new pitch */
        CHECK_EQ(Channel(RC_CH1).Period, 1500);
        CHECK(rc_AudioActive(RC_CH1));
        break;

    case 4:                                     /* frame 3: pan left */
        CHECK_EQ(Channel(RC_CH1).Pan, RC_PAN_LEFT);
        CHECK_EQ(Channel(RC_CH1).Period, 1500);
        break;

    case 5:                                     /* frame 4: stop */
        CHECK(!rc_AudioActive(RC_CH1));
        CHECK(rc_MusicPlaying());
        break;

    case 6:                                     /* frame 5: the last */
        CHECK(!rc_AudioActive(RC_CH1));
        CHECK(rc_MusicPlaying());

        GROUP("a song loops");
        break;

    case 7:                                     /* frame 0 again */
        CHECK(rc_MusicPlaying());
        CHECK(rc_AudioActive(RC_CH1));
        CHECK_EQ(Channel(RC_CH1).Period, 1000);
        rc_MusicStop();
        CHECK(!rc_MusicPlaying());
        CHECK(!rc_AudioActive(RC_CH1));         /* the channels it used are silenced */
        rc_MusicStop();                         /* twice is harmless */
        CHECK(!rc_MusicPlaying());

        GROUP("a song that does not loop ends");
        rc_MusicPlay(&ONCE);
        break;

    case 8:
        CHECK(rc_MusicPlaying());
        CHECK(rc_AudioActive(RC_CH2));
        rct_NextIn(3);
        break;

    case 9:
        CHECK(!rc_MusicPlaying());
        rc_Reset();

        GROUP("music and sound effects share the channels");
        memset(&v, 0, sizeof v);
        v.Period = 500;
        v.Volume = RC_VOLUME_MAX;
        v.Duty = RC_DUTY_50;
        rc_AudioPlay(RC_CH1, &v);               /* a sound effect on CH1 */
        rc_AudioPlay(RC_CH4, &v);               /* and one on CH4 */
        rc_MusicPlay(&TUNE);
        CHECK_EQ(Channel(RC_CH1).Period, 500);  /* until the song's first frame */
        break;

    case 10:
        CHECK_EQ(Channel(RC_CH1).Period, 1000); /* the song's event replaced it */
        CHECK(rc_AudioActive(RC_CH4));          /* CH4 is not the song's */
        rc_MusicStop();
        CHECK(!rc_AudioActive(RC_CH1));
        CHECK(rc_AudioActive(RC_CH4));          /* only its own channels go quiet */
        rc_AudioStop(RC_CH4);

        GROUP("a song replaces the one before");
        rc_MusicPlay(&TUNE);
        break;

    case 11:
        CHECK(rc_AudioActive(RC_CH1));
        rc_MusicPlay(&ONCE);
        CHECK(rc_MusicPlaying());
        break;

    case 12:
        CHECK(rc_AudioActive(RC_CH2));          /* the new song's frame 0 */
        rct_NextIn(2);
        break;

    case 13:                                    /* the old song's frame 2 never came */
        CHECK(!rc_AudioActive(RC_CH1) || Channel(RC_CH1).Period == 1000);
        rc_Reset();

        GROUP("a wave event loads Wave RAM");
        rc_MusicPlay(&SQUARE_SONG);
        rct_NextIn(10);
        break;

    case 14:
        CHECK(rc_AudioActive(RC_CH3));
        Loud = rct_Peak(0);
        CHECK(Loud > 0);
        rc_Reset();
        rc_MusicPlay(&FLAT_SONG);
        rct_NextIn(10);
        break;

    case 15:
        CHECK(rc_AudioActive(RC_CH3));
        CHECK(rct_Peak(0) < Loud / 10);         /* the flat wave is what plays */
        rc_Reset();

        GROUP("a song with no events");
        rc_MusicPlay(&SILENT);
        CHECK(rc_MusicPlaying());
        rct_NextIn(3);
        break;

    case 16:
        CHECK(rc_MusicPlaying());
        rct_NextIn(6);
        break;

    case 17:
        CHECK(!rc_MusicPlaying());              /* its six frames are over */
        break;

    default:
        return false;
    }
    return true;
}
