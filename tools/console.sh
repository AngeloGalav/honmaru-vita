#!/usr/bin/env bash
# The game on the console over Wi-Fi, through the vitacompanion plugin (files on port 1337, commands on 1338).
#   tools/console.sh ip <address>        remember the console's address
#   tools/console.sh upload [folder]     the program just built (or that of a folder: build/waiting) in place of the installed one, read back; nothing is closed or started
#   tools/console.sh install             the same, but it closes whatever runs on the console and starts the game
#   tools/console.sh log [folder]        the log
#   tools/console.sh oldlog [folder]     that of the start before
#   tools/console.sh shots [n]           the newest n screenshots (2)
#   tools/console.sh put <file> <path>   | get <path> [folder] | rm <path> | ls <path>
#   tools/console.sh run | stop
set -euo pipefail
cd "$(dirname "$0")/.."
TITLE=HNMR00004 DATA=ux0:/data/honmaru KEPT=build/console
mkdir -p $KEPT/elf
[ $# -ge 1 ] || { sed -n '2,10p' "$0"; exit 2; }
[ "$1" != ip ] || { echo "$2" >$KEPT/ip; exit; }
IP=$(cat $KEPT/ip) URL=ftp://$(cat $KEPT/ip):1337
ftp() { curl -sS --connect-timeout 5 --max-time 100 --ftp-method nocwd "$@"; }
say() { timeout 4 bash -c 'exec 3<>"/dev/tcp/$1/1338"; printf "%s\n" "$2" >&3; timeout 1 cat <&3 || true' _ "$IP" "$1"; }
names() { curl -sS --connect-timeout 5 --max-time 20 "$URL/$1/" | tr -d '\r'; }
case $1 in
upload | install)
    FROM=${2:-build/vita/vita}; sha256sum "$FROM/eboot.bin"
    [ "$1" = upload ] || { say destroy; sleep 2; }
    ftp -T "$FROM/eboot.bin" "$URL/ux0:/app/$TITLE/eboot.bin"
    ftp "$URL/ux0:/app/$TITLE/eboot.bin" | cmp - "$FROM/eboot.bin" || { echo "the console has another file: again" >&2; exit 1; }
    cp "$FROM/honmaru" "$KEPT/elf/$(sha256sum "$FROM/eboot.bin" | cut -c1-8).elf"
    [ "$1" = upload ] || say "launch $TITLE" ;;
log) mkdir -p "${2:-$KEPT}"; ftp "$URL/$DATA/honmaru.log" -o "${2:-$KEPT}/honmaru.log" ;;
oldlog) mkdir -p "${2:-$KEPT}"; ftp "$URL/$DATA/honmaru.old.log" -o "${2:-$KEPT}/honmaru.before.log" ;;
shots)
    mkdir -p $KEPT/shots
    for d in $(names ux0:/picture/SCREENSHOT | awk '{print $NF}'); do names "ux0:/picture/SCREENSHOT/$d" | awk -v d="$d" '{print $NF, d}'; done |
        grep -iE '\.(png|jpg|bmp) ' | sort | tail -"${2:-2}" | while read -r f d; do ftp "$URL/ux0:/picture/SCREENSHOT/$d/$f" -o "$KEPT/shots/$f" </dev/null; echo "$KEPT/shots/$f"; done ;;
put) ftp -T "$2" "$URL/$3" ;;
get) mkdir -p "${3:-.}"; ftp --max-time 400 "$URL/$2" -o "${3:-.}/$(basename "$2")" ;;
rm) ftp "$URL/" -Q "DELE $2" -o /dev/null ;;
ls) names "${2%/}" ;;
run) say "launch $TITLE" ;;
stop) say destroy ;;
esac
