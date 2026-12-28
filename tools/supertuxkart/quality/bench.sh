#!/bin/sh
set -eu
# Pass a generated original FENIX directory and/or candidate directory.
# Both builds use the same scene, optimization flags and frame count.
cd "$(dirname "$0")/../../.."
test "$#" -gt 0
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT HUP INT TERM
i=0
for fenix do
    i=$((i+1))
    "${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra -Werror -I"$fenix" \
        tests/supertuxkart/quality_bench.cpp "$fenix/fenix3d.cpp" -o "$out/bench-$i"
done
for run in 1 2 3; do
    i=0
    for fenix do
        i=$((i+1))
        echo "Run $run: $fenix"
        "$out/bench-$i" "${FRAMES:-60}"
    done
done
