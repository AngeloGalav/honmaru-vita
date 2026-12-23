#!/bin/sh
# The console's home screen pictures, from the four in assets/: docker/host.sh sh tools/livearea.sh
# The console takes PNGs of exactly these sizes, with a palette. A picture of another shape is cut, never stretched.
set -e
cd "$(dirname "$0")/.."
to=${1:-vita/sce_sys}
mkdir -p "$to/livearea/contents"
picture() { # from, to, width, height, dither
    ffmpeg -v error -y -i "$1" -filter_complex "scale=$3:$4:force_original_aspect_ratio=increase:flags=lanczos,crop=$3:$4,split[a][b];[a]palettegen=reserve_transparent=0[p];[b][p]paletteuse=dither=$5" -frames:v 1 -pix_fmt pal8 "$to/$2"
}
picture assets/icon.png icon0.png 128 128 sierra2_4a
picture assets/pic0.webp pic0.png 960 544 sierra2_4a
picture assets/background.png livearea/contents/bg.png 840 500 sierra2_4a
# The gate's logo: its clear border goes, its clear parts stay.
python3 -I tools/logo.py assets/start_button.png "$to/livearea/contents/startup.png" 280 158
[ "$to" = vita/sce_sys ] || cp vita/sce_sys/livearea/contents/template.xml "$to/livearea/contents/"
