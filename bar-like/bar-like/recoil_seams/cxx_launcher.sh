#!/bin/sh
# This script stands between RecoilEngine's own build and the compiler. Recoil's build calls it
# with the full command for one source file. For a file of Recoil's own code it reads the
# prefix of bar-like ahead of the file, puts our directories first among the ones searched for
# headers, and compiles our changed copy instead when recoil/ holds one. A file of a library
# that Recoil bundles is compiled exactly as Recoil asked. 30-11-2026
#
# Recoil's build without a window switches sound off for its own code with -DNO_SOUND. bar-like
# keeps sound, so that switch is taken out of the command, except for Recoil's silent sound
# library itself, which cannot be compiled without it. 30-11-2026
#
# Usage, by CMake: cxx_launcher.sh <compiler> <arguments...>

here=$(cd "$(dirname "$0")" && pwd)
bl=$(dirname "$here")
utils="$bl/../../../utils"
rts=$(cd "$bl/../RecoilEngine/rts" && pwd)

# The source file is the argument that ends as a C++ file. 30-11-2026
src=""
for arg in "$@"; do
    case "$arg" in
        *.cpp|*.cc|*.cxx) src="$arg" ;;
    esac
done

# The bridge files of bar-like, under src/recoil/, read Recoil's headers and are treated as
# Recoil's own code. So is any file when BL_SEAM is set to force, which the makefile of bar-like
# does for the one file of Recoil's own code that Recoil keeps inside its Lua library.
# 30-11-2026
case "$src" in
    "") exec "$@" ;;
    "$rts"/lib/*) [ "$BL_SEAM" = "force" ] || exec "$@" ;;
    "$rts"/*|"$bl"/src/recoil/*) ;;
    *) exec "$@" ;;
esac

# Recoil's silent sound library keeps its switch; its object files are the ones under a
# directory named no-sound.dir. 30-11-2026
drop="-DNO_SOUND"
case "$*" in
    */no-sound.dir/*) drop="" ;;
esac

# The command is rebuilt argument by argument: a changed copy under recoil/ takes the place of
# the file of Recoil that has its path, and the switch that turns sound off is dropped.
# 30-11-2026
copy="$bl/recoil/${src#"$rts"/}"
compiler="$1"
shift
set -- "$@" "__BL_END__"
while [ "$1" != "__BL_END__" ]; do
    if [ "$1" = "$src" ] && [ -f "$copy" ]; then
        # A file of Recoil names the headers beside it without a directory. The copy stands
        # elsewhere, so the directory of the original is searched for such names. 01-12-2026
        set -- "$@" -iquote "$(dirname "$src")" "$copy"
    elif [ -z "$drop" ] || [ "$1" != "$drop" ]; then
        set -- "$@" "$1"
    fi
    shift
done
shift

exec "$compiler" \
    -include "$here/recoil_prefix.h" \
    -I"$bl/recoil" -I"$bl/recoil/lib/lua/include" -I"$here" \
    -I"$bl/includes" -I"$bl/interfaces" \
    -I"$utils" -I"$utils/ap" -I"$utils/generic" -I"$utils/vulkan" \
    "$@"
