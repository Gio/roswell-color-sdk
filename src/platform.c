/* platform.c - browser window, picture output, audio device, input devices and
 * save storage. This is the only SDK file that uses raylib or Emscripten. */

#ifndef __EMSCRIPTEN__
#error "The Roswell Color SDK targets WebAssembly. Build it with emcc."
#endif

#include <emscripten/emscripten.h>

#include "raylib.h"
#include "internal.h"

#define FRAME_MS        (1000.0 / RC_FRAME_RATE)
#define MAX_CATCH_UP    4
#define LONG_GAP_MS     250.0

/* Audio queue, in stereo sample pairs. */
#define RING_PAIRS      (RC_AUDIO_FRAME_SAMPLES * 8)
#define TARGET_PAIRS    (RC_AUDIO_FRAME_SAMPLES * 3)
#define DRIFT_BAND      (RC_AUDIO_FRAME_SAMPLES * 3 / 2)
#define DRIFT_NUDGE_MS  0.25
#define AUDIO_ALIVE_MS  200.0
#define STICK_THRESHOLD 0.5f
#define GAMEPADS        4

static Texture2D   ScreenTexture;
static AudioStream Stream;
static bool        AudioOk;
static double      LastTime, Accumulator, LastCallback;

static int16_t  Ring[RING_PAIRS * 2];
static uint32_t RingRead, RingCount;
static bool     Buffering = true;
static float    HoldL, HoldR;

/* Sizes the canvas to the page, tracks its true device-pixel size so whole-number
 * scaling stays sharp on high-DPI displays, stops the game keys from scrolling
 * the page or opening quick find, and starts audio on any user gesture (the
 * audio library alone only listens for clicks and touches). */
EM_JS(void, rc_JsSetup, (void), {
    var canvas = Module.canvas;
    var style = document.createElement('style');
    style.textContent =
        'html,body{margin:0;padding:0;width:100%;height:100%;overflow:hidden;background:#000}' +
        'canvas{position:fixed;left:0;top:0;width:100vw;height:100vh;display:block;' +
        'outline:none;image-rendering:pixelated}';
    document.head.appendChild(style);

    var setSize = function(w, h) {
        Module.rcPixelW = Math.max(1, w | 0);
        Module.rcPixelH = Math.max(1, h | 0);
    };
    /* Checked every frame, so a resize never depends on the observer firing. */
    Module.rcMeasure = function() {
        var r = canvas.getBoundingClientRect();
        var d = window.devicePixelRatio || 1;
        var key = r.width + 'x' + r.height + '@' + d;
        if (key === Module.rcSizeKey) return;
        Module.rcSizeKey = key;
        setSize(Math.round(r.width * d), Math.round(r.height * d));
    };
    Module.rcMeasure();

    /* Where supported, this refines the size to the exact device pixels. */
    if (window.ResizeObserver) {
        var observer = new ResizeObserver(function(entries) {
            var box = entries[entries.length - 1].devicePixelContentBoxSize;
            if (box && box[0]) setSize(box[0].inlineSize, box[0].blockSize);
        });
        try { observer.observe(canvas, { box: 'device-pixel-content-box' }); }
        catch (err) { observer.disconnect(); }
    }

    var gameKeys = { ArrowUp: 1, ArrowDown: 1, ArrowLeft: 1, ArrowRight: 1, Space: 1, Slash: 1 };
    window.addEventListener('keydown', function(e) {
        if (gameKeys[e.code]) e.preventDefault();
    }, true);

    Module.rcResumeAudio = function() {
        var m = window.miniaudio;
        if (!m || !m.devices) return;
        for (var i = 0; i < m.devices.length; i++) {
            var d = m.devices[i];
            if (d && d.webaudio && d.webaudio.state !== 'running') d.webaudio.resume();
        }
    };
    ['keydown', 'pointerdown', 'touchend', 'click'].forEach(function(type) {
        document.addEventListener(type, Module.rcResumeAudio, true);
    });
})

EM_JS(void, rc_JsMeasure, (void), { Module.rcMeasure(); })
EM_JS(int, rc_JsWidth, (void), { return Module.rcPixelW | 0; })
EM_JS(int, rc_JsHeight, (void), { return Module.rcPixelH | 0; })
EM_JS(void, rc_JsResumeAudio, (void), { if (Module.rcResumeAudio) Module.rcResumeAudio(); })

/* --- Audio --------------------------------------------------------------- */

static void StreamCallback(void *Buffer, unsigned int Frames)
{
    int16_t *Out = (int16_t *)Buffer;
    unsigned int i;

    LastCallback = emscripten_get_now();
    if (Buffering && RingCount >= TARGET_PAIRS) Buffering = false;

    for (i = 0; i < Frames; i++) {
        if (!Buffering && RingCount > 0) {
            HoldL = Ring[RingRead * 2];
            HoldR = Ring[RingRead * 2 + 1];
            RingRead = (RingRead + 1) % RING_PAIRS;
            RingCount--;
        } else {
            /* Ran dry: fade from the last sample instead of clicking. */
            Buffering = true;
            HoldL *= 0.98f;
            HoldR *= 0.98f;
        }
        Out[i * 2]     = (int16_t)HoldL;
        Out[i * 2 + 1] = (int16_t)HoldR;
    }
}

void rc__PlatformAudio(const int16_t *Samples)
{
    uint32_t i, Write;

    if (!AudioOk) return;

    if (RingCount + RC_AUDIO_FRAME_SAMPLES > RING_PAIRS) {
        uint32_t Drop = RingCount + RC_AUDIO_FRAME_SAMPLES - RING_PAIRS;
        RingRead = (RingRead + Drop) % RING_PAIRS;
        RingCount -= Drop;
    }
    Write = (RingRead + RingCount) % RING_PAIRS;
    for (i = 0; i < RC_AUDIO_FRAME_SAMPLES; i++) {
        Ring[Write * 2]     = Samples[i * 2];
        Ring[Write * 2 + 1] = Samples[i * 2 + 1];
        Write = (Write + 1) % RING_PAIRS;
    }
    RingCount += RC_AUDIO_FRAME_SAMPLES;
}

/* --- Input --------------------------------------------------------------- */

static uint8_t PollKeyboard1(void)
{
    uint8_t Keys = 0;

    if (IsKeyDown(KEY_UP))    Keys |= RC_BTN_UP;
    if (IsKeyDown(KEY_DOWN))  Keys |= RC_BTN_DOWN;
    if (IsKeyDown(KEY_LEFT))  Keys |= RC_BTN_LEFT;
    if (IsKeyDown(KEY_RIGHT)) Keys |= RC_BTN_RIGHT;
    if (IsKeyDown(KEY_Z))     Keys |= RC_BTN_A;
    if (IsKeyDown(KEY_X))     Keys |= RC_BTN_B;
    if (IsKeyDown(KEY_C))     Keys |= RC_BTN_C;
    if (IsKeyDown(KEY_SPACE)) Keys |= RC_BTN_START;
    return Keys;
}

static uint8_t PollKeyboard2(void)
{
    uint8_t Keys = 0;

    if (IsKeyDown(KEY_W))      Keys |= RC_BTN_UP;
    if (IsKeyDown(KEY_S))      Keys |= RC_BTN_DOWN;
    if (IsKeyDown(KEY_A))      Keys |= RC_BTN_LEFT;
    if (IsKeyDown(KEY_D))      Keys |= RC_BTN_RIGHT;
    if (IsKeyDown(KEY_COMMA))  Keys |= RC_BTN_A;
    if (IsKeyDown(KEY_PERIOD)) Keys |= RC_BTN_B;
    if (IsKeyDown(KEY_SLASH))  Keys |= RC_BTN_C;
    if (IsKeyDown(KEY_ENTER))  Keys |= RC_BTN_START;
    return Keys;
}

uint8_t rc__PlatformPoll(void)
{
    uint8_t Keys = (uint8_t)(PollKeyboard1() | PollKeyboard2()), Pad = 0;
    int g;

    for (g = 0; g < GAMEPADS; g++) {
        float Sx, Sy;
        if (!IsGamepadAvailable(g)) continue;

        if (IsGamepadButtonDown(g, GAMEPAD_BUTTON_LEFT_FACE_UP))    Pad |= RC_BTN_UP;
        if (IsGamepadButtonDown(g, GAMEPAD_BUTTON_LEFT_FACE_DOWN))  Pad |= RC_BTN_DOWN;
        if (IsGamepadButtonDown(g, GAMEPAD_BUTTON_LEFT_FACE_LEFT))  Pad |= RC_BTN_LEFT;
        if (IsGamepadButtonDown(g, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) Pad |= RC_BTN_RIGHT;
        if (IsGamepadButtonDown(g, GAMEPAD_BUTTON_RIGHT_FACE_LEFT))  Pad |= RC_BTN_A;
        if (IsGamepadButtonDown(g, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))  Pad |= RC_BTN_B;
        if (IsGamepadButtonDown(g, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) Pad |= RC_BTN_C;
        if (IsGamepadButtonDown(g, GAMEPAD_BUTTON_MIDDLE_RIGHT))     Pad |= RC_BTN_START;

        Sx = GetGamepadAxisMovement(g, GAMEPAD_AXIS_LEFT_X);
        Sy = GetGamepadAxisMovement(g, GAMEPAD_AXIS_LEFT_Y);
        if (Sx <= -STICK_THRESHOLD) Pad |= RC_BTN_LEFT;
        if (Sx >=  STICK_THRESHOLD) Pad |= RC_BTN_RIGHT;
        if (Sy <= -STICK_THRESHOLD) Pad |= RC_BTN_UP;
        if (Sy >=  STICK_THRESHOLD) Pad |= RC_BTN_DOWN;
    }

    if (Pad && AudioOk) rc_JsResumeAudio();
    return (uint8_t)(Keys | Pad);
}

/* --- Picture ------------------------------------------------------------- */

static void DrawDebugPanel(void)
{
    enum { FONT = 10, LINE = 12, PAD = 4 };
    char Text[1024];
    char *Start, *p;
    int Lines = 1, y;

    if (!rc__DebugPanel(Text, sizeof Text)) return;

    for (p = Text; *p; p++) if (*p == '\n' && p[1]) Lines++;
    DrawRectangle(0, 0, 232, Lines * LINE + PAD * 2, (Color){ 0, 0, 0, 190 });

    y = PAD;
    for (Start = p = Text; ; p++) {
        if (*p == '\n' || *p == '\0') {
            char End = *p;
            *p = '\0';
            DrawText(Start, PAD, y, FONT, GREEN);
            y += LINE;
            if (End == '\0' || p[1] == '\0') break;
            Start = p + 1;
        }
    }
}

static void Present(bool NewPicture)
{
    int w, h, Scale;

    rc_JsMeasure();
    w = rc_JsWidth();
    h = rc_JsHeight();
    if (w != GetScreenWidth() || h != GetScreenHeight()) SetWindowSize(w, h);
    if (NewPicture) UpdateTexture(ScreenTexture, rc__DisplayRgba());

    w = GetScreenWidth();
    h = GetScreenHeight();
    Scale = w / RC_SCREEN_WIDTH < h / RC_SCREEN_HEIGHT ? w / RC_SCREEN_WIDTH : h / RC_SCREEN_HEIGHT;
    if (Scale < 1) Scale = 1;

    BeginDrawing();
    ClearBackground(BLACK);
    DrawTexturePro(ScreenTexture,
                   (Rectangle){ 0, 0, RC_SCREEN_WIDTH, RC_SCREEN_HEIGHT },
                   (Rectangle){ (float)((w - RC_SCREEN_WIDTH * Scale) / 2),
                                (float)((h - RC_SCREEN_HEIGHT * Scale) / 2),
                                (float)(RC_SCREEN_WIDTH * Scale),
                                (float)(RC_SCREEN_HEIGHT * Scale) },
                   (Vector2){ 0, 0 }, 0.0f, WHITE);
    DrawDebugPanel();
    EndDrawing();
}

/* --- Saves --------------------------------------------------------------- */

/* A save is plain ASCII text, so it crosses between C and JavaScript one byte to
 * a character. Persistent saves live in the browser's local storage, where an
 * error (storage turned off, or full) reads as no save and refuses a write. The
 * rest live on Module, which lasts as long as the program, in a browser or under
 * Node.js. */
EM_JS(int, rc_JsSaveRead, (const char *Name, char *Out, int Size, int Persistent), {
    var key = '', text, i;
    for (i = Name; HEAPU8[i]; i++) key += String.fromCharCode(HEAPU8[i]);
    try {
        if (Persistent) text = window.localStorage.getItem(key);
        else text = Module.rcSaves ? Module.rcSaves[key] : undefined;
    } catch (err) {
        return -1;
    }
    if (text === null || text === undefined) return -1;
    if (text.length < Size) {
        for (i = 0; i < text.length; i++) HEAPU8[Out + i] = text.charCodeAt(i) & 255;
        HEAPU8[Out + text.length] = 0;
    }
    return text.length;
})

EM_JS(int, rc_JsSaveWrite, (const char *Name, const char *Text, int Length, int Persistent), {
    var key = '', text = '', i;
    for (i = Name; HEAPU8[i]; i++) key += String.fromCharCode(HEAPU8[i]);
    for (i = 0; i < Length; i += 8192)
        text += String.fromCharCode.apply(null, HEAPU8.subarray(Text + i, Text + Math.min(i + 8192, Length)));
    try {
        if (Persistent) window.localStorage.setItem(key, text);
        else (Module.rcSaves = Module.rcSaves || {})[key] = text;
    } catch (err) {
        return 0;
    }
    return 1;
})

int rc__PlatformSaveRead(const char *Name, char *Out, int Size, bool Persistent)
{
    return rc_JsSaveRead(Name, Out, Size, Persistent ? 1 : 0);
}

bool rc__PlatformSaveWrite(const char *Name, const char *Text, int Length, bool Persistent)
{
    return rc_JsSaveWrite(Name, Text, Length, Persistent ? 1 : 0) != 0;
}

/* --- Lifecycle ----------------------------------------------------------- */

static void Tick(void *Unused)
{
    double Now = emscripten_get_now();
    double Dt = Now - LastTime;
    int Steps = 0;

    (void)Unused;
    LastTime = Now;
    if (Dt > LONG_GAP_MS) Dt = FRAME_MS;    /* returning from a hidden tab */
    Accumulator += Dt;

    /* The display and audio clocks differ slightly. Nudge game time so the audio
     * queue stays near its target instead of slowly running dry or overflowing. */
    if (AudioOk && Now - LastCallback < AUDIO_ALIVE_MS) {
        if (RingCount > TARGET_PAIRS + DRIFT_BAND) Accumulator -= DRIFT_NUDGE_MS;
        else if (RingCount + DRIFT_BAND < TARGET_PAIRS) Accumulator += DRIFT_NUDGE_MS;
    }

    while (Accumulator >= FRAME_MS && Steps < MAX_CATCH_UP) {
        rc__RunGameFrame();
        Accumulator -= FRAME_MS;
        Steps++;
    }
    if (Accumulator >= FRAME_MS) Accumulator = FRAME_MS / 2.0;

    Present(Steps > 0);
}

void rc__PlatformInit(const char *Title)
{
    Image ScreenImage = { 0 };

    rc_JsSetup();
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(rc_JsWidth(), rc_JsHeight(), Title);
    SetExitKey(KEY_NULL);

    ScreenImage.data = (void *)rc__DisplayRgba();
    ScreenImage.width = RC_SCREEN_WIDTH;
    ScreenImage.height = RC_SCREEN_HEIGHT;
    ScreenImage.mipmaps = 1;
    ScreenImage.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    ScreenTexture = LoadTextureFromImage(ScreenImage);
    SetTextureFilter(ScreenTexture, TEXTURE_FILTER_POINT);

    InitAudioDevice();
    if (IsAudioDeviceReady()) {
        Stream = LoadAudioStream(RC_AUDIO_RATE, 16, 2);
        SetAudioStreamCallback(Stream, StreamCallback);
        PlayAudioStream(Stream);
        AudioOk = true;
    }
}

void rc__PlatformRun(void)
{
    LastTime = emscripten_get_now();
    Accumulator = FRAME_MS / 2.0;       /* keeps vsync jitter away from a frame edge */
    emscripten_set_main_loop_arg(Tick, NULL, 0, 1);
}
