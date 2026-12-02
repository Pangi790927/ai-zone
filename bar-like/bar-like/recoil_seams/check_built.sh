#!/bin/sh
# This script checks that RecoilEngine's build made every object file and library that a
# program of bar-like is linked with, and names the ones that are missing. The makefile runs it
# after Recoil's build, whose own last step always fails: that step links Recoil's own program,
# which has no Lua in it. 01-12-2026
#
# Usage: check_built.sh <the directory of Recoil's build> [headless|legacy]
# The flavour is the one link_args.sh takes. It exits with 0 when nothing is missing and with 1
# otherwise.

missing=0
for file in $("$(dirname "$0")/link_args.sh" "$1" "${2:-headless}"); do
    case "$file" in
        *.o|*.a) [ -e "$file" ] || { echo "not built: $file"; missing=1; } ;;
    esac
done
exit $missing
