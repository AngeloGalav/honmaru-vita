#!/bin/sh
# Makes the Vita's films from what honmaru-films took off the disc:  films.sh <its folder> <to>
# H.264 for the console's own decoder, at the size they have, and AAC; the pictures the game shows of each, at 29.97 a second.
set -eu
FROM=$1 TO=$2; mkdir -p "$TO"; export FROM TO
xargs -P "${JOBS:-4}" -L1 sh -c '
    [ -s "$TO/$0.mp4" ] && exit 0
    if [ "$2" -gt 0 ]; then trim="start_frame=$1:end_frame=$2"; else trim="start_frame=$1"; fi
    ffmpeg -nostdin -v error -y -r 30000/1001 -i "$FROM/$0.m2v" -i "$FROM/$0.wav" -map 0:v -map 1:a \
        -vf "trim=$trim,settb=1001/30000,setpts=N" -fps_mode passthrough -enc_time_base:v 1001/30000 -video_track_timescale 30000 -c:v libx264 -threads 4 -preset slow -profile:v high -level 3.1 -pix_fmt yuv420p \
        -crf 21 -maxrate 2000k -bufsize 2000k -refs 2 -bf 2 -g 60 -c:a aac -b:a 128k -shortest -movflags +faststart -f mp4 "$TO/$0.part" &&
    [ "$(ffprobe -v error -select_streams v -show_entries packet=pts -of csv=p=0 "$TO/$0.part" | tr -d , | sort -n | awk "NR > 1 && \$1 - p != 1001 { bad++ } { p = \$1 } END { print bad + 0 }")" = 0 ] && # evenly paced
    mv "$TO/$0.part" "$TO/$0.mp4" && echo "film $0: $(($(stat -c %s "$TO/$0.mp4") / 1024)) KB" || { echo "film $0 FAILED" >&2; exit 1; }' <"$FROM/films.txt"
