"""Synthetic observer traces. No game or saved run required."""
from pathlib import Path
import subprocess
import sys
import tempfile

checker = Path(__file__).with_name('check-transitions.py')
empty = 'state=0 role=0 mapFlag=0 mode=0 session=0 count=0 local=0 player=0 ready=0 object=0'
active = ('state=1 role=1 mapFlag=1 mode=0 session=1 count=1 local=1 player=2 '
          'ready=1 object=1 matches=1 unique=1 identity=1')
spectator = active.replace('player=2', 'player=3')
pair = active.replace('count=1', 'count=2')
play = [empty] + [spectator]*3 + [active]*3
roster = play + [pair]*26 + [active]*3


def check(scenario, samples, passed, *options):
    rows = ['D3D observer pid=1 bots=0']
    rows.extend(f'{i*5000}ms {s}' for i, s in enumerate(samples))
    rows.append('exit=0')
    with tempfile.TemporaryDirectory() as folder:
        log = Path(folder) / 'trace.log'
        log.write_text('\n'.join(rows), encoding='utf8')
        result = subprocess.run([sys.executable, checker, log, scenario, *options],
                                capture_output=True, text=True)
    if result.returncode != (0 if passed else 1) or 'Traceback' in result.stderr:
        raise SystemExit(f'{scenario} expected pass={passed}, got {result}')


check('play', play, True)
check('teardown', play, False)
check('teardown', play + [empty]*3, True)
check('single', [empty]*6, True, '--hud-ms', '15000')
check('single', [empty]*5, False, '--hud-ms', '15000')
check('single', play, False, '--hud-ms', '5000')
check('roster', roster, True)
check('roster', play + [pair]*25 + [active]*3, False)
check('roster', roster[:-3], False)
for bad in ('identity=2', 'unique=0', 'matches=0'):
    name = bad.split('=')[0]
    altered = roster.copy()
    altered[10] = pair.replace(name + '=1', bad)
    check('roster', altered, False)
remote = pair + ' other=1 otherState=1 otherReady=1 otherObject=1'
match = play + [remote]*26 + [active]*3 + [empty]*3
check('match', match, True)
check('match', match[:-3], False)
check('match', roster + [empty]*3, False)
for replacement in ('other=2', 'otherReady=0', 'otherObject=0'):
    changed = match.copy()
    changed[15] = remote.replace(replacement.split('=')[0] + '=1', replacement)
    check('match', changed, False)
closed = empty.replace('role=0', 'role=1')
draining = closed.replace('session=0', 'session=1') + ' matches=0 unique=1 identity=0'
direct = play + [remote]*26 + [draining] + [closed]*3
check('paired-exit', direct, True)
check('match', direct, False)
check('roster', direct, False)
check('teardown', play + [closed]*3, True)
check('teardown', play + [draining]*4, False)
check('paired-exit', direct[:-1], False)
check('paired-exit', play + [remote.replace('otherState=1', 'otherState=3')]*26 + [closed]*3, False)
check('single', [closed]*5, False, '--hud-ms', '5000')
check('paired-exit', direct[:-3] + [remote] + [closed]*3, False)
check('paired-exit', direct[:-4] + [remote.replace('identity=1', 'identity=2')] + [closed]*3, False)
meta = ' selectorMatch=0 retained=0 priorRetained=0'
extended = [s + meta + (' retries=0 activity=within' if ' other=' in s else '')
            if ' session=1 ' in s else s for s in direct]
check('paired-exit', extended, True)
check('paired-exit', [s.replace('retained=0', 'retained=17') for s in extended], False)
check('paired-exit', [s + ' tickPrefix=residual' if ' local=1 ' in s else s for s in extended], True)
print('31 observer replay tests passed')
