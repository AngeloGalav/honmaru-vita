#!/usr/bin/env python3
"""The program's icon from the Vita's:  icon.py <icon0.png> <to.ico>   (8 bits a pixel with a palette, 128 by 128)"""
import struct
import sys
import zlib

png, at, parts = open(sys.argv[1], "rb").read(), 8, {}
while at < len(png):
    size, kind = struct.unpack(">I4s", png[at : at + 8])
    parts[kind] = parts.get(kind, b"") + png[at + 8 : at + 8 + size]
    at += 12 + size
wide, high, bits, colour, _, _, laced = struct.unpack(">IIBBBBB", parts[b"IHDR"])
assert (wide, high, bits, colour, laced) == (128, 128, 8, 3, 0), "not the picture this was written for"
raw, rows, last = zlib.decompress(parts[b"IDAT"]), [], bytes(wide)
for y in range(high):
    way, row = raw[y * (wide + 1)], bytearray(raw[y * (wide + 1) + 1 : (y + 1) * (wide + 1)])
    for x in range(wide):
        a, b, c = row[x - 1] if x else 0, last[x], last[x - 1] if x else 0
        near = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
        row[x] = row[x] + (0, a, b, (a + b) // 2, near)[way] & 255
    rows.append(row)
    last = row
clear = parts.get(b"tRNS", b"")
colours = [(*parts[b"PLTE"][3 * k : 3 * k + 3], clear[k] if k < len(clear) else 255) for k in range(len(parts[b"PLTE"]) // 3)]

images = []
for n in (16, 32, 64, 128):
    step, out = wide // n, bytearray()
    for y in reversed(range(n)):
        for x in range(n):
            box = [colours[rows[y * step + j][x * step + i]] for j in range(step) for i in range(step)]
            seen = sum(p[3] for p in box)
            out += bytes(sum(p[c] * p[3] for p in box) // max(seen, 1) for c in (2, 1, 0)) + bytes([seen // len(box)])
    images.append((n, struct.pack("<IiiHHIIiiII", 40, n, 2 * n, 1, 32, 0, 0, 0, 0, 0, 0) + out + bytes((n + 31) // 32 * 4 * n)))
at = 6 + 16 * len(images)
with open(sys.argv[2], "wb") as to:
    to.write(struct.pack("<HHH", 0, 1, len(images)))
    for n, d in images:
        to.write(struct.pack("<BBBBHHII", n, n, 0, 0, 1, 32, len(d), at))
        at += len(d)
    for _, d in images:
        to.write(d)
