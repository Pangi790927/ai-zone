#!/bin/sh
# This script checks that RecoilEngine's build made every object file and library that a
# program of bar-like is linked with, and every object file such a library is made of, and
# names the ones that are missing. The makefile runs it after Recoil's build, whose own last
# step always fails: that step links Recoil's own program, which has no Lua in it. 02-12-2026
#
# The object files of a library are checked because a library outlives them. When a file of a
# library fails to compile, Recoil's build leaves the library of the build before in place,
# and a program linked with it would run the code from before the change. 02-12-2026
#
# Usage: check_built.sh <the directory of Recoil's build> [headless|legacy]
# The flavour is the one link_args.sh takes. It exits with 0 when nothing is missing and with 1
# otherwise.

# Prints the object files that Recoil's build makes a library of. They are read from the
# command with which that build archives the library, which it keeps in a directory beside
# the library. Nothing is printed for a library that has no such command there. 02-12-2026
#   members <library>
members() {
    for command in "$(dirname "$1")"/CMakeFiles/*.dir/link.txt; do
        [ -e "$command" ] || continue
        sed -n "s|^[^ ]* qc $(basename "$1") ||p" "$command" | tr -d '"' | tr ' ' '\n' |
            sed "s|^|$(dirname "$1")/|"
    done
}

missing=0
for file in $("$(dirname "$0")/link_args.sh" "$1" "${2:-headless}" | tr ' ' '\n' | sort -u); do
    case "$file" in
        *.o) parts="$file" ;;
        *.a) parts="$file $(members "$file")" ;;
        *)   continue ;;
    esac
    for part in $parts; do
        [ -e "$part" ] || { echo "not built: $part"; missing=1; }
    done
done
exit $missing
