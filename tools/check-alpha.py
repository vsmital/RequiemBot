"""Check the default four-bot player configuration in a local DM1 package run."""
from collections import Counter
from pathlib import Path
import re
import sys

run = Path(sys.argv[1])
lines = (run / 'dm1-bot.log').read_text().splitlines()
for marker in ('DM1 build verified', 'local-only session selected',
               'active host pathMatch=1 tokenMatch=1', 'active bots=4'):
    if marker not in lines:
        sys.exit(f'Missing {marker}')
if lines.count('local registration result=0') != 4 or sum(
        line.startswith('Tick0 size=60 parsed=60 ') for line in lines) != 4:
    sys.exit('Expected four local registrations and map handshakes')
if any(line.startswith('test Quit') for line in lines) or list(run.glob('*.dmp')):
    sys.exit('Unexpected timed quit or crash dump')
if not any('count=5 local=1 player=2 ready=1 object=1' in line
           for line in (run / 'requiembot.log').read_text().splitlines()):
    sys.exit('No active host in the five-player roster')
shots = Counter()
elapsed = 0
for line in lines:
    shot = re.match(r'actor=(\d+) target=\d+ combat=shot ', line)
    if shot:
        shots[int(shot[1])] += 1
    arena = re.match(r'arena ms=(\d+) ', line)
    if arena:
        elapsed = max(elapsed, int(arena[1]))
if elapsed < 40000 or set(shots) != {1, 2, 3, 4}:
    sys.exit(f'Incomplete exercise after {elapsed} ms, shots {shots}')
print(f'DM1 package passed at {elapsed} ms, shots {sum(shots.values())} {dict(shots)}')
