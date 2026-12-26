#!/usr/bin/env bash
# The fight test on the console, all by itself: puts the test build there, starts it, waits until it has closed itself and fetches its log.
# Installs nothing else. Only with the owner's yes. tools/fight_test.sh <folder of the build> <folder for the log>
set -euo pipefail
cd "$(dirname "$0")/.."
FROM=$1 TO=$2 C=tools/console.sh
grep -aq "fight test: begins" "$FROM/eboot.bin" "$FROM/honmaru" || { echo "$FROM is no test build" >&2; exit 1; }
again() { for _ in 1 2 3 4; do "$@" && return; sleep 3; done; echo "failed: $*" >&2; return 1; }
dumps() { $C ls ux0:/data | grep -a psp2core | awk '{print $NF}' | sort; }
$C stop; sleep 3
WERE=$(dumps)
again $C upload "$FROM"
$C run; sleep 75
for _ in $(seq 12); do # the test ends itself after three minutes at most
    $C log "$TO" 2>/dev/null || true
    if grep -aq "fight test: over\|no fight came\|stopped:" "$TO/honmaru.log" 2>/dev/null; then
        sleep 8; $C log "$TO"; grep -a "fight test: over\|no fight came\|stopped:\| closed$" "$TO/honmaru.log"
        grep -aq " closed$" "$TO/honmaru.log" || { echo "it did not close by itself: closed from here" >&2; $C stop; }
        NEW=$(comm -13 <(echo "$WERE") <(dumps)); [ -z "$NEW" ] || { echo "CRASH REPORTS: $NEW" >&2; exit 1; }
        echo "no crash report"; exit
    fi
    sleep 10
done
echo "the test did not end: a crash?" >&2; tail -3 "$TO/honmaru.log" >&2; exit 1
