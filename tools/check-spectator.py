"""Check the initial private DM1 spectator interval, including a live log."""
from collections import Counter
from pathlib import Path
import sys


def check(run):
    observer = (run / 'requiembot.log').read_text().split('D3D observer pid=')[-1]
    if 'session=1 count=5 local=1 player=3 ready=1 object=1' not in observer:
        raise SystemExit('missing spectator with four bots')
    models, equipped, clips, shots = set(), {}, Counter(), Counter()
    recent, post, unknown, equipped_models = {}, Counter(), Counter(), Counter()
    previous, strides = {}, Counter()
    meshes = Counter()
    watching = False
    lines = (run / 'dm1-bot.log').read_text().splitlines(keepends=True)
    for line in lines:
        if not line.endswith('\n'):
            break  # An active match can end the read partway through a sample.
        line = line.rstrip()
        if line.startswith('camera player='):
            if line != 'camera player=3':
                break
            watching = True
        if not watching or not line.startswith(('pose=bot ', 'actor=', 'power=')):
            continue
        row = dict(part.split('=', 1) for part in line.split() if '=' in part)
        actor = int(row['actor'])
        if 'pose' in row:
            models.add((actor, row['model']))
            weapon = int(row['equipped'])
            if 'mesh' in row and int(row['hp']) and weapon:
                meshes[weapon, int(row['mesh'])] += 1
            if weapon and equipped.get(actor) != weapon:
                print(row['ms'], 'bot', actor, 'equipped', weapon)
                equipped[actor] = weapon
            slot = int(row['slot'])
            if row.get('raised') == '1' and slot == 68 and int(row['hp']):
                pos = tuple(map(float, row['pos'].split(',')))[::2]
                stamp, phase = int(row['ms']), float(row['phase'])
                if actor in previous:
                    old, origin, start = previous[actor]
                    if 0 < stamp-old <= 150 and pos != origin and phase > start:
                        strides[actor] += 1
                previous[actor] = stamp, pos, phase
            else:
                previous.pop(actor, None)
            clips[slot] += 1
            equipped_models[weapon, int(row['model'])] += 1
            if not int(row['hp']):
                recent.pop(actor, None)
            elif actor in recent and 0 < int(row['ms']) - recent[actor] <= 200:
                # Count each sample once, even during overlapping rifle bursts.
                post[slot] += 1
                if slot == -1:
                    unknown[int(row['clip'])] += 1
        elif row.get('combat') == 'shot' or 'power' in row or row.get('los') == '1':
            if int(row['target']) == 0:
                raise SystemExit('spectator targeted')
            if row.get('combat') == 'shot':
                recent[actor] = int(row['ms'])
                shots[actor, int(row['weapon'])] += 1
    print('models', sorted(models), 'clip offsets', dict(clips), 'shots', dict(shots))
    print('equipment/model samples', dict(equipped_models))
    if meshes:
        print('live equipped/held mesh samples', dict(meshes))
    print('live samples within 200 ms of fire', dict(post), 'unclassified pointers', dict(unknown))
    print('moving fire with displacement and advancing phase', dict(strides))
    if set(equipped) != {1, 2, 3, 4} or not shots:
        raise SystemExit('waiting for all four equipment samples and combat')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
