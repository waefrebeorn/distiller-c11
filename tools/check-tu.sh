#!/bin/sh
# check-tu.sh — every translation unit must compile on its own.
#
# "Keep every module self-contained" is invisible until it is violated: a split
# file that forgets an #include still builds, because some other TU in the same
# link includes it first, and the missing declaration is only noticed months
# later when that neighbour changes. Compiling each .c alone, with -Wall
# -Wextra -Werror, makes the violation fail immediately.
#
# Runs on the device (needs termios.h, sys/ioctl.h, linux/spi/spidev.h). Host
# runs cover the portable subset via tools/host-tests.sh.
#
#   tools/check-tu.sh [builddir]

set -u
OUT=${1:-build}
CC=${CC:-gcc}
. tools/flags.sh
CFLAGS="$CFLAGS_BASE $WARN $INC -Werror -Wno-unused-parameter"

bad=0
total=0
skipped=0
for f in $(find src tools -name '*.c' | sort); do
    # camfeed_* talks to a Windows camera through dshow (windows.h): it is not
    # part of the device tree and cannot be checked with the device compiler.
    case "$f" in
        tools/camfeed*) skipped=$((skipped + 1)); continue ;;
    esac
    total=$((total + 1))
    log=$(mktemp)
    if ! $CC $CFLAGS -fsyntax-only "$f" >"$log" 2>&1; then
        printf 'TU NOT SELF-CONTAINED  %s\n' "$f"
        sed -n '1,6p' "$log" | sed 's/^/    /'
        bad=$((bad + 1))
    fi
    rm -f "$log"
done

printf 'translation units: %d  not self-contained: %d\n' "$total" "$bad"
[ "$bad" -eq 0 ]
