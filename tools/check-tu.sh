#!/bin/sh
# check-tu.sh — every translation unit must compile on its own.
#
# "Keep every module self-contained" is invisible until it is violated: a split
# file that forgets an #include still builds, because some other TU in the same
# link includes it first, and the missing declaration is only noticed months later
# when that neighbour changes. Compiling each .c alone, with -Wall -Wextra
# -Werror, makes the violation fail immediately.
#
# Platform-only files are SKIPPED, not failed, and the summary says how many: a TU
# that needs termios.h cannot be judged on a Windows host, and reporting it as "not
# self-contained" would be a false accusation that trains people to ignore the
# check. The device run covers them.
#
#   tools/check-tu.sh

cd "$(dirname "$0")/.." || exit 1   # the checks are all tree-relative

set -u
CC=${CC:-gcc}
. tools/flags.sh
CFLAGS="$CFLAGS_BASE $WARN $INC -Werror -Wno-unused-parameter"

# Headers that exist only on the target. If a TU wants one and the host does not
# have it, the TU is out of scope here.
PLATFORM_HEADERS="termios.h sys/ioctl.h linux/spi/spidev.h poll.h arpa/inet.h netinet/in.h sys/wait.h sys/socket.h"

have_header() {
    printf '#include <%s>\nint main(void){return 0;}\n' "$1" |
        $CC -x c -fsyntax-only - >/dev/null 2>&1
}

MISSING=""
for h in $PLATFORM_HEADERS; do
    have_header "$h" || MISSING="$MISSING $h"
done

needs_missing() {
    for h in $MISSING; do
        grep -qs "#include <$h>" "$1" && return 0
    done
    return 1
}

bad=0
total=0
skipped=0
for f in $(find src tools -name '*.c' | sort); do
    # camfeed* talks to a Windows camera through dshow (windows.h): it is not part
    # of the device tree and cannot be checked with the device compiler.
    case "$f" in
        tools/camfeed*) skipped=$((skipped + 1)); continue ;;
    esac
    if needs_missing "$f"; then
        skipped=$((skipped + 1))
        continue
    fi
    total=$((total + 1))
    log=$(mktemp)
    if ! $CC $CFLAGS -fsyntax-only "$f" >"$log" 2>&1; then
        printf 'TU NOT SELF-CONTAINED  %s\n' "$f"
        sed -n '1,6p' "$log" | sed 's/^/    /'
        bad=$((bad + 1))
    fi
    rm -f "$log"
done

printf 'translation units: %d  not self-contained: %d  out of scope here: %d%s\n' \
    "$total" "$bad" "$skipped" "${MISSING:+  (host lacks:$MISSING)}"
[ "$bad" -eq 0 ]
