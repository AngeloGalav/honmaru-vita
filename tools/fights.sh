#!/usr/bin/env bash
# The fight test, several fights in one start: puts the test build on the console, starts it once, waits until it has played the list and closed itself, and fetches
# the log and each fight's times. Then, if a game's folder is given, puts that game back without starting it. Only with the owner's yes.
#   tools/fights.sh <folder of the test build> <folder for the results> [list, default tools/fights.txt] [folder of the game to put back]
set -euo pipefail
cd "$(dirname "$0")/.."
FROM=$1 TO=$2 LIST=${3:-tools/fights.txt} BACK=${4:-} C=tools/console.sh D=ux0:/data/honmaru
grep -aq "fights by fights.txt" "$FROM/eboot.bin" "$FROM/honmaru" || { echo "$FROM is no test build that knows lists" >&2; exit 1; }
again() { for _ in 1 2 3 4; do "$@" && return; sleep 3; done; echo "failed: $*" >&2; return 1; }
dumps() { $C ls ux0:/data | grep -a psp2core | awk '{print $NF}' | sort; }
mapfile -t NAMES < <(grep -v '^#' "$LIST" | awk 'NF >= 5 {print $1}')
N=${#NAMES[@]}; [ "$N" -gt 0 ] || { echo "no fights in $LIST" >&2; exit 1; }
mkdir -p "$TO"; cp "$LIST" "$TO/fights.txt"
again $C stop; sleep 3
WERE=$(again dumps)
trap '$C rm $D/fights.txt 2>/dev/null || true' EXIT # or the next start would play them again
again $C upload "$FROM"
for n in "${NAMES[@]}"; do $C rm "$D/fights/$n.txt" 2>/dev/null || true; done; $C rm $D/fights/over 2>/dev/null || true # the last test's
again $C put "$TO/fights.txt" $D/fights.txt
again $C run; sleep 25
again $C log "$TO"
grep -a "fights by fights.txt" "$TO/honmaru.log" || { echo "the test did not take the list: stopped" >&2; $C stop; exit 1; }
sleep $((N * 55 - 25))
OVER=1
for _ in $(seq $((N * 7 + 6))); do # only a folder's list is asked for, which costs the fight next to nothing; 2 minutes a fight at most
    if $C ls $D/fights 2>/dev/null | grep -aq " over$"; then OVER=0; break; fi
    sleep 10
done
sleep 6; again $C log "$TO"
for n in "${NAMES[@]}"; do $C get "$D/fights/$n.txt" "$TO" 2>/dev/null || echo "$n: no times" >&2; done
NEW=$(comm -13 <(echo "$WERE") <(dumps)); [ -z "$NEW" ] && echo "no crash report" || echo "CRASH REPORTS: $NEW" >&2
grep -a "fight test: .*: \|fight test: over" "$TO/honmaru.log" || true
grep -aq " closed$" "$TO/honmaru.log" || { echo "it did not close by itself: closed from here" >&2; $C stop; sleep 3; }
[ -z "$BACK" ] || { again $C upload "$BACK"; echo "put back, not started"; }
[ $OVER = 0 ] && [ -z "$NEW" ]
