"""Snapshot Requiem executables, deathmatch presets and map inventory."""
import argparse
import hashlib
import json
from pathlib import Path

from pe import PE

ROOT = Path(__file__).resolve().parents[1]
MODULES = ('D3D.exe', '3DFX.exe', 'Requiem.exe')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', nargs='?', type=Path,
                        default=Path('D:/games/Requiem - Avenging Angel'))
    game = parser.parse_args().game
    files = {'bin/' + name: (game / name).read_bytes() for name in MODULES}
    presets = sorted((game / 'Gamers').glob('DM*.mpc'))
    maps = sorted(p.name for p in (game / 'Maps').glob('*.jam'))
    if not presets or not maps:
        parser.error('missing DM presets or map archives')
    files.update({'Gamers/' + p.name: p.read_bytes() for p in presets})
    files['maps.txt'] = ('\n'.join(maps) + '\n').encode()
    hashes = {name: hashlib.sha256(data).hexdigest() for name, data in files.items()}
    manifest = json.dumps(hashes, sort_keys=True, indent=2) + '\n'
    key = 'requiem-' + hashlib.sha256(manifest.encode()).hexdigest()[:16]
    build = ROOT / 'vendor' / key
    for name, data in files.items():
        path = build / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    (build / 'manifest.json').write_text(manifest, encoding='utf-8')
    analysis = build / 'analysis'
    analysis.mkdir(exist_ok=True)
    for name in MODULES:
        pe = PE(str(build / 'bin' / name))
        with (analysis / (name + '.strings.tsv')).open('w', encoding='utf-8') as out:
            for rva, kind, value in pe.strings(4):
                print(hex(rva), kind, value.replace('\t', r'\t'), sep='\t', file=out)
    (build.parent / 'current').write_text(key + '\n', encoding='ascii')
    print(build)


if __name__ == '__main__':
    main()
