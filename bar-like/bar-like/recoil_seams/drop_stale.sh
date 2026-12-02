#!/bin/sh
# This script removes the object files that were compiled before a copy under recoil/ was added
# or edited. Recoil's build watches the files in the clone, and a copy only after it has
# compiled it once, so without this a new copy would not be compiled. The makefile runs it
# ahead of Recoil's build. 02-12-2026
#
# For a copied source file, its object file in Recoil's build is removed when the copy is
# newer. For any copied file, an object file is removed when it was compiled from the original
# in the clone and the copy is newer. Those are looked for in Recoil's build and in the other
# directories given, which hold what the makefile of bar-like compiles against Recoil's
# headers. 02-12-2026
#
# Usage: drop_stale.sh <the directory of Recoil's build> [another directory of object files...]

here=$(cd "$(dirname "$0")" && pwd)
copies="$(dirname "$here")/recoil"

find "$copies" -name '*.cpp' | while read -r copy; do
    find "$1" -path "*/${copy#"$copies"/}.o" ! -newer "$copy" -exec rm -f {} +
done

"$here/built_from_originals.sh" "$@" | while IFS='	' read -r object copy; do
    if [ ! "$object" -nt "$copy" ]; then
        rm -f "$object"
    fi
done
