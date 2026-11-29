#!/bin/sh
# check-lines.sh — keep the tree free of monolithic files, sources and headers.
#
# "No monoliths" is a rule that decays unless something checks it: a file grows
# by ten lines a commit and nobody notices until it is 400 lines and merges two
# responsibilities. This fails the build when a file crosses its budget.
#
#   tools/check-lines.sh [max]        default 160 lines per .c
#   HMAX=100 tools/check-lines.sh     header budget (default 150)
#
# Headers are checked by two measures, because "no god headers" is about both
# size and reach: a header over the line budget has become a module, and one that
# pulls in more than eight other headers is the include-everything header that
# makes every TU depend on everything. The include count is the real rule; the
# line budget is a backstop and is looser, because a public API header carries
# prose on purpose (einkdrv.h is 134 lines of contract and 2 includes).
#
# Allowlisted on purpose, not by accident:
#   src/neon/neon_dot_q4k_q8k.c   one SIMD kernel, split only if the ISA split
#                                 is real
#   src/ui/gui/icons.h            generated art: ten bitmaps, no logic. Its length is
#                                 a property of the pictograms, not of the design, and
#                                 tools/gen_icons.c rewrites it from assets/icons
# wubu_inflate.c used to be here ("vendored from WuBuOS, splitting would diverge from
# the source"). It was split anyway, into bits/inline, huff, block, driver and gzip
# wrapper, and the decode output was proven identical over a corpus zlib itself
# wrote -- so the exemption was hiding a file that could be small, not a file that
# had to be large.
# Everything else is expected to be a single responsibility small enough to hold
# in one context window.

cd "$(dirname "$0")/.." || exit 1   # the checks are all tree-relative

set -u

MAX=${1:-160}
HMAX=${HMAX:-150}
HINC_MAX=${HINC_MAX:-8}
ALLOW="src/neon/neon_dot_q4k_q8k.c
src/ui/gui/icons.h"

is_allowed() {
    for a in $ALLOW; do
        [ "$1" = "$a" ] && return 0
    done
    return 1
}

over=0
hind=0
largest=0
largest_name=""

for f in $(find src tools -name '*.c' | sort); do
    n=$(wc -l < "$f")
    [ "$n" -gt "$largest" ] && { largest=$n; largest_name=$f; }
    if [ "$n" -gt "$MAX" ]; then
        if is_allowed "$f"; then
            printf 'allow  %4d  %s\n' "$n" "$f"
        else
            printf 'OVER   %4d  %s  (budget %d)\n' "$n" "$f" "$MAX"
            over=$((over + 1))
        fi
    fi
done

for f in $(find src tools -name '*.h' | sort); do
    hn=$(wc -l < "$f")
    hinc=$(grep -c '^#include' "$f" 2>/dev/null || true)
    [ -z "$hinc" ] && hinc=0
    if [ "$hn" -gt "$HMAX" ] || [ "$hinc" -gt "$HINC_MAX" ]; then
        if is_allowed "$f"; then
            printf 'allow  %4d lines  %s\n' "$hn" "$f"
        else
            printf 'HEADER %4d lines, %2d includes  %s\n' "$hn" "$hinc" "$f"
            hind=$((hind + 1))
        fi
    fi
done

printf 'files: %s  budget: %d  over: %d  largest: %d (%s)  headers flagged: %d\n' \
    "$(find src tools -name '*.c' | wc -l)" "$MAX" "$over" "$largest" "$largest_name" "$hind"
[ "$over" -eq 0 ] && [ "$hind" -eq 0 ]
