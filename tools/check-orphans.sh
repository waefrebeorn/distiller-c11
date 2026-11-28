#!/bin/sh
# check-orphans.sh — every .c in the tree is built by something.
#
# A tool that is not in the build script still compiles green: nothing refers to
# it, so nothing fails, and it rots (badapple sat outside build-device.sh for a
# while and stopped linking without anyone noticing). The same is true of a src
# file that no test or binary references — it is either dead or waiting to
# become dead.
#
# "Built" means listed in one of the scripts that actually compile things. It
# does not mean "reached by main", which is a judgement call, not a grep.
#
#   tools/check-orphans.sh

cd "$(dirname "$0")/.." || exit 1   # the checks are all tree-relative

set -u

BUILDS="tools/build-device.sh tools/host-tests.sh tools/build-camfeed.sh CMakeLists.txt tests"

built_by() {
    for b in $BUILDS; do
        [ -e "$b" ] || continue
        if [ -d "$b" ]; then
            grep -rqs -- "$1" "$b" && return 0
        else
            grep -qs -- "$1" "$b" && return 0
        fi
    done
    return 1
}

orphans=0
total=0
for f in $(find src tools -name '*.c' | sort); do
    total=$((total + 1))
    if ! built_by "$f"; then
        printf 'ORPHAN  %s\n' "$f"
        orphans=$((orphans + 1))
    fi
done

printf 'sources: %d  orphans: %d\n' "$total" "$orphans"
[ "$orphans" -eq 0 ]
