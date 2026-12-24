"""Check passive D3D samples. Confirm game UI and scenario separately."""
import argparse
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('log', type=Path)
parser.add_argument('scenario', choices=['play', 'teardown', 'single', 'roster', 'match', 'paired-exit'])
parser.add_argument('--hud-ms', type=int, help='First visually confirmed campaign HUD time')
args = parser.parse_args()
if args.scenario == 'single' and (args.hud_ms is None or args.hud_ms <= 0):
    parser.error('single requires --hud-ms from the game observation')
lines = args.log.read_text(encoding='utf-8-sig').splitlines()
if not lines or not re.fullmatch(r'D3D observer pid=\d+ bots=0', lines[0]) or not lines[-1].startswith('exit='):
    raise SystemExit('Expected one completed observer run')

host = 'state=1 role=1 mapFlag=1 mode=0 session=1 count=1 local=1'
spectator = host + ' player=3 ready=1 object=1'
active = host + ' player=2 ready=1 object=1'
empty = 'state=0 role=0 mapFlag=0 mode=0 session=0 count=0 local=0 player=0 ready=0 object=0'
expected = [spectator, active]
if args.scenario == 'teardown':
    expected.append(empty)
if args.scenario == 'single':
    expected = [empty]
direct = args.scenario == 'paired-exit'
paired = args.scenario in ('roster', 'match', 'paired-exit')
if paired:
    expected += [active.replace('count=1', 'count=2'), active]
if direct:
    expected.pop()  # Whole match closes while the second player is still listed.
if args.scenario in ('match', 'paired-exit'):
    expected.append(empty)
other = None
tracking = any(' matches=' in line for line in lines) or paired
identity = None
start = previous = None
stage = 0
draining = False
for row in lines[1:-1]:
    timestamp, sample = row.split('ms ', 1)
    if ' selectorMatch=' in sample:
        sample, meta = sample.split(' selectorMatch=', 1)
        pattern = r'[01] retained=(?:[0-9]|1[0-6]) priorRetained=[01]'
        if ' other=' in sample:
            pattern += r' retries=[0-9]+ activity=(?:unset|within|over)'
        pattern += r'(?: tickPrefix=(?:absent|queued|residual|unknown))?'
        if ' session=1 ' not in sample or not re.fullmatch(pattern, meta):
            raise SystemExit('Malformed observation: ' + row)
    now = int(timestamp)
    if previous is not None and now <= previous:
        raise SystemExit('Non-increasing time')
    if tracking and args.scenario != 'single':
        sample, _, fields = sample.partition(' matches=')
        fields, _, details = fields.partition(' other=')
        if args.scenario in ('match', 'paired-exit') and sample == expected[2]:
            remote = re.fullmatch(r'([1-9][0-9]*) otherState=([0-9]+) otherReady=([0-9]+) otherObject=([01])', details)
            if not remote or (other and other != remote[1]):
                raise SystemExit('Missing or changed second player: ' + row)
            other = remote[1]
            if remote.groups()[1:] != ('1', '1', '1'):
                start = None
                sample = 'joining'
        if identity is None and sample == spectator:
            identity = fields
        if identity is not None and stage < (3 if direct else 4 if paired else 2):
            if not re.fullmatch(r'1 unique=1 identity=[1-9][0-9]*', fields) or fields != identity:
                raise SystemExit('Lost or changed local identity: ' + row)
            if previous is not None and now - previous > 6500 and stage:
                raise SystemExit('Missing identity samples: ' + row)
            if paired and sample not in (spectator, active, expected[2]) and sample != 'joining':
                raise SystemExit('Unexpected roster: ' + row)
    if args.scenario == 'single' and sample != empty:
        if not (row == lines[-2] and sample == 'unreadable'):
            raise SystemExit('Unexpected single-player sample: ' + row)
    if args.scenario == 'single' and now < args.hud_ms:
        previous = now
        continue
    if direct and stage == 3:
        if sample == expected[2] and fields == identity and not draining:
            pass
        elif sample in (empty, empty.replace('role=0', 'role=1'),
                        empty.replace('session=0', 'session=1').replace('role=0', 'role=1')):
            draining = True
        else:
            raise SystemExit('Unexpected paired exit: ' + row)
    raw = sample
    # Quit clears the session before the role field resets.
    if args.scenario in ('teardown', 'match', 'paired-exit') and sample == empty.replace('role=0', 'role=1'):
        sample = empty
    if stage < len(expected):
        if sample != expected[stage]:
            start = None
        elif start is None or now - previous > 6500:
            start = now
        elif now - start >= (125000 if paired and stage == 2 else 10000):
            print(start, now, raw)
            stage += 1
            start = None
    previous = now
if stage != len(expected):
    raise SystemExit('Missing stable interval: ' + expected[stage])
