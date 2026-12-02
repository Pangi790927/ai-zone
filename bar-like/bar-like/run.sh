#!/bin/sh
# This script builds the game and starts it.
#
#   ./run.sh                    starts the game of bar-like.
#   ./run.sh --bar              starts a match of Beyond All Reason, on RecoilEngine's engine
#                               inside the program, on the flat map and in the window of
#                               bar-like. The program is the one that has Recoil's windowed
#                               flavour on the OpenGL layer of bar-like, which draws the game
#                               and hands it the keyboard and the mouse.
#   ./run.sh --test [word]      runs the tests of tests/lua/, each in a program that never
#                               shows its window, and exits with 1 if any of them failed.
#   ./run.sh --test-bar [word]  runs the tests of tests/bar/ the same way, each on a match of
#                               Beyond All Reason, in the older program, which has Recoil's
#                               flavour without a window and draws the ground alone.
#   ./run.sh --test-gl [word]   runs the tests of tests/gl/ and of tests/bar/ with the program
#                               of --bar: the first without a match, on scenes of the layer's
#                               own, the second on a match, which leaves the counts of the
#                               OpenGL calls in test_run/gl_calls.txt.
#
# A word after --test, --test-bar or --test-gl keeps only the tests whose file name contains
# it. A test of tests/bar/ runs the match of data/recoil/bar_<its name>.txt when that start
# script exists, and the match of data/recoil/bar_flat.txt otherwise. The modes with Beyond
# All Reason need Recoil's engine built first: `make recoil-gl` for --bar and --test-gl, and
# `make recoil` for --test-bar. The game keeps its settings, and which parts of its
# interface are switched on, in the directory a match runs in; the tests have directories of
# their own, apart from the one of --bar, and every test starts from the game's own
# defaults, so that no test depends on what a match played by hand, or another test, left
# behind. 02-12-2026

cd "$(dirname "$0")" || exit 1
make -j"$(nproc)" || exit 1

# Recoil looks for games, for maps and for its own base content in one directory, and writes
# there. The directory is made under build/, with links to the clone of the game, to the
# description of our map, to the base content that Recoil's build made and to the fonts of
# Recoil, which its windowed flavour does not start without. Each of the two programs with
# Recoil in it has a directory of its own for its tests, so that what one flavour of Recoil
# writes there is not read by the other, and --bar has a third, which no test touches.
# 02-12-2026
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
# failed. The log of the test is named after the label and the test. 01-12-2026
#   run_test <label> <test file> <program> [arguments after the test's file...]
failed=0
run_test() {
    label="$1"; test="$2"; program="$3"
    shift 3
    mkdir -p test_run
    log="test_run/${label}_$(basename "$test" .lua).log"
    if ! "$program" --test "$test" "$@" > "$log" 2>&1; then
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

# Runs every test of tests/bar/ whose name contains a word, each on a match of its own that
# starts from the game's defaults. A test starts the match that
# data/recoil/bar_<name of the test>.txt describes when there is such a start script, and
# otherwise the one of data/recoil/bar_flat.txt. 02-12-2026
#   run_bar_tests <label> <word> <program>
run_bar_tests() {
    for test in tests/bar/*"$2"*.lua; do
        [ -e "$test" ] || continue
        script="$(pwd)/data/recoil/bar_$(basename "$test" .lua).txt"
        [ -e "$script" ] || script="$(pwd)/data/recoil/bar_flat.txt"
        forget_settings "$run"
        run_test "$1" "$test" "$3" --bar --isolation --isolation-dir "$run" --write-dir "$run" \
            "$script"
    done
}

case "$1" in
    --bar)
        prepare_bar with-gl "$(pwd)/build/recoil_run_gl"
        exec ./build/bar-like-gl --bar --isolation --isolation-dir "$run" \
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
        run_bar_tests gl "$2" ./build/bar-like-gl
        exit $failed
        ;;
    --test)
        run_tests lua tests/lua "$2" ./build/a.out
        exit $failed
        ;;
    *)
        exec ./build/a.out "$@"
        ;;
esac
