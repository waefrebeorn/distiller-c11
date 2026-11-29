#!/bin/sh
# dup-scan.sh — duplicated code blocks, so "do not double code" is a gate and not a
# convention. Same spirit as check-lines.sh and check-orphans.sh: no Python, no
# dependencies, just awk over the sources.
#
# HOW: every window of N consecutive meaningful lines becomes one line of text; the
# windows are sorted and counted; anything appearing more than once is a duplicate.
# Comments and brace-only lines are dropped first, so formatting differences do not
# hide a copy and do not create one either.
#
# Usage: tools/dup-scan.sh [root] [window]
#   exit 0 under the budget, 1 over it.
set -u

root=${1:-.}
win=${2:-6}
budget=${DUP_BUDGET:-12}

list=$(mktemp) || exit 1
groups=$(mktemp) || exit 2
trap 'rm -f "$list" "$groups"' EXIT INT TERM

# "window<TAB>file" per window: counting by field 1 ignores which file it came from,
# which is the whole point — an identical window inside one file is not a duplicate.
find "$root/src" "$root/tools" "$root/tests" -name '*.c' -type f 2>/dev/null | sort |
while read -r f; do
    awk -v file="$f" -v n="$win" '
        {
            line = $0
            sub(/\/\/.*$/, "", line)
            if (line ~ /^[ \t]*\/\*.*\*\/[ \t]*$/) next    # one-line block comment
            if (line ~ /^[ \t]*\*/) next                   # inside a block comment
            gsub(/[ \t]+/, " ", line)
            sub(/^ /, "", line)
            sub(/ $/, "", line)
            if (line == "" || line == "{" || line == "}" || line == "};") next
            if (length(line) < 8) next
            k++; body[k] = line
        }
        END {
            for (i = 1; i + n - 1 <= k; ++i) {
                w = ""
                for (j = 0; j < n; ++j) w = w body[i + j] "|"
                print w "\t" file
            }
        }' "$f"
done >"$list"

total=$(grep -c '' "$list" 2>/dev/null || echo 0)
cut -f1 "$list" | sort | uniq -c | awk '$1 > 1' >"$groups"
dups=$(grep -c '' "$groups" 2>/dev/null || echo 0)
printf 'duplicate blocks: %s  windows: %s  window: %s lines  budget: %s\n' \
    "$dups" "$total" "$win" "$budget"

sort -rn "$groups" | head -6 | while read -r count window; do
    files=$(grep -F "$window	" "$list" | cut -f2 | sort -u | sed 's|.*/||' | tr '\n' ' ')
    printf '  %sx %s :: %s\n' "$count" "$files" "$(printf '%s' "$window" | cut -c1-64 | tr '|' ' ')"
done

if [ "$dups" -gt "$budget" ]; then
    echo "DUP-SCAN FAIL: $dups duplicated blocks over budget $budget"
    exit 1
fi
exit 0
