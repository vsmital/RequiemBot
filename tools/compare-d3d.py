"""Read-only comparison of the two known Requiem D3D images."""
import argparse
import hashlib
import struct
import zipfile
from pathlib import Path
from pe import PE


def resources(pe):
    base = pe.dirs[2][0]
    leaves = {}

    def walk(offset, path):
        if len(path) >= 3:
            raise ValueError('unexpected resource depth')
        h = pe.bytes(base + offset, 16)
        for i in range(sum(struct.unpack_from('<HH', h, 12))):
            entry = base + offset + 16 + i * 8
            key, value = struct.unpack('<II', pe.bytes(entry, 8))
            if key >> 31:
                addr = base + (key & 0x7fffffff)
                length, = struct.unpack('<H', pe.bytes(addr, 2))
                key = pe.bytes(addr + 2, length * 2).decode('utf-16le')
            name = path + (key,)
            if value >> 31:
                walk(value & 0x7fffffff, name)
            else:
                rva, size = struct.unpack('<II', pe.bytes(base + value, 8))
                if name in leaves or pe.bytes(rva, size) is None:
                    raise ValueError('invalid resource')
                leaves[name] = pe.bytes(rva, size)
    walk(0, ())
    return leaves


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('backup')
parser.add_argument('patched')
parser.add_argument('--hashdb', type=Path, help='Local English GOG 1449581489 database')
args = parser.parse_args()
if args.hashdb:
    with zipfile.ZipFile(args.hashdb) as archive:
        info = archive.getinfo('goggame-1449581489.hashdb')
        if info.file_size != 12 + 2373 * 1056:
            raise SystemExit('Unknown local GOG database size')
        data = archive.read(info)
    if struct.unpack_from('<III', data) != (12, 1, 2373):
        raise SystemExit('Unknown local GOG database format')
    hashes = {data[i:i+1024].split(b'\0')[0].lower(): data[i+1024:i+1056]
              for i in range(12, len(data), 1056)}
    for index, name in enumerate(('Requiem.exe', 'D3D.exe', '3DFX.exe', 'SysInfo.exe')):
        backup = Path(args.backup).with_name(f'{index}.bak')
        if index == 1 and not backup.samefile(args.backup):
            raise SystemExit('Expected the RCP files/1.bak layout')
        md5 = hashlib.md5(backup.read_bytes(), usedforsecurity=False).hexdigest()
        if hashes.get(name.lower().encode()) != md5.encode():
            raise SystemExit(f'Local GOG checksum mismatch: {name}')
        print(name, md5, 'matches local GOG database')
a, b = PE(args.backup), PE(args.patched)
for pe, expected in [(a, 'f472aa5f1ebf5a2b40346b6a530f9a97d2bce72fb1865fb3fd1b4be7fa990b76'),
                     (b, '18db8cae2e2c3975175fb0e36f253b67d9354bae21b08634deeb1276bccbc0e6')]:
    digest = hashlib.sha256(pe.data).hexdigest()
    print(digest, len(pe.data), hex(pe.entry))
    if digest != expected:
        raise SystemExit('Unknown image, comparison limited to recorded RCP build')
diff = [i for i, (x, y) in enumerate(zip(a.data, b.data)) if x != y]
print('Header offsets:', [hex(i) for i in diff if i < a.sections[0].raw])
for section in a.sections:
    print(section.name, sum(section.raw <= i < section.raw + section.rsize for i in diff))
x, y = resources(a), resources(b)
print('Resources:', len(x), len(y))
for key in x.keys() | y.keys():
    if x.get(key) != y.get(key):
        print('Changed:', key, len(x.get(key, b'')), len(y.get(key, b'')))
