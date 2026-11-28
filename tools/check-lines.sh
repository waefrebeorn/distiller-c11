#!/bin/sh
# check-lines.sh — keep the tree free of monolithic translation units.
#
# "No monoliths" is a rule that decays unless something checks it: a file grows
# by ten lines a commit and nobody notices until it is 400 lines and merges two
# responsibilities. This fails the build when a .c file crosses the budget.
#
#   tools/check-lines.sh [max]      default 160 lines
#
# Allowlisted on purpose, not by accident:
#   src/codec/wubu_inflate.c      vendored from WuBuOS, upstream is the truth;
#                                 splitting it would diverge from the source
#   src/neon/neon_dot_q4k_q8k.c   one SIMD kernel, split only if the ISA split
#                                 is real
# Everything else is expected to be a single responsibility small enough to hold
# in one context window.

set -u

MAX=${1:-160}
ALLOW="src/codec/wubu_inflate.c
src/neon/neon_dot_q4k_q8k.c"

is_allowed() {
    for a in $ALLOW; do
        [ "$1" = "$a" ] && return 0
    done
    return 1
}

over=0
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

printf 'files: %s  budget: %d  over: %d  largest: %d (%s)\n' \
    "$(find src tools -name '*.c' | wc -l)" "$MAX" "$over" "$largest" "$largest_name"
[ "$over" -eq 0 ]
