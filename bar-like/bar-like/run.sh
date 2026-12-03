#!/bin/sh
# This script builds bar-like and starts Beyond All Reason on it, or runs the tests.
#
#   ./run.sh [where]            starts a match of Beyond All Reason, on RecoilEngine's engine
#                               inside the program and in the window of bar-like. The program
#                               is the one that has Recoil's windowed flavour on the OpenGL
#                               layer of bar-like, which draws the game and hands it the
#                               keyboard and the mouse. `./run.sh [where] --bar` does the
#                               same.
#   ./run.sh --test-bar [word]  runs the tests of tests/bar/, each on a match of Beyond All
#                               Reason in a program that never shows its window, and exits
#                               with 1 if any of them failed. The program is the older one,
#                               which has Recoil's flavour without a window and draws the
#                               ground alone.
#   ./run.sh --test-gl [word]   runs the tests of tests/gl/, of tests/lua/ and of tests/bar/
#                               the same way, with the program of plain ./run.sh: the first
#                               on scenes of the layer's own and the second on the ground
#                               alone, both without a match, and the third on a match, which
#                               leaves the counts of the OpenGL calls in
#                               test_run/gl_calls.txt.
#   ./run.sh [where] --bench [word]
#                               measures how long a frame of a match takes with the program
#                               of plain ./run.sh: it runs every file of tests/bench/ twice,
#                               on the game's default settings and on its lowest graphics
#                               preset, never showing a window, without the checking of the
#                               calls of Vulkan, and prints the frames a second and the
#                               milliseconds of each part of a frame. With
#                               BL_BENCH_SIZE=1920x1200 in the environment the window is
#                               given that size first.
#
# [where] names the map the match is played on and the part of the map. The map has no
# edges, and RecoilEngine plays on a square of it, 4096 world units a side:
#
#   --map <name>      the map: `flat`, which is taken when nothing is said, or `hills`;
#                     scripts/world.lua lists the maps by their names.
#   --place <x> <z>   where on the map the corner of that square lies at which x and z are
#                     least, in world units of the map; the origin of the map when nothing
#                     is said.
#
# So `./run.sh --map hills` starts a match on the hills, and
# `./run.sh --map hills --place 50000 -20000` starts one on another part of them. The two
# come in this order and before any other word. A test does not take them from the command
# line: it runs on the flat map at the origin, or on what the file beside it says that has
# its name with the ending `.world` in the place of `.lua`, in the same words.
#
# A word after --test-bar, --test-gl or --bench keeps only the files whose name contains it.
# A test of tests/bar/ runs the match of data/recoil/bar_<its name>.txt when that start
# script exists, and the match of data/recoil/bar_flat.txt otherwise; a file of tests/bench/
# does the same with data/recoil/bench_<its name>.txt. Recoil's engine is built first:
# `make recoil` for --test-bar and `make recoil-gl` for everything else. The game keeps its
# settings, and which parts of its interface are switched on, in the directory a match runs
# in; the tests have directories of their own, apart from the one of a match that is played,
# and every test starts from the game's own defaults, so that no test depends on what a
# match played by hand, or another test, left behind. 02-12-2026

cd "$(dirname "$0")" || exit 1

# Takes the words that say where a match is played from the front of the command line and
# keeps them in `where`, as the program takes them. 02-12-2026
where=""
if [ "$1" = "--map" ]; then
    where="--map $2"
    shift 2
fi
if [ "$1" = "--place" ]; then
    where="$where --place $2 $3"
    shift 3
fi

# Recoil looks for games, for maps and for its own base content in one directory, and writes
# there. The directory is made under build/, with links to the clone of the game, to the
# description of our map, to the base content that Recoil's build made and to the fonts of
# Recoil, which its windowed flavour does not start without. Each of the two programs has a
# directory of its own for its tests, so that what one flavour of Recoil writes there is not
# read by the other, and a match that is played has a third, which no test touches. The
# program is built first. 02-12-2026
#   prepare_bar <make target of the program> <directory>
prepare_bar() {
    run="$2"
    make -j"$(nproc)" "$1" || exit 1
    mkdir -p "$run/games" "$run/maps"
    ln -sfn "$(pwd)/build/recoil_cmake/base" "$run/base"
    ln -sfn "$(cd ../RecoilEngine/cont/fonts && pwd)" "$run/fonts"
    ln -sfn "$(cd ../Beyond-All-Reason && pwd)" "$run/games/BAR.sdd"
    ln -sfn "$(pwd)/data/recoil/maps/bar_like_flat.sdd" "$run/maps/bar_like_flat.sdd"
}

# Runs one test with a program and the arguments that follow, and sets `failed` to 1 if it
# failed. The test runs on the map and the place that the file beside it with the ending
# `.world` names, when there is one. The log of the test is named after the label and the
# test. 02-12-2026
#   run_test <label> <test file> <program> [arguments after the test's file...]
failed=0
run_test() {
    label="$1"; test="$2"; program="$3"
    shift 3
    mkdir -p test_run
    log="test_run/${label}_$(basename "$test" .lua).log"
    world=""
    [ -e "${test%.lua}.world" ] && world="$(cat "${test%.lua}.world")"
    if ! "$program" --test "$test" $world "$@" > "$log" 2>&1; then
        failed=1
        echo "FAIL: $test (see $log)"
    else
        echo "PASS: $test"
    fi
}

# Runs every test of a directory whose name contains a word, each with a program and the
# arguments that follow. A directory without such a test runs nothing. 01-12-2026
#   run_tests <label> <directory> <word> <program> [arguments after the test's file...]
run_tests() {
    label="$1"; dir="$2"; word="$3"
    shift 3
    for test in "$dir"/*"$word"*.lua; do
        [ -e "$test" ] || continue
        run_test "$label" "$test" "$@"
    done
}

# Takes out of a run directory of the tests what the game stored there in a match: the
# settings of Recoil and of the game, and which parts of the game's interface were switched
# on. The next match there starts from the defaults of both. 02-12-2026
#   forget_settings <directory>
forget_settings() {
    rm -rf "$1/springsettings.cfg" "$1/LuaUI/Config"
}

# Runs every file of a directory whose name contains a word, each on a match of its own that
# starts from the game's defaults. A file starts the match that
# data/recoil/<prefix>_<name of the file>.txt describes when there is such a start script,
# and otherwise the one of data/recoil/bar_flat.txt. The words after the program say where
# the match is played, for a file that has no `.world` file beside it. 02-12-2026
#   run_match_tests <label> <directory> <prefix> <word> <program> [where...]
run_match_tests() {
    label="$1"; dir="$2"; prefix="$3"; word="$4"; program="$5"
    shift 5
    for test in "$dir"/*"$word"*.lua; do
        [ -e "$test" ] || continue
        script="$(pwd)/data/recoil/${prefix}_$(basename "$test" .lua).txt"
        [ -e "$script" ] || script="$(pwd)/data/recoil/bar_flat.txt"
        forget_settings "$run"
        run_test "$label" "$test" "$program" "$@" --bar --isolation --isolation-dir "$run" \
            --write-dir "$run" "$script"
    done
}

# Runs every test of tests/bar/ whose name contains a word. 02-12-2026
#   run_bar_tests <label> <word> <program>
run_bar_tests() {
    run_match_tests "$1" tests/bar bar "$2" "$3"
}

# Measures the frames of every file of tests/bench/ whose name contains a word, once on each
# graphics preset of the game the bench knows, on the map and the place the command line
# named, and prints the measurements as one table. The calls of Vulkan are not checked, so
# that a frame takes the time a player has it take. 02-12-2026
#   run_benches <word> <program>
run_benches() {
    export BL_VULKAN_UNCHECKED=1
    for preset in default lowest; do
        export BL_BENCH_PRESET="$preset"
        run_match_tests "bench_$preset" tests/bench bench "$1" "$2" $where
    done
    grep -h '^bench-head' test_run/bench_*_*"$1"*.log | head -n 1 | cut -c 12-
    grep -h '^bench-row' test_run/bench_*_*"$1"*.log | cut -c 12-
}

case "$1" in
    ""|--bar)
        prepare_bar with-gl "$(pwd)/build/recoil_run_gl"
        exec ./build/bar-like-gl $where --bar --isolation --isolation-dir "$run" \
            --write-dir "$run" "$(pwd)/data/recoil/bar_flat.txt"
        ;;
    --test-bar)
        prepare_bar with-recoil "$(pwd)/build/recoil_test"
        run_bar_tests bar "$2" ./build/bar-like-recoil
        exit $failed
        ;;
    --test-gl)
        prepare_bar with-gl "$(pwd)/build/recoil_test_gl"
        run_tests glscene tests/gl "$2" ./build/bar-like-gl
        run_tests lua tests/lua "$2" ./build/bar-like-gl
        run_bar_tests gl "$2" ./build/bar-like-gl
        exit $failed
        ;;
    --bench)
        prepare_bar with-gl "$(pwd)/build/recoil_test_gl"
        run_benches "$2" ./build/bar-like-gl
        exit $failed
        ;;
    *)
        echo "run.sh does not know the argument $1; the head of the script lists the ones" \
            "it takes." >&2
        exit 1
        ;;
esac
