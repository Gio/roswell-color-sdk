#!/bin/bash
# Builds the audio samples into build/samples_audio.html, which opens straight
# from disk. Run it from anywhere, in a shell with make and Emscripten.
command -v emcc >/dev/null || source ~/emsdk/emsdk_env.sh >/dev/null 2>&1
cd "$(dirname "$0")/../.." || exit 1
make || exit 1

SDK=(rcsdk-v*)
SDK=${SDK[-1]}
emcc -std=c99 -Wall -Wextra -O2 -DRC_DEBUG -Isamples/audio -I"$SDK/inc" -I"$SDK/inc/rcsdk" \
    samples/audio/samples.c "$SDK/bios/bios.c" "$SDK/lib/rcsdk/librc.a" "$SDK/lib/raylib/libraylib.web.a" \
    -sUSE_GLFW=3 -sSINGLE_FILE=1 -o build/samples_audio.html || exit 1
echo "Built build/samples_audio.html"
