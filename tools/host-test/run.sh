#!/usr/bin/env bash
# Compiles and runs the pure-logic test suites with g++ inside WSL.
#
# Usage: bash tools/host-test/run.sh [suite ...]
#   suite names are directory names under test/, e.g. test_settings

set -u

cd "$(dirname "$0")/../.." || exit 1

CORE=lib/emu_core
INCLUDES=(-I "$CORE" -I tools/host-test)
FLAGS=(-std=c++11 -Wall -Wextra -O1)

suites=("$@")
if [ ${#suites[@]} -eq 0 ]; then
    for dir in test/test_*; do
        [ -d "$dir" ] && suites+=("$(basename "$dir")")
    done
fi

if [ ${#suites[@]} -eq 0 ]; then
    echo "no suites found under test/"
    exit 1
fi

out=$(mktemp -d)
status=0

for suite in "${suites[@]}"; do
    src="test/$suite/test_main.cpp"
    if [ ! -f "$src" ]; then
        echo "=== $suite: MISSING $src"
        status=1
        continue
    fi
    echo "=== $suite"
    if g++ "${FLAGS[@]}" "${INCLUDES[@]}" -o "$out/$suite" "$src" "$CORE"/*.cpp; then
        "$out/$suite" || status=1
    else
        echo "$suite: COMPILE FAILED"
        status=1
    fi
done

rm -rf "$out"
exit $status
