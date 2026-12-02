#!/bin/sh
# This script checks that no object file of a program of bar-like was compiled from
# RecoilEngine's original of a file that recoil/ holds a copy of. Such an object file and the
# ones that were given the copy would be two versions of the same code in one program, as soon
# as the copy differs from the original. The makefile runs the check before it links a program
# that has Recoil in it. 02-12-2026
#
# LuaUser.cpp is passed over. It is compiled from the clone and names Recoil's LuaInclude.h
# beside it, but the makefile has it read our copy first, and the original then finds its guard
# set and gives nothing. 02-12-2026
#
# Usage: check_copies.sh <a directory of object files>...
# It exits with 0 when it finds no such object file and with 1 otherwise, after naming each one
# and the copy it should have been given.

"$(dirname "$0")/built_from_originals.sh" "$@" | awk -F '\t' '
    $1 ~ /\/LuaUser(\.cpp)?\.o$/ { next }
    { print "compiled from the original of " $2 ": " $1; failed = 1 }
    END { exit failed }'
