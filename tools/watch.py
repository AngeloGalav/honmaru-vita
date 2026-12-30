"""Holds a console's pictures of a fight against a PC's of the same one, both kept small by Screen::watch, and tells where the console's are darker.

    view ... --draw 1 --watch pc.bin        and the fight test's trial 15 for the console's
    python3 -I tools/watch.py <pc.bin> <console's watch.bin> [folder for the worst, as .ppm]
"""
import array, os, sys

W, H = 120, 68
N = W * H

def load(path):
    a = array.array("H")
    with open(path, "rb") as f:
        a.frombytes(f.read())
    return [(a[k] | a[k + 1] << 16, a[k : k + N]) for k in range(0, len(a) - N + 1, N)]

LIGHT = [((p & 31) * 2 + (p >> 5 & 63) * 2 + (p >> 11 & 31) * 2) for p in range(65536)]  # 0 to 250
light = lambda px: [LIGHT[p] for p in px]
apart = lambda a, b: sum(abs(a[k] - b[k]) for k in range(7, N, 37))

def blobs(dark):  # its places, by their neighbours
    left = set(dark)
    while left:
        at = [left.pop()]
        for k in at:
            for o in (k - 1, k + 1, k - W, k + W):
                if o in left:
                    left.remove(o)
                    at.append(o)
        yield at

def darker(was, now):  # the largest thing in it that is darker
    return max(blobs([i for i in range(2, N) if was[i] - now[i] > 40]), key=len, default=[])

def tell(name, found, out):
    print(f"{name}: {len(found)} pictures with something darker of 12 places or more; the greatest first:")
    for n, number, theirs, big, now, was, colours in sorted(found, key=lambda f: -f[0])[:40]:
        xs, ys = [i % W for i in big], [i // W for i in big]
        print(f"  {number} (beside {theirs}): {n} places within {min(xs)} {min(ys)} to {max(xs)} {max(ys)}, light {sum(now[i] for i in big) // n} in place of {sum(was[i] for i in big) // n}")
        if out:
            os.makedirs(out, exist_ok=True)
            with open(f"{out}/{name}{number}.ppm", "wb") as f:
                f.write(b"P6 %d %d 255\n" % (W, len(colours) * H))
                for px in colours:
                    f.write(bytes(v for p in px for v in ((p & 31) * 255 // 31, (p >> 5 & 63) * 255 // 63, (p >> 11 & 31) * 255 // 31)))

def main():
    pc, vita = load(sys.argv[1]), load(sys.argv[2])
    out = sys.argv[3] if len(sys.argv) > 3 else None
    print(len(pc), "pictures of the PC's,", len(vita), "of the console's")
    lp, lv = [light(p) for _, p in pc], [light(p) for _, p in vita]
    # How far one is ahead of the other: what most of some bright pictures say.
    votes = {}
    for k in range(0, len(lv), max(1, len(lv) // 60)):
        if sum(lv[k]) > 30 * N and lp:
            shift = min(range(len(lp)), key=lambda i: apart(lp[i], lv[k])) - k
            votes[shift] = votes.get(shift, 0) + 1
    if votes:
        shift, n = max(votes.items(), key=lambda v: v[1])
        print(f"{n} of {sum(votes.values())} pictures say that the PC's is {shift} ahead")
        found, off = [], 0
        for k, now in enumerate(lv):
            near = [i for i in range(k + shift - 2, k + shift + 3) if 0 <= i < len(lp)]
            if not near:
                continue
            i = min(near, key=lambda i: (apart(lp[i], now), abs(i - k - shift)))
            off += apart(lp[i], now) / len(range(7, N, 37)) > 12
            if len(big := darker(lp[i], now)) >= 12:
                found.append((len(big), vita[k][0], pc[i][0], big, now, lp[i], (vita[k][1], pc[i][1])))
        print(off, "pictures are not the same scene as the PC's")
        tell("pc", found, out)
    found = []
    for k in range(1, len(lv) - 1): # darker than the one before and the one after it: there for one picture
        was = [min(a, b) for a, b in zip(lv[k - 1], lv[k + 1])]
        if len(big := darker(was, lv[k])) >= 12:
            found.append((len(big), vita[k][0], vita[k - 1][0], big, lv[k], was, (vita[k - 1][1], vita[k][1], vita[k + 1][1])))
    tell("alone", found, out)

main()
