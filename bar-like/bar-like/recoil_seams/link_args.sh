#!/bin/sh
# This script prints what the linker needs in order to put one flavour of RecoilEngine's engine
# into a program of bar-like: the object files and the libraries that Recoil's own build would
# link, read from the link command that Recoil's build wrote, with the changes below.
# 01-12-2026
#
# For both flavours, Recoil's main is left out, because bar-like has its own. Recoil's Lua 5.1
# is left out, because Recoil's code was compiled against the Lua of bar-like. Recoil's socket
# library for Lua is left out, because Recoil's build compiled it against Lua 5.1; the makefile
# of bar-like compiles its files against our Lua instead. 30-11-2026
#
# Recoil's message box is left out too. It starts a dialog program of the desktop, such as
# zenity, and waits until a person closes it; the bridge of bar-like gives a message box that
# writes to the log instead. 01-12-2026
#
# For the flavour without a window, `headless`, Recoil's silent sound library is replaced by
# its real one, with the libraries that one needs: OpenAL, Ogg, Vorbis, and SDL for the sound
# devices. SDL comes after Recoil's own stand-in for SDL, so the stand-in still answers for
# windows and events. 30-11-2026
#
# For the windowed flavour, `legacy`, the OpenGL driver and glad, which would load it, are left
# out: the OpenGL layer of bar-like takes their place. SDL is moved to the end. The layer
# stands in for every function of SDL that Recoil calls for its window, its display and its
# input, so Recoil's own stand-in for SDL is not linked here, no window is made, and SDL serves
# the sound devices only. 01-12-2026
#
# Usage: link_args.sh <Recoil's build directory> [headless|legacy]

flavour="${2:-headless}"
dir="$1/rts/builds/$flavour"
tr ' ' '\n' < "$dir/CMakeFiles/engine-$flavour.dir/link.txt" | tr -d '"' | awk -v d="$dir" \
    -v flavour="$flavour" -f "$(dirname "$0")/link_args.awk"
if [ "$flavour" = "legacy" ]; then
    echo "-lSDL2"
else
    echo "-lopenal -lvorbisfile -lvorbis -logg -lSDL2"
fi
