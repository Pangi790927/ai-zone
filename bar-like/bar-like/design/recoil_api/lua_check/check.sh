#!/bin/sh
# This script runs BAR's own tests on stock Lua 5.1 and on the Lua 5.4 of utils, and prints
# every test that passes on 5.1 and does not pass on 5.4. Lua 5.4 is run twice: as it is, and
# with the switch that rounds a fraction down where a whole number is wanted. 30-11-2026
#
# It works under build/lua_check/ of bar-like. On its first run it downloads stock Lua 5.1.5
# from lua.org, and luassert and say from github.com/lunarmodules. 30-11-2026
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
WORK="$ROOT/build/lua_check"
UTILS="$ROOT/../../../utils"
GAME="$ROOT/../Beyond-All-Reason"
LUA51_SUM=2640fc56a795f29d28ef15e13c34a47e223960b0240e8cb0a82d9b0738695333
mkdir -p "$WORK/lua51" "$WORK/luassert" "$WORK/say" "$WORK/rocks"

# The three things the kit needs from outside are fetched once. 30-11-2026
if [ ! -d "$WORK/lua51/lua-5.1.5" ]; then
    curl -sSfL -o "$WORK/lua51/lua-5.1.5.tar.gz" https://www.lua.org/ftp/lua-5.1.5.tar.gz
    echo "$LUA51_SUM  $WORK/lua51/lua-5.1.5.tar.gz" | sha256sum -c - > /dev/null
    tar xzf "$WORK/lua51/lua-5.1.5.tar.gz" -C "$WORK/lua51"
fi
[ -d "$WORK/luassert/luassert" ] || git clone -q --depth 1 \
    https://github.com/lunarmodules/luassert "$WORK/luassert/luassert"
[ -d "$WORK/say/say" ] || git clone -q --depth 1 \
    https://github.com/lunarmodules/say "$WORK/say/say"
ln -sfn "$WORK/luassert/luassert/src" "$WORK/rocks/luassert"
ln -sfn "$WORK/say/say/src/say" "$WORK/rocks/say"

# The interpreters are built: stock 5.1, ours, and ours with the switch. 30-11-2026
L51="$WORK/lua51/lua-5.1.5/src"
SRC51=$(ls "$L51"/*.c | grep -v "/lua.c\|/luac.c\|/print.c")
gcc -O1 -w -DLUA51 -DLUA_USE_POSIX -I"$L51" -o "$WORK/lua51.bin" "$HERE/driver.c" $SRC51 \
    -lm -ldl
gcc -O1 -w -I"$UTILS" -o "$WORK/lua54.bin" "$HERE/driver.c" -lm -ldl
gcc -O1 -w -DLUA_FLOORN2I=F2Ifloor -I"$UTILS" -o "$WORK/lua54floor.bin" "$HERE/driver.c" \
    -lm -ldl

# Every test file runs in a process of its own, so that one file cannot disturb another, and
# a file that does not end within 20 seconds is stopped. 30-11-2026
cd "$GAME"
RUN=$(mktemp -d "$WORK/run.XXXXXX")
find spec -name "*_spec.lua" | sort > "$RUN/specs.txt"
for lua in lua51 lua54 lua54floor; do
    mkdir "$RUN/$lua"
    xargs -P 8 -n 1 "$HERE/run_one.sh" "$HERE" "$WORK" "$lua.bin" "$RUN/$lua" \
        < "$RUN/specs.txt"
    cat "$RUN/$lua"/*.tsv > "$RUN/$lua.tsv"
    grep "^PASS" "$RUN/$lua.tsv" | cut -f2,3 | sort > "$RUN/$lua.pass"
    echo "$lua: $(wc -l < "$RUN/$lua.pass") tests pass," \
        "$(grep -c "^FAIL" "$RUN/$lua.tsv") fail," \
        "$(grep -c "^124 " "$RUN/$lua/exit.txt") files did not end"
done
for lua in lua54 lua54floor; do
    echo
    echo "Tests that pass on lua51 and not on $lua, counted by file:"
    comm -23 "$RUN/lua51.pass" "$RUN/$lua.pass" | cut -f1 | uniq -c
done
echo
echo "The results are in $RUN"
