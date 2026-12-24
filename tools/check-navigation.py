"""Compare spectator movement using only fields present in older recordings."""
import math
import sys
from collections import Counter, defaultdict, deque
from pathlib import Path


def circle(path, t, p):
    """Count near-closed tracks with substantial enclosed area, excluding U-turns."""
    if path and t-path[-1][0]<180:
        return False
    if path and t-path[-1][0]>400:
        path.clear()
    path.append((t,p[0],p[2],p[1]))
    if len(path)>32:
        path.pop(0)
    for i,(u,x,z,y) in enumerate(path):
        if t-u<1800:
            break
        if math.hypot(p[0]-x,p[2]-z)>7:
            continue
        ring=path[i:]+[path[i]]
        area=abs(sum((b[1]-x)*(c[2]-z)-(b[2]-z)*(c[1]-x)
                     for b,c in zip(ring,ring[1:])))/2
        length=sum(math.dist(b[1:3],c[1:3]) for b,c in zip(ring,ring[1:]))
        if area>60 and 4*math.pi*area>0.38*length**2:
            path.clear()
            return "level" if abs(p[1]-y)<=2 else "height_change"
    return False


def check(path, limit):
    tracks = defaultdict(deque)
    paths = defaultdict(list)
    counters = Counter()
    actors = Counter()
    pending = {}
    pursuits = {}
    pairs = {}
    attempts = {}
    blocked = set()
    followups = {}
    collected = {}
    contact = {}
    drive = {}
    line_map = None
    lane = {}
    last_seen = {}
    last_shot = longest_gap = elapsed = 0
    for line in (Path(path) / 'dm1-bot.log').read_text().splitlines(keepends=True):
        if not line.endswith('\n'):
            break
        if line.startswith(('DM2 build verified','DM4 build verified','DM5 build verified','DM6 build verified')):
            line_map = line.split()[0]
        if line.startswith('camera player=') and line.strip() != 'camera player=3':
            break
        row = dict(t.split('=', 1) for t in line.split() if '=' in t)
        if 'ms' not in row:
            continue
        t = int(row['ms'])
        if line.startswith('arena '):
            elapsed = max(elapsed, min(t, limit))
        if t > limit:
            continue
        # Either direction counts once per pair until three seconds out of sight.
        if row.get('los') == '1' and row.get('actor') and row.get('target', '0') != '0':
            pair = tuple(sorted((row['actor'], row['target'])))
            if t - last_seen.get(pair, -3001) > 3000:
                counters['encounters'] += 1
            last_seen[pair] = t
        if row.get('combat') == 'shot':
            longest_gap = max(longest_gap, t - last_shot)
            last_shot = t
        if row.get('rally') == 'lane':
            counters['lane_samples'] += 1
            # Lane messages are throttled to 450 ms. Count adjacent samples
            # for the same bot, allowing 200 ms of scheduling jitter.
            if 'actor' in row:
                previous = lane.get(row['actor'])
                if previous is not None and 0 < t - previous <= 650:
                    counters['lane_adjacent'] += 1
                lane[row['actor']] = t
        if row.get('fightPickup') == 'start':
            counters['fight_starts'] += 1
        if row.get('loop') == 'collected' and row.get('fight') == '1':
            counters['fight_collected'] += 1
        # Include combat interruptions. A closer restart may be productive.
        if row.get('loop') == 'goal' and all(k in row for k in ('actor','target','range')):
            key = row['actor'], row['target']
            distance = float(row['range'])
            counters['goals'] += 1
            if key in attempts:
                previous, gap = attempts[key]
                if t - previous < 22000 and distance > 32 and distance + 25 > gap:
                    counters['repeat'] += 1
            attempts[key] = t, distance
        if 'chase' in row:
            counters['chase_' + row['chase']] += 1
        # Pursuit samples arrive about every 250 ms. Estimate close reciprocal
        # pursuit separately from geometric circles, which also include patrol.
        if (row.get('combat') == 'pursue' and row.get('target', '0') != '0'
                and 'actor' in row and float(row.get('range', 'inf')) < 48):
            a, b = row['actor'], row['target']
            pursuits[a, b] = t
            if t - pursuits.get((b, a), -999) <= 320:
                key = tuple(sorted((a, b)))
                start, end = pairs.get(key, (t, t))
                if t - end > 400:
                    start = t
                pairs[key] = start, t
                if end - start < 1000 <= t - start:
                    counters['mutual_1s'] += 1
                counters['max_mutual_ms'] = max(counters['max_mutual_ms'], t - start)
        if row.get('pair') == 'start':
            followups[int(row['actor'])] = t, row['next'], row.get('leg')
            counters['pair_starts'] += 1
            if row.get('leg') == '3':
                counters['third_starts'] += 1
        if row.get('supply') == 'collected':
            counters['resupplies'] += 1
        if row.get('combat') == 'shot':
            counters['shots'] += 1
        if 'collected' in (row.get('loop'), row.get('supply')):
            counters['pickups'] += 1
            if 'actor' in row:
                actor = int(row['actor'])
                collected[actor] = t
                start, item, leg = followups.get(actor, (-2600, None, None))
                if 0 <= t-start < 2600 and item == row.get('target', row.get('item')):
                    counters['pair_collected'] += 1
                    if leg == '3':
                        counters['third_collected'] += 1
                    del followups[actor]
        if 'combat' in row and 'actor' in row and row.get('los') == '1':
            contact[int(row['actor'])] = t
        if row.get('steer') in ('stall', 'loop'):
            pending[int(row['actor'])] = t, tuple(map(float, row['pos'].split(',')))
        if 'steer' in row:
            counters[row['steer']] += 1
        if row.get('pose') != 'bot':
            continue
        actor = int(row['actor'])
        history = tracks[actor]
        p = tuple(map(float, row['pos'].split(',')))
        # Include raised weapons here. Keep the historical patrol proxy unchanged.
        if not int(row['hp']):
            followups.pop(actor, None)
            collected.pop(actor, None)
            contact.pop(actor, None)
        if int(row['mask']) & 51 and t-contact.get(actor,-999) <= 300:
            start, last, origin = drive.get(actor,(t,t,p))
            if t-last <= 180:
                counters['combat_move_ms'] += t-last
            if t-last > 180 or math.dist(p,origin)>1.3:
                start, origin = t,p
            elif t-start >= 300:
                counters['combat_blocked_ms'] += t-last
            drive[actor] = start,t,origin
        else:
            drive.pop(actor,None)
        if actor in pending:
            start, origin = pending[actor]
            if not int(row['hp']) or t-start>2000:
                pending.pop(actor)
            elif math.dist(origin,p)>=10:
                counters['escaped'] += 1
                pending.pop(actor)
        if history and (not 0 < t-history[-1][0] <= 180 or math.dist(p, history[-1][1]) > 12):
            blocked.discard(actor)
            paths[actor].clear()
            history.clear()
        if not int(row['hp']) or not int(row['mask']) & 51 or row.get('raised') == '1':
            blocked.discard(actor)
            paths[actor].clear()
            history.clear()
            continue
        kind = circle(paths[actor], t, p)
        if kind:
            counters["circles_" + kind] += 1
            if (2500 <= p[0] <= 2595 and 1055 <= p[1] <= 1066 and
                    1390 <= p[2] <= 1448 and line_map == "DM5"):
                counters["rocket_" + kind] += 1
            if (line_map == 'DM2' and 1986 <= p[0] <= 2082 and
                    935 <= p[1] <= 946 and 1382 <= p[2] <= 1437):
                counters['south_circles'] += 1
            counters["circles"] += 1
        if history:
            dt = t-history[-1][0]
            actors[actor] += dt
            counters['moving'] += dt
            gallery = line_map == 'DM4' and round(p[1]) == 1064
            if gallery:
                counters['gallery_ms'] += dt
            after = t-collected.get(actor,-9999) <= 3000
            if after:
                counters['post_ms'] += dt
            counters['distance'] += math.dist(p, history[-1][1])
            while history and t-history[0][0] > 6000:
                history.popleft()
            # Proxy for a blocked drive, independent of the bot's steering logic.
            for u, q in reversed(history):
                if math.dist(p, q) > 1.3:
                    blocked.discard(actor)
                    break
                if t-u >= 300:
                    if actor not in blocked:
                        counters['blocked'] += 1
                        blocked.add(actor)
                    counters['blocked_ms'] += dt
                    break
            # Low net displacement alone includes reversals. Require confinement
            # for stalls and an excursion out of the area for returns.
            if history and t-history[0][0] >= 1000:
                if all(math.dist(p, q) < 4 for u, q in reversed(history) if t-u <= 1000):
                    counters['confined'] += dt
                far = False
                for u, q in reversed(history):
                    d = math.dist(p, q)
                    if far and d < 8 and t-u >= 2000:
                        counters['return'] += dt
                        if gallery:
                            counters['gallery_return_ms'] += dt
                        if after:
                            counters['post_return_ms'] += dt
                        break
                    far |= d > 16
        history.append((t, p))
    counters['longest_quiet_ms'] = max(longest_gap, elapsed - last_shot)
    if not actors:
        raise SystemExit('no continuous movement samples')
    if counters['combat_move_ms']:
        print('combat blocked %.2f%%' % (100*counters['combat_blocked_ms']/counters['combat_move_ms']))
    if counters['post_ms']:
        print('post-pickup return %.2f%%' % (100*counters['post_return_ms']/counters['post_ms']))
    print(path, 'moving seconds by bot', {k: round(v/1000, 1) for k,v in actors.items()})
    print('speed %.2f confined %.2f%% return %.2f%%' % tuple(
        counters[k]*factor/counters['moving'] for k,factor in
        [('distance',1000),('confined',100),('return',100)]),
        {k:v for k,v in counters.items() if k not in ('moving','distance','confined','return')})


if __name__ == '__main__':
    check(sys.argv[1], int(sys.argv[2]) if len(sys.argv)>2 else 600000)
