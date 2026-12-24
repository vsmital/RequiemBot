"""Replay a private multi-bot DM1 run in host, Stationary, Rook, Vega, Flint order."""
from collections import Counter
from pathlib import Path
import math
import re
import argparse


def check(run, count, human=False):
    actors = set(range(1, count + 1))
    log = (run / 'dm1-bot.log').read_text()
    observer = (run / 'requiembot.log').read_text()
    lines = log.splitlines()
    errors = []

    def require(ok, label):
        if not ok:
            errors.append(label)

    for line in ('local registration result=0', 'host received bytes=25',
                 'host received bytes=9', 'bot destroy remove=1 attached=0',
                 'bot destructor returned flags=1'):
        require(lines.count(line) == count, line)
    for line in ('local-only session selected', f'active bots={count}',
                 'scoreboard triple=1' if count == 2 else f'scoreboard members={count+1} unique=1', 'retired, session present=0'):
        require(line in lines, line)
    require(lines.count('send bytes=8 result=0') == log.count('idle elapsed='), 'keepalive sends')
    for actor in actors:
        require(lines.count(f'disposed bot={actor}') == 1, f'disposal {actor}')
        require(re.search(rf'^idle elapsed=\d+ age=\d+ bot={actor}$', log, re.M),
                f'keepalive {actor}')
    require(re.search(rf'session=1 count={count+1} local=1 player=2 ready=1 object=1 .*identity=1'
                      r'[\s\S]*session=0 count=0', observer), 'host lifecycle')
    require(not any(run.glob('*.dmp')), 'crash dump')
    shots, frags, respawns = Counter(), Counter(), Counter()
    require('join timeout' not in log, 'join timeout')
    prev = None
    anchors, longest = {}, Counter()
    for line in lines:
        if line.startswith('actor='):
            row = dict(w.split('=', 1) for w in line.split() if '=' in w)
            actor, ms = int(row['actor']), int(row['ms'])
            if row['los'] == '1':
                anchors.pop(actor, None)
            else:
                pos = tuple(map(float, row['pos'].split(',')))
                origin, start, last = anchors.get(actor, (pos, ms, ms))
                if ms - last > 1500 or math.dist(pos, origin) >= 7:
                    origin, start = pos, ms
                anchors[actor] = origin, start, ms
                longest[actor] = max(longest[actor], ms - start)
            if row['combat'] == 'shot':
                target = int(row['target'])
                require(row['los'] == '1', 'shot without sight')
                require(actor in actors and target in actors | {0} and actor != target, 'invalid target')
                shots[actor, target] += 1
        if not line.startswith('arena '):
            continue
        row = [tuple(map(int, x.split(','))) for x in line.split()[2:]]
        if len(row) != count + 1:
            prev = None
            continue
        if prev:
            deaths, gains = [], []
            for i, ((hp, score), (old_hp, old_score)) in enumerate(zip(row, prev)):
                if old_hp and not hp:
                    deaths.append(i)
                if hp and not old_hp:
                    respawns[i] += 1
                if score == old_score + 1:
                    gains.append(i)
            # Only correlate a unique score gain and death within one sample interval.
            if len(gains) == len(deaths) == 1 and gains != deaths:
                frags[gains[0], deaths[0]] += 1
        prev = row
    if prev:
        print('final scores', [score for hp, score in prev])
    print('shots', dict(shots), 'score/death pairs', dict(frags), 'respawns', dict(respawns))
    require({a for a, t in shots} == actors, 'shooter coverage')
    if count == 2:
        require(len(shots) == 4, 'target coverage')
    require(any(a and t for a, t in frags), 'bot vs bot frag')
    require(any(a and not t for a, t in frags), 'bot vs host frag')
    if human:
        require(any(not a and t for a, t in frags), 'host vs bot frag')
        require(actors.issubset(respawns), 'all bots respawned')
    attempts = Counter()
    clears = Counter()
    for event, actor in re.findall(r'^recovery=(back|clear) bot=(\d+)', log, re.M):
        (attempts if event == 'back' else clears)[int(actor)] += 1
    for actor in re.findall(r'^steer=(?:stall|loop) actor=(\d+)', log, re.M):
        attempts[int(actor)] += 1
    print('recovery attempts', dict(attempts), 'clear events', dict(clears))
    print('longest confined interval without sight (ms)', dict(longest))
    if errors:
        raise SystemExit(', '.join(sorted(set(errors))))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('run', type=Path)
    parser.add_argument('--bots', type=int, choices=(2, 3, 4), default=2)
    parser.add_argument('--human', action='store_true')
    args = parser.parse_args()
    check(args.run, args.bots, args.human)
