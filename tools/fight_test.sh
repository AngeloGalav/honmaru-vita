#!/usr/bin/env bash
# The fight test on the console, all by itself: puts the test build there once, starts it once for each stage, waits each time until it has closed
# itself and fetches its log. Installs nothing else. Only with the owner's yes.
#   tools/fight_test.sh <folder of the build> <folder for the logs> [stages, default "3 0": the Jungle, the airport; 3:1: with trial 1, console.cpp's g_trial; 3:11,1172,1526: and its numbers]
set -euo pipefail
cd "$(dirname "$0")/.."
FROM=$1 TO=$2 STAGES=${3:-3 0} C=tools/console.sh D=ux0:/data/honmaru
grep -aq "fight test: begins" "$FROM/eboot.bin" "$FROM/honmaru" || { echo "$FROM is no test build" >&2; exit 1; }
again() { for _ in 1 2 3 4; do "$@" && return; sleep 3; done; echo "failed: $*" >&2; return 1; }
dumps() { $C ls ux0:/data | grep -a psp2core | awk '{print $NF}' | sort; }
one() { # a stage, a folder, a trial
    mkdir -p "$2"
    if [ "$1" -ge 12 ]; then echo "9 $1 -1 -1 $3"; else echo "1 $1 ${FILES:-28 28} ${3//,/ }"; fi >"$2/fight.txt" # Tekken Force, its player walking by itself; or the computer against itself, two Xiaoyus in skirts, for the cloth (until 2026-12-29 FILES="56 29", Kazuya and Xiaoyu in trousers)
    again $C put "$2/fight.txt" $D/fight.txt
    $C log "$2" 2>/dev/null && mv "$2/honmaru.log" "$2/before.log" || true # the last start's: a build that does not start leaves it there
    $C rm $D/frames.txt 2>/dev/null || true # the last test's
    again $C run; sleep 45
    for _ in $(seq $([ "$3" = 31 ] && echo 50 || echo 24)); do # the test ends itself after three minutes at most, trial 31 (Tekken Force played through) after five and a half
        $C log "$2" 2>/dev/null || true
        if grep -aq "by fight.txt: stage $1$" "$2/honmaru.log" 2>/dev/null && grep -aq "fight test: over\|no fight came\|stopped:" "$2/honmaru.log"; then
            sleep 6; $C log "$2"; $C get $D/frames.txt "$2" || echo "no frames.txt" >&2; case "${3%%,*}" in 15 | 18) $C get $D/watch.bin "$2" || echo "no watch.bin" >&2 ;; 19) for n in $(echo "$3" | cut -d, -f2- | tr , " "); do for e in $n.txt $n.rgba ${n}without.rgba ${n}nearer.rgba; do $C get $D/blame$e "$2" || echo "no blame$e" >&2; done; done ;; esac; grep -a "fight test: over\|no fight came\|stopped:\| closed$" "$2/honmaru.log"
            grep -aq " closed$" "$2/honmaru.log" || { echo "it did not close by itself: closed from here" >&2; $C stop; }
            NEW=$(comm -13 <(echo "$WERE") <(dumps)); [ -z "$NEW" ] || { echo "CRASH REPORTS: $NEW" >&2; return 1; }
            echo "stage $1: no crash report"; return
        fi
        sleep 6
    done
    if cmp -s "$2/before.log" "$2/honmaru.log"; then echo "stage $1: the test NEVER STARTED: the log is still the last start's" >&2; return 1; fi
    echo "stage $1: the test did not end: a crash?" >&2; tail -3 "$2/honmaru.log" >&2; return 1
}
again $C stop; sleep 3
WERE=$(again dumps)
trap '$C rm $D/fight.txt 2>/dev/null || true' EXIT # or the next start of any build would go into a fight
again $C upload "$FROM"
for s in $STAGES; do t=0; [ "$s" = "${s%:*}" ] || t=${s#*:}; one "${s%:*}" "$TO/stage${s%:*}.$t" "$t"; done
