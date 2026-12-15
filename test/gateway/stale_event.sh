#!/bin/bash
# Build and run stale_event.cpp against a D++ tree and its build: does the epoll
# engine drop an event left in an epoll_wait batch for an fd number that was
# reused, within that batch, by a new socket? No namespace or network needed.
#
#   test/gateway/stale_event.sh
#
# DPP_SRC (default ~/git/DPP) and DPP_BUILD (default $DPP_SRC/build-fixture)
# as in run.sh. OUT (default a new mktemp dir) receives the binary.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
DPP_SRC=${DPP_SRC:-$HOME/git/DPP}
DPP_BUILD=${DPP_BUILD:-$DPP_SRC/build-fixture}
OUT=${OUT:-$(mktemp -d -t dpp-stale-event.XXXXXX)}
mkdir -p "$OUT"

g++ -std=c++20 -g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I "$DPP_SRC/include" "$here/stale_event.cpp" -o "$OUT/stale_event" \
    -L "$DPP_BUILD/library" -Wl,-rpath,"$DPP_BUILD/library" -ldpp

if git -C "$DPP_SRC" rev-parse --git-dir > /dev/null 2>&1; then
    echo "D++ tree: $(git -C "$DPP_SRC" describe --tags --always --dirty)"
fi
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1 "$OUT/stale_event"
