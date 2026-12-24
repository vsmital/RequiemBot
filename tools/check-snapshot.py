"""Verify the current snapshot and print deathmatch rotations."""
import hashlib
import json
from pathlib import Path

vendor = Path(__file__).resolve().parents[1] / 'vendor'
build = vendor / (vendor / 'current').read_text().strip()
manifest = (build / 'manifest.json').read_text()
if build.name != 'requiem-' + hashlib.sha256(manifest.encode()).hexdigest()[:16]:
    raise SystemExit('Manifest does not match snapshot ID')
files = json.loads(manifest)
for name, digest in files.items():
    if hashlib.sha256((build / name).read_bytes()).hexdigest() != digest:
        raise SystemExit('Hash mismatch: ' + name)
maps = set((build / 'maps.txt').read_text().lower().splitlines())
for name in sorted(files):
    if not name.startswith('Gamers/'):
        continue
    lines = (build / name).read_text(encoding='ascii').splitlines()
    count = int(lines[1])
    rotation = lines[2:2 + count]
    if count < 1 or len(lines) != count + 11:
        raise SystemExit('Unexpected preset layout: ' + name)
    for level in rotation:
        if level.lower() + '.jam' not in maps:
            raise SystemExit(f'{name}: missing archive for {level}')
    print(name, *rotation)
print(build.name, len(files), 'verified files')
