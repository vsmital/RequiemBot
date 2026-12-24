"""Audit four-bot DM1 power decisions using the per-life event stream."""
from collections import Counter
from pathlib import Path
import sys


def check(run):
    actors = {1, 2, 3, 4}
    counts, recovered, resumed = Counter(), set(), set()
    intervals = {}

    def record(key, delta):
        intervals[key] = min(intervals.get(key, delta), delta)

    lives, totals = {}, Counter()
    for line in (run / 'dm1-bot.log').read_text().splitlines():
        if not line.startswith(('powerInit ', 'power=', 'actor=')):
            continue
        r = dict(pair.split('=', 1) for pair in line.split() if '=' in pair)
        a = int(r['actor'])
        if line.startswith('powerInit '):
            lives[a] = dict(any=0, attack=0, heal=0, last=None)
            continue
        if a not in lives:
            if 'power' in r:
                raise SystemExit(f'cast before initialization for bot {a}')
            continue
        life = lives[a]
        if 'combat' not in r and 'power' not in r:
            continue
        t = int(r['ms'])

        def require(condition, reason):
            if not condition:
                raise SystemExit(f'{reason} at {t} ms for bot {a}')

        if 'power' not in r:
            if life['last'] is not None:
                if int(r['essence']) > life['last']:
                    recovered.add(a)
                if r.get('combat') == 'shot':
                    require(t >= life['gun'], 'gun recovery')
                    record('gun', t - life['cast'])
                    resumed.add(a)
            continue
        name = r['power']
        before, after = int(r['before']), int(r['after'])
        target, hp = int(r['target']), int(r['hp'])
        dist = float(r['range'])
        require(a in actors and hp > 0 and t >= life['any'], 'caster or shared cooldown')
        require(0 <= after < before, 'essence debit')
        if life['last'] is not None:
            record('any', t - life['cast'])
        if name == 'healing':
            gain = int(r['healed']) - hp
            require(int(r['defense']) & 1 and target == a and hp <= 55, 'heal eligibility')
            require(t >= life['heal'] and before >= 60 and gain > 0, 'heal timing or resources')
            require(before - after == gain * 3 or
                    (after == 0 and gain == before // 3), 'healing cost')
            totals['hp'] += gain
            if life['heal']:
                record('healing', t - life['heal'] + 12000)
            life['heal'] = t + 12000
        else:
            require(target in actors | {0} and target != a and int(r['aimed']), 'invalid target')
            require(t >= life['attack'] and after >= 20, 'offensive cooldown or reserve')
            if life['attack']:
                record(life['previous'], t - life['offensive_cast'])
            life.update(previous=name, offensive_cast=t)
            if name == 'brimstone':
                require(int(r['attack']) & 4 and 42 <= dist <= 135, 'brimstone selection')
                require(before-after == 40 and int(r['timer']) == 500, 'brimstone cost or timer')
                life['attack'] = t + 5500
            else:
                require(name == 'exorcist' and int(r['attack']) & 1 and 3 <= dist < 42,
                        'exorcist selection')
                require(before-after == int(r['cost']) and int(r['timer']) == 150, 'push cost or timer')
                life['attack'] = t + 4000
            totals['vs_host' if target == 0 else 'vs_bot'] += 1
        counts[a, name] += 1
        totals['essence'] += before-after
        life.update(cast=t, any=t+1200, gun=t+500, last=after)
    print('minimum same-life delays (ms)', intervals)
    print('casts', dict(counts), 'totals', dict(totals))
    print('essence recovered', sorted(recovered), 'resumed shooting', sorted(resumed))
    if not all(counts[a, name] for a in actors for name in ('exorcist', 'brimstone', 'healing')):
        raise SystemExit('missing per-bot spell coverage')
    if resumed != actors or recovered != actors or not totals['vs_host'] or not totals['vs_bot']:
        raise SystemExit('missing recovery or targeting evidence')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
