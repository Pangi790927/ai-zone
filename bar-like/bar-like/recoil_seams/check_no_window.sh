#!/bin/sh
# This script checks that a linked program of bar-like can reach neither a window system
# through SDL nor an OpenGL driver. Real SDL stays linked for the sound devices and has every
# function of SDL in it, so the linker never complains when a call for a window finds no
# stand-in and lands in real SDL; this check complains instead. The makefile runs it on the
# program that has Recoil's windowed flavour in it. 01-12-2026
#
# The program may take from real SDL only the functions that open, close and list sound
# devices. It may not need an OpenGL library, and it may not take a function of OpenGL, GLX or
# EGL from a library. 01-12-2026
#
# Usage: check_no_window.sh <program>
# It exits with 0 when the program passes and with 1 otherwise, after naming what it found.

failed=0

for name in $(nm -D --undefined-only "$1" | awk '$2 ~ /^SDL_/ { print $2 }'); do
    case "$name" in
        SDL_OpenAudioDevice|SDL_CloseAudioDevice|SDL_PauseAudioDevice|SDL_CloseAudio) ;;
        SDL_GetNumAudioDevices|SDL_GetAudioDeviceName) ;;
        *) echo "reaches real SDL: $name"; failed=1 ;;
    esac
done

for name in $(nm -D --undefined-only "$1" | awk '$2 ~ /^glX|^gl[A-Z]|^egl[A-Z]/ { print $2 }'); do
    echo "reaches an OpenGL driver: $name"
    failed=1
done

for library in $(readelf -d "$1" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
    case "$library" in
        libGL.*|libGLX.*|libOpenGL.*|libEGL.*|libGLU.*)
            echo "needs an OpenGL library: $library"; failed=1 ;;
    esac
done

exit $failed
