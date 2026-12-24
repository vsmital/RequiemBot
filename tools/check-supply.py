"""Audit supply routes and same-life returns to combat in four-bot DM1."""
from collections import Counter
from pathlib import Path
import sys


def check(run):
    fixture, depleted = {}, {}
    resumed = set()
    goals, pending = {}, {}
    events = Counter()
    for line in (run / 'dm1-bot.log').read_text().splitlines():
        if line.startswith('arena '):
            for actor, row in enumerate(line.split()[3:], 1):
                if int(row.split(',')[0]) == 0:
                    depleted.pop(actor, None)
                    goals.pop(actor, None)
                    pending.pop(actor, None)
            continue
        if not line.startswith(('supply=', 'actor=', 'reserveTest ')):
            continue
        r = dict(pair.split('=', 1) for pair in line.split() if '=' in pair)
        a = int(r['actor'])
        if line.startswith('reserveTest '):
            if a in fixture:
                raise SystemExit('duplicate test setup')
            fixture[a] = int(r['rounds'])
            continue
        if 'supply' in r:
            kind = {'4':'health', '11':'health', '7':'bullets', '24':'rockets'}[r['type']]
            if r['supply'] == 'goal':
                goals[a] = r
                events[kind + ' routes'] += 1
                if kind == 'bullets' and int(r['rounds']) <= 35:
                    events['low bullet routes'] += 1
            if r['supply'] == 'collected':
                start = goals.pop(a)
                if (start['item'] != r['item'] or start['type'] != r['type'] or
                    not 0 <= float(r['range']) < 8 or
                    int(r['after']) <= int(r['before']) or not 0 <= int(r['ms'])-int(start['ms']) <= 7500):
                    raise SystemExit('invalid collection ' + line)
                events[kind + ' gains'] += 1
                pending.setdefault(a, set()).add(kind)
                if kind == 'health' and start['los']=='1' and int(start['hp']) <= 55:
                    events['retreat gains'] += 1
                if kind == 'bullets' and int(start['rounds']) <= 35:
                    events['low bullet gains'] += 1
                    if int(r['before']) <= 35:
                        depleted[a] = 'empty' if r['before']=='0' else 'low'
                print(a, kind, start['ms'], r['ms'], r['before'], '->', r['after'])
        elif r.get('combat') == 'shot':
            if r['action'] == 'withdraw' and int(r['botHp']) <= 55 and int(r['mask']):
                events['covering shots'] += 1
            if a in depleted and r['weapon'] in ('1', '2'):
                events[depleted.pop(a) + ' resumed'] += 1
                resumed.add(a)
                print('recovered shooter', a, r['ms'], r['ammo'])
            for kind in tuple(pending.get(a, ())):
                if (kind == 'health' and r['action'] != 'withdraw') or (kind == 'bullets' and r['weapon'] in ('1','2')) or (
                        kind == 'rockets' and r['weapon'] == '5'):
                    events[kind + ' resumed'] += 1
                    pending[a].remove(kind)
    print(dict(events))
    if fixture:
        if fixture != {1:0, 2:12, 3:0, 4:12}:
            raise SystemExit('incorrect starting reserves')
        if resumed != set(fixture):
            raise SystemExit('missing same-life ammo recovery for a bot')
        required = ('empty resumed', 'low resumed')
    else:
        required = ('retreat gains', 'bullets gains', 'covering shots', 'health resumed', 'bullets resumed')
    for key in required:
        if not events[key]:
            raise SystemExit('missing evidence for ' + key)


if __name__ == '__main__':
    check(Path(sys.argv[1]))
