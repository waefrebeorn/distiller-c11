#!/bin/sh
# check-all.sh — the gate a developer runs before committing.
#
# Three things this tree has actually broken:
#   1. a file grew into a monolith                   -> check-lines.sh
#   2. a source stopped being built by anything       -> check-orphans.sh
#   3. a split file forgot an include and only built
#      because a neighbour included it first         -> check-tu.sh
#
# And one thing it kept doing quietly: the same block written twice, once in src and
# again in a tool or a test -> dup-scan.sh. Budget is generous on purpose; it catches
# the copy of a macro or a fixture, not two matching two-line guards.
#
# (3) needs the target's headers for some TUs (termios, spidev, sockets); those
# are counted as "out of scope here" on a workstation instead of being reported as
# failures, and the device run covers them.
#
# Host suites are the last gate, because a build break is a clearer message than
# twenty failing asserts.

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

# check-tu.sh scopes platform-only TUs out itself and says how many, so it is
# honest on a workstation as well as on the device — no need to skip it here.
run "self-contained TUs" sh tools/check-tu.sh
run "duplicate blocks" sh tools/dup-scan.sh

run "host suites" bash tools/host-tests.sh

if [ "$fails" -eq 0 ]; then
    printf '\nALL GATES PASS\n'
    exit 0
fi
printf '\n%d GATE(S) FAILED\n' "$fails"
exit 1
