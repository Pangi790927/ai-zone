#!/bin/sh
# This script runs one of BAR's test files with one interpreter and records how the run ended.
# check.sh calls it from BAR's directory. 30-11-2026
#
# Usage: run_one.sh <this directory> <work directory> <interpreter> <results directory> <spec>
kit="$1"; work="$2"; lua="$3"; out="$4"; spec="$5"
name=$(echo "$spec" | tr "/" "_")
timeout 20 "$work/$lua" "$kit/runner.lua" "$kit" "$work/rocks" "$spec" "$out/$name.tsv" \
    > "$out/$name.log" 2>&1
echo "$? $spec" >> "$out/exit.txt"
