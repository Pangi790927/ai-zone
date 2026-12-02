#!/bin/sh
# This script removes, from RecoilEngine's build, the object files that were compiled before a
# changed copy under recoil/ was added or edited. Recoil's build watches the files in the clone
# and not our copies, so without this such a copy would not be compiled. The makefile runs it
# ahead of Recoil's build. 01-12-2026
#
# For a copied source file, its object file is removed when the copy is newer. For a copied
# header, an object file is removed when the list of headers it was compiled from still names
# the original in the clone and the copy is newer.
#
# Usage: drop_stale.sh <the directory of Recoil's build>

here=$(cd "$(dirname "$0")" && pwd)
copies="$(dirname "$here")/recoil"
rts=$(cd "$copies/../../RecoilEngine/rts" && pwd)

find "$copies" -name '*.cpp' | while read -r copy; do
    find "$1" -path "*/${copy#"$copies"/}.o" ! -newer "$copy" -exec rm -f {} +
done

find "$copies" -name '*.h' | while read -r copy; do
    grep -rlF --include='*.o.d' "$rts/${copy#"$copies"/} " "$1" | while read -r list; do
        object="${list%.d}"
        if [ -e "$object" ] && [ ! "$object" -nt "$copy" ]; then
            rm -f "$object"
        fi
    done
done
