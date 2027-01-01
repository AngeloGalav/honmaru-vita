#!/usr/bin/env python3
"""The fight test's results in one table: python3 -I tools/fights.py <folder of tools/fights.sh> [another to compare with]
Milliseconds a picture, means; `late`: pictures that stayed on the screen for more than one refresh. Without the first 160 pictures of a fight and the last 60."""
import glob, os, sys

def load(path):
    lines = open(path).read().split('\n')
    names = lines[0].split()
    rows = [dict(zip(names, map(int, l.split()))) for l in lines[1:] if len(l.split()) == len(names)]
    begins = next((k for k, r in enumerate(rows) if r['health1'] > 0 and r['draws'] > 150), None)
    return [] if begins is None else rows[begins + 160:-60]

def line(rows):
    mean = lambda k, by=1000: sum(r[k] for r in rows) / len(rows) / by
    seconds = (rows[-1]['at_ms'] - rows[0]['at_ms']) / 1000
    over = 100 * sum(r['game'] > 16700 for r in rows) / len(rows)
    return '%5.1f %5d of %4d %6.0f%% %6.1f %6.1f %6.1f %6.1f %8.1f %6.0f' % ((len(rows) - 1) / seconds, sum(r['stayed'] > 1 for r in rows), len(rows), over,
        mean('game'), mean('step'), mean('draw'), mean('gs'), mean('picture'), mean('draws', 1))

folders = sys.argv[1:] or sys.exit(__doc__)
print('%-22s %5s %13s %7s %6s %6s %6s %6s %8s %6s' % ('fight', 'fps', 'late', 'game>16.7', 'game', 'step', 'draw', 'gs', 'picture', 'draws'))
order = [l.split()[0] for l in open(folders[0] + '/fights.txt') if l.strip() and l[0] != '#'] if os.path.exists(folders[0] + '/fights.txt') else []
for name in order or sorted(os.path.basename(f)[:-4] for f in glob.glob(folders[0] + '/*.txt')):
    for k, folder in enumerate(folders):
        path = f'{folder}/{name}.txt'
        rows = load(path) if os.path.exists(path) else []
        print('%-22s %s' % (name if k == 0 else '  ' + os.path.basename(folder.rstrip('/'))[:20], line(rows) if len(rows) > 1 else 'no times'))
