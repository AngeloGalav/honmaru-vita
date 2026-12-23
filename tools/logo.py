"""A picture with clear parts, its clear border cut, fitted into a width and height, as a PNG with a palette of colours and alphas.
Usage: python3 -I tools/logo.py <from> <to> <width> <height>"""
import struct
import subprocess
import sys
import zlib

src, dst, W, H = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])


def rgba(filters, w, h):
    # Colours are weighted by alpha while scaling, or the clear parts' own colour would bleed into the edges.
    out = subprocess.run(["ffmpeg", "-v", "error", "-i", src, "-vf", "format=rgba" + filters, "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgba", "-"],
                         check=True, capture_output=True).stdout
    assert len(out) == w * h * 4
    return out


head = open(src, "rb").read(24)
w, h = struct.unpack(">II", head[16:24])
full = rgba("", w, h)
solid = [i for i in range(w * h) if full[4 * i + 3] > 24]
xs, ys = [i % w for i in solid], [i // w for i in solid]
x0, x1, y0, y1 = min(xs), max(xs) + 1, min(ys), max(ys) + 1
k = min((W - 8) / (x1 - x0), (H - 8) / (y1 - y0))
nw, nh = round((x1 - x0) * k), round((y1 - y0) * k)
small = rgba(f",crop={x1 - x0}:{y1 - y0}:{x0}:{y0},premultiply=inplace=1,scale={nw}:{nh}:flags=area,unpremultiply=inplace=1", nw, nh)

# Median cut over the colours with their alphas.
pixels = [tuple(small[4 * i:4 * i + 4]) for i in range(nw * nh)]
pixels = [p if p[3] > 3 else (0, 0, 0, 0) for p in pixels]
count = {}
for p in pixels:
    count[p] = count.get(p, 0) + 1
count.pop((0, 0, 0, 0), None)


def spread(box):
    return max((max(c[a] for c in box) - min(c[a] for c in box), a) for a in range(4))


boxes = [list(count)]
while len(boxes) < 255:
    at = max(range(len(boxes)), key=lambda i: spread(boxes[i])[0] * sum(count[c] for c in boxes[i]) ** 0.5 if len(boxes[i]) > 1 else -1)
    box = boxes[at]
    if len(box) < 2:
        break
    axis = spread(box)[1]
    box.sort(key=lambda c: c[axis])
    half, total, cut = sum(count[c] for c in box) / 2, 0, 1
    for i, c in enumerate(box[:-1]):
        total, cut = total + count[c], i + 1
        if total >= half:
            break
    boxes[at:at + 1] = [box[:cut], box[cut:]]
palette = [(0, 0, 0, 0)] + [tuple(round(sum(c[a] * count[c] for c in b) / sum(count[c] for c in b)) for a in range(4)) for b in boxes]
nearest = {c: min(range(1, len(palette)), key=lambda i: sum((c[a] - palette[i][a]) ** 2 for a in range(4))) for c in count}
nearest[(0, 0, 0, 0)] = 0

ox, oy = (W - nw) // 2, (H - nh) // 2
rows = b""
for y in range(H):
    row = bytearray(W)
    if oy <= y < oy + nh:
        row[ox:ox + nw] = bytes(nearest[p] for p in pixels[(y - oy) * nw:(y - oy + 1) * nw])
    rows += b"\0" + bytes(row)


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


open(dst, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 3, 0, 0, 0)) + chunk(b"PLTE", b"".join(bytes(c[:3]) for c in palette))
                      + chunk(b"tRNS", bytes(c[3] for c in palette)) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
