#!/bin/sh
# flags.sh — the one place the compiler flags live, sourced by the scripts that
# must agree about them.
#
# This exists because they had already drifted: the build compiled with
# -D_POSIX_C_SOURCE in one place and not another, so "does this TU compile on its
# own" could pass or fail depending on which script you ran. A checker whose
# flags differ from the build's flags has tested something other than the build.
#
#   . tools/flags.sh        # CFLAGS, INC, WARN

CFLAGS_BASE="-std=c11 -O2 -pthread"
# Strict ISO C hides the POSIX declarations we actually use (clock_gettime,
# strtok_r, termios, ioctl). Say so once, for every TU, instead of hiding a
# #define at the top of individual files where the next file forgets it.
CFLAGS_BASE="$CFLAGS_BASE -D_POSIX_C_SOURCE=200809L"
INC="-Isrc -Isrc/hw/einkdrv -Isrc/ui/gui -Itools"
WARN="-Wall -Wextra"

CFLAGS="$CFLAGS_BASE $WARN $INC"
