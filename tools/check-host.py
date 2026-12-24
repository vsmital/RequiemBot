"""Verify passive DM1 log evidence. Map choice and HUD require visual confirmation."""
import argparse
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('log', type=Path)
lines = parser.parse_args().log.read_text(encoding='utf-8-sig').splitlines()
if not lines or not re.fullmatch(r'D3D observer pid=\d+ bots=0', lines[0]):
    raise SystemExit('Missing observer header')
if not lines[-1].startswith('exit='):
    raise SystemExit('Incomplete run')

baseline = 'state=0 role=0 mapFlag=0 mode=0 session=0 count=0 local=0'
host = 'state=1 role=1 mapFlag=1 mode=0 session=1 count=1 local=1'
seen_menu = False
start = previous = None
longest = 0
for line in lines[1:-1]:
    time, fields = line.split('ms ', 1)
    fields = fields.partition(' player=')[0]
    now = int(time)
    if previous is not None and now <= previous:
        raise SystemExit('Non-increasing time')
    if fields == baseline:
        seen_menu = True
    if seen_menu and fields == host:
        if start is None or now - previous > 6500:
            start = now
        longest = max(longest, now - start)
    else:
        start = None
    previous = now
if longest < 10000:
    raise SystemExit('No stable solo host interval after baseline')
print(f'Baseline followed by {longest} ms of matching host samples')
