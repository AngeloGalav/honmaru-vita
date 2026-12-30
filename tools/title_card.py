"""Makes vita/source/title_card.h: the port's card, shown before the game's first logo, as how light each pixel is.

    docker/host.sh python3 -I tools/title_card.py [preview.png]

The letters are DejaVu Sans, drawn by ffmpeg. Two bytes a run: how light, how many.
"""
import subprocess, sys

W, H = 960, 544
FONTS = "/usr/share/fonts/truetype/dejavu/DejaVuSans%s.ttf"
LINES = (  # text, the letters' height, where, how light, bold
    ("AI-assisted port by AngeloGalav", 34, 112, 255, True),
    ("github.com/AngeloGalav", 22, 160, 160, False),
    ("Based on the work of:", 26, 236, 255, False),
    ("Matthew Pulsipher's GT3 Revisited", 26, 296, 255, True),
    ("github.com/matt-pulsipher/GT3-revisited", 20, 332, 160, False),
    ("Rinnegatamante's vitaGL", 26, 392, 255, True),
    ("github.com/Rinnegatamante/vitaGL", 20, 428, 160, False),
)
draws = []
for text, size, y, light, bold in LINES:
    said = text.replace("'", "\u2019").replace(":", r"\\:")
    draws.append(f"drawtext=fontfile={FONTS % ('-Bold' if bold else '')}:text={said}:fontsize={size}:fontcolor=0x{light:02x}{light:02x}{light:02x}:x=(w-text_w)/2:y={y}")
made = ["ffmpeg", "-v", "error", "-f", "lavfi", "-i", f"color=black:s={W}x{H}:r=1,format=rgb24," + ",".join(draws), "-frames:v", "1"]
if len(sys.argv) > 1:
    subprocess.run(made + ["-y", sys.argv[1]], check=True)
px = subprocess.run(made + ["-f", "rawvideo", "-pix_fmt", "gray", "-"], check=True, capture_output=True).stdout
assert len(px) == W * H and max(px) > 200
px = bytes(min(255, (p + 8) // 17 * 17) for p in px)  # 16 steps: longer runs
runs, at = [], 0
while at < len(px):
    n = 1
    while n < 255 and at + n < len(px) and px[at + n] == px[at]:
        n += 1
    runs += [px[at], n]
    at += n
with open("vita/source/title_card.h", "w") as f:
    f.write("#pragma once\n// Made by tools/title_card.py: not to be changed by hand. The letters are DejaVu Sans (THIRD-PARTY-NOTICES.md).\n\n#include \"base/bytes.h\"\n\nnamespace t4r {\n")
    f.write(f"constexpr int kCardWidth = {W}, kCardHeight = {H};\ninline constexpr u8 kCard[] = {{ // how light, how many\n")
    for k in range(0, len(runs), 40):
        f.write("    " + ",".join(map(str, runs[k:k + 40])) + ",\n")
    f.write("};\n} // namespace t4r\n")
print(len(runs), "bytes")
