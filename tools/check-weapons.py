"""Validate DM1 live rifle grouping, SSM launches and item collection."""
from collections import Counter, defaultdict
from pathlib import Path
from statistics import median
import sys


def check(run):
    shots, pickups, bursts = Counter(), Counter(), Counter()
    groups = defaultdict(list)
    gaps, ranges = [], []
    cue = None
    for line in (run / 'dm1-bot.log').read_text().splitlines():
        if not line.startswith(('weaponCue=', 'loop=collected ', 'actor=')):
            continue
        row = dict(t.split('=', 1) for t in line.split() if '=' in t)
        if 'weaponCue' in row:
            cue = row
        elif 'loop' in row:
            if int(row['after']) > int(row['before']):
                pickups[int(row['type'])] += 1
        elif row['combat'] == 'shot':
            a, w, ms = int(row['actor']), int(row['weapon']), int(row['ms'])
            if not cue or cue['actor'] != row['actor'] or cue['ms'] != row['ms']:
                raise SystemExit('unmatched shot')
            if int(cue['weaponCue']) != {1: 282, 2: 112, 5: 288}[w]:
                raise SystemExit('unexpected weapon cue')
            if not int(row['owned']) & (1 << w) or row['los'] != '1':
                raise SystemExit('invalid ownership or sight')
            shots[w] += 1
            g = groups[a]
            if w == 5:
                dist = float(row['range'])
                if not 48 <= dist <= 200 or int(row['ammo']) != int(row['rockets']) - 1:
                    raise SystemExit('SSM range or ammunition mismatch')
                ranges.append(dist)
            if w != 2 or (g and (ms - g[-1][0] >= 250 or row['target'] != g[-1][1])):
                g.clear()
            if w == 2:
                g.append((ms, row['target'], int(row['ammo'])))
                if cue['delay'] == '500':
                    if len(g) == 3 and all(y[2] == x[2]-1 for x, y in zip(g, g[1:])):
                        bursts[a] += 1
                        gaps.extend(y[0]-x[0] for x, y in zip(g, g[1:]))
                    g.clear()
            cue = None
    print('shots', dict(shots), 'pickups', dict(pickups), 'bursts', dict(bursts))
    if gaps:
        print('rifle intervals ms', min(gaps), median(gaps), max(gaps))
    if ranges:
        print('SSM range', min(ranges), max(ranges))
    if not (bursts and ranges and pickups[13] and pickups[16]):
        raise SystemExit('missing rifle burst, rocket or weapon pickup')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
