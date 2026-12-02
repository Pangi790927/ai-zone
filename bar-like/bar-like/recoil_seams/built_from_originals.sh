#!/bin/sh
# This script prints the object files that were compiled from RecoilEngine's original of a file
# that recoil/ holds a copy of. Such an object file is out of date when it is older than the
# copy. When it is newer it is a fault: the compiler was offered the copy and read the original
# all the same, which happens when a file in the clone names a file beside it without a
# directory. drop_stale.sh removes the first kind ahead of a build, and check_copies.sh reports
# the second kind after it. 02-12-2026
#
# The script reads the lists of files that the compiler wrote beside the object files, the
# files named `*.d`, in the directories it is given, and passes over a list whose object file
# is gone. It prints one line for each pair: the object file, a tab, and the copy. 02-12-2026
#
# Usage: built_from_originals.sh <a directory of object files>...

here=$(cd "$(dirname "$0")" && pwd)
copies="$(dirname "$here")/recoil"
rts=$(cd "$copies/../../RecoilEngine/rts" && pwd)

BL_COPIES=$(find "$copies" -type f ! -name README.md) find "$@" -name '*.d' -exec \
    awk -v copies="$copies" -v rts="$rts" -f "$here/built_from_originals.awk" {} + |
    while IFS='	' read -r object copy; do
        if [ -e "$object" ]; then
            printf '%s\t%s\n' "$object" "$copy"
        fi
    done
