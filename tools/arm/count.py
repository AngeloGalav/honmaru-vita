"""What each function did between two runs of tools/arm/count.c's: count.py <program> <shorter> <longer> <frames between> [lines]"""
import bisect
import subprocess
import sys

program, short, long_, frames, lines = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]) if len(sys.argv) > 5 else 60
at = []
for l in subprocess.run(["arm-linux-gnueabihf-nm", "-C", "-n", program], capture_output=True, text=True, check=True).stdout.splitlines():
    p = l.split(" ", 2)
    if len(p) == 3 and p[1] in "tTwWiuV" and not p[2].startswith("$"):
        at.append((int(p[0], 16) & ~1, p[2]))
places = [a for a, _ in at]
sums = {}
for path, sign in (short, -1), (long_, 1):
    for l in open(path):
        pc, n, count = l.split()
        k = bisect.bisect_right(places, int(pc, 16)) - 1
        name = at[k][1] if k >= 0 else "?"
        sums[name] = sums.get(name, 0) + sign * int(n) * int(count)
print("%9.3f M instructions a frame" % (sum(sums.values()) / frames / 1e6))
for name, n in sorted(sums.items(), key=lambda e: -e[1])[:lines]:
    for a, b in ("std::span<unsigned char, 4294967295u>", "ram"), ("std::span<unsigned char const, 4294967295u>", "ram"), ("unsigned int", "u32"), ("t4r::", ""):
        name = name.replace(a, b)
    print("%9.3f M %s" % (n / frames / 1e6, name[:150]))
