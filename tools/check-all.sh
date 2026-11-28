#!/bin/sh
# check-all.sh — the gate a developer runs before committing.
#
# Three things this tree has actually broken:
#   1. a file grew into a monolith                   -> check-lines.sh
#   2. a source stopped being built by anything       -> check-orphans.sh
#   3. a split file forgot an include and only built
#      because a neighbour included it first         -> check-tu.sh
#
# (1) and (2) run anywhere. (3) needs the device's headers (termios, spidev), so
# on a workstation it reports itself as skipped rather than lying — the device
# run covers it, and tools/check-tu.sh is the thing to run over ssh.
#
# Host suites are the fourth gate and they run last, because a build break is a
# clearer message than twenty failing asserts.

set -u
cd "$(dirname "$0")/.." || exit 1

fails=0

run() {
    name=$1
    shift
    printf '== %s\n' "$name"
    if "$@" >/tmp/check_$$.log 2>&1; then
        tail -1 /tmp/check_$$.log
    else
        cat /tmp/check_$$.log
        fails=$((fails + 1))
    fi
    rm -f /tmp/check_$$.log
}

run "line budget" sh tools/check-lines.sh
run "orphan sources" sh tools/check-orphans.sh

if printf '#include <termios.h>\nint main(void){return 0;}\n' | ${CC:-gcc} -x c -fsyntax-only - 2>/dev/null; then
    run "self-contained TUs" sh tools/check-tu.sh
else
    printf '== self-contained TUs\nskipped: termios.h not available here (run it on the device)\n'
fi

run "host suites" bash tools/host-tests.sh

if [ "$fails" -eq 0 ]; then
    printf '\nALL GATES PASS\n'
    exit 0
fi
printf '\n%d GATE(S) FAILED\n' "$fails"
exit 1
