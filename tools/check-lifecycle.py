"""Check static lifecycle evidence against the documented D3D snapshot."""
import argparse
import hashlib
import struct
from pathlib import Path

from pe import PE

vendor = Path(__file__).resolve().parents[1] / 'vendor'
build = vendor / (vendor / 'current').read_text().strip()
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--image', type=Path, default=build / 'bin' / 'D3D.exe')
pe = PE(str(parser.parse_args().image))
if hashlib.sha256(pe.data).hexdigest() != '18db8cae2e2c3975175fb0e36f253b67d9354bae21b08634deeb1276bccbc0e6':
    raise SystemExit('No lifecycle evidence for this D3D build')


def check(at, actual, expected):
    if actual != expected:
        raise SystemExit(f'{at:#x}: got {actual!r}, expected {expected!r}')


def resource_entries(offset):
    start = resources + (offset & 0x7fffffff)
    count = sum(struct.unpack('<HH', pe.bytes(start + 12, 4)))
    return dict(struct.iter_unpack('<II', pe.bytes(start + 16, count * 8)))


resources = pe.dirs[2][0]
blocks = resource_entries(resource_entries(0)[6])


def resource_label(key):
    block = resource_entries(blocks[1 + key // 16])
    pos = pe.u32(resources + next(iter(block.values())))
    for _ in range(key % 16 + 1):
        size = 2 * struct.unpack('<H', pe.bytes(pos, 2))[0]
        pos += 2 + size
    return pe.bytes(pos - size, size).decode('utf-16le')


for key, label in [(0x6c3, 'DeathMatch'), (0x6c7, 'Team-DM')]:
    check(key, resource_label(key), label)
    print(hex(key), label)

for path in sorted((build / 'Gamers').glob('DM*.mpc')):
    value = int(path.read_text().splitlines()[0])
    target = pe.u32(0xd8eb8 + 4 * (value - 1)) - pe.base if 1 <= value <= 4 else 0xd8e0b
    check(target, pe.bytes(target, 1), b'\x6a')
    print(path.name, value, '-> setter argument', pe.bytes(target + 1, 1)[0])

tables = {
    0x127ec0: {0x10: 0x91c90, 0x18: 0x91d50, 0x20: 0x92f80, 0x44: 0x90c20, 0x50: 0x90e90},
    0x127f54: {4: 0x8e620, 12: 0x8e820},
    0x127fb0: {8: 0x93ee0},
}
for table, slots in tables.items():
    for offset, target in slots.items():
        check(table + offset, pe.u32(table + offset), pe.base + target)

calls = {
    0xd7e68: 0xd8bc0, 0xd7e72: 0xd8de0, 0xd8e0f: 0x93340,
    0xd7edd: 0x90870, 0xd28fd: 0x8feb0, 0x94724: 0x8feb0,
    0xd2bb2: 0x948d0, 0xd2e32: 0x948d0, 0xd2c48: 0x94810,
    0x9451e: 0x96380, 0x9639e: 0x8ffe0, 0x963ae: 0x8e2a0, 0x963b6: 0x8eb50,
    0x90c88: 0x902f0, 0x90ca7: 0x8e2a0, 0x9363a: 0x902f0, 0x9365a: 0x8e2a0,
    0x92f94: 0x95850, 0x9455d: 0x95850, 0x94846: 0x95850, 0x958dc: 0xa7ca0,
    0x8e881: 0x8e920, 0x8e892: 0x8e580, 0x93f04: 0xac170,
}
for site, target in calls.items():
    check(site, pe.bytes(site, 5), b'\xe8' + struct.pack('<i', target - site - 5))
print(len(calls), 'direct calls and', sum(map(len, tables.values())), 'table entries verified')

# Control labels, virtual dispatch and combat lifecycle.
for index, expected in enumerate(('Forward', 'Backward', 'Move Left', 'Move Right',
                                  'Jump/Up', 'Crouch/Down', 'Rotate Left', 'Rotate Right',
                                  'Look Up', 'Look Down', 'Look Center', 'Run', 'Strafe',
                                  'Free Look', 'Fire')):
    at = 0x1373c8 + 8 * index
    key = pe.u32(at + 4)
    check(at, pe.u32(at), index)
    check(at + 4, key, 0x640 + index)
    check(key, resource_label(key), expected)

control_slots = {
    0x127f84: 0x933e0, 0x1280c0: 0xa9370, 0x1280c8: 0xa8aa0,
    0x1280cc: 0xa8a90, 0x1282e0: 0xa9700, 0x97b48: 0x976e6,
}
for slot, target in control_slots.items():
    check(slot, pe.u32(slot), pe.base + target)

control_calls = {
    0x92434: 0xaa250, 0x92454: 0x8c000, 0x92462: 0x974d0,
    0x93401: 0x97dc0, 0x92fcf: 0x91620, 0x92fe9: 0x974d0,
    0x9209b: 0x97e00, 0x920a9: 0x97450, 0x920b8: 0x97b70,
    0xa8a98: 0xaa830, 0xaa8b6: 0xaa8c0, 0xa973a: 0xabe20,
    0xaa858: 0x97e60, 0xaa891: 0xabc90, 0x97fa3: 0xa8de0,
    0x97bf6: 0x971d0, 0x97c2f: 0x94e10, 0x9511f: 0x8da80,
    0x975fc: 0x93ea0, 0x97361: 0x96a30,
}
for site, target in control_calls.items():
    check(site, pe.bytes(site, 5), b'\xe8' + struct.pack('<i', target - site - 5))

instructions = {
    0x97747: '898fac020000',       # current input
    0xaa844: 'f6c504',             # test ch, 4
    0xabd0a: 'c7461864000000',     # health reset
    0x9763d: 'c786ac00000001000000',
    0x9513b: '83f814',             # retry comparison
    0x97385: '81fac0d40100',       # age comparison
}
for site, code in instructions.items():
    expected = bytes.fromhex(code)
    check(site, pe.bytes(site, len(expected)), expected)
print('Controls: 15 labels,', len(control_slots), 'slots,', len(control_calls),
      'calls and', len(instructions), 'instructions verified')

# Menu dispatch and player ownership paths.
for label, resource, action, target in [('Play', 0x582, 101, 0x942cc),
                                        ('Quit', 0x585, 102, 0x942f9)]:
    check(resource, resource_label(resource), label)
    slot = pe.bytes(0x943d0 + action - 100, 1)[0]
    check(action, pe.u32(0x943a8 + 4 * slot), pe.base + target)
for message, target in [(2, 0x9792a), (3, 0x97a03)]:
    entry = 0x97b38 + 4 * (message - 1)
    check(entry, pe.u32(entry), pe.base + target)
for site, code in {
    0x8e293: '8b848138010000',
    0x8e2f8: '83f9107d14',
    0x8e311: '8b47088b8e30010000',
    0x90433: '897d08',
    0x8eb55: '89b1f0010000',
    0x942f9: 'c7054c775c0005000000',
    0xd2cdf: 'e8cc1bfcff',
    0x948b8: '8981100200008b01ff20',
    0x90169: '891548f35d00',
    0x9044c: 'c7858400000003000000',
    0x92223: '83b88400000003',
    0x9794c: 'c7868400000002000000',
    0x97996: 'c7868400000001000000',
    0x90123: '8998f0010000',
    0x8e31e: '89bef0010000',
    0x9176c: 'c7860801000000000000',
}.items():
    check(site, pe.bytes(site, len(bytes.fromhex(code))), bytes.fromhex(code))
print('Play and Quit dispatch, player states, local selection and session clearing verified')

for site, code in {
    0x8e314: '8b8e300100003bc17506',
    0x8e5a5: '8b9688010000',
    0x8e607: '89bc968c010000',
    0x95124: '8b96e8000000',
    0x97647: 'c786e800000000000000',
    0x97375: '8b0df00454008b868c000000',
    0x93ecd: '89868c0000005ec20400',
    0x8da5e: '8b560852508b08ff5124',
    0x8e536: '8b883401000089ac8838010000',
    0x93d43: '8b8eb0000000',
}.items():
    check(site, pe.bytes(site, len(bytes.fromhex(code))), bytes.fromhex(code))
print('Selection comparison, retention, retries, activity and identity disposal verified')
for site, code in {
    0x8cc34: '6a09518d4c24245150ff5264',
    0x8cd38: '6a01528d5424245250ff5164',
    0x90580: '8b78088b580c',
    0x90617: '8b4c24105655538b1157ff5230',
    0x92fca: '8b44240850e84ce6ffff',
    0x92fd8: '8b4c24148b5424105051528d8e44020000e8e24400005ec21000',
    0x90f07: '56ff52248b8f08010000568b01ff500c',
    0x127ef0: 'c02f4900',
    0x127f04: '200c4900',
    0x127f10: '900e4900',
}.items():
    check(site, pe.bytes(site, len(bytes.fromhex(code))), bytes.fromhex(code))
print('All-recipient receive, sender dispatch and system event slots verified')
for site, code in {
    0x94e51: '8b1514c25c00',
    0x94e60: '89742414c64424180b89542419',
    0x94eb8: '88442426',
    0x95108: '8d8b640a0000e87d62ffff',
    0x8b3a5: '8d7844c1e902',
    0x8b3b6: '899044010000',
    0x8ba81: '8b8e440100008d464489442414894c241889be44010000',
    0x8baf9: '3bdf75788d44241c8bcd50',
    0x951ba: '83f90b7422',
    0x951e9: '898b240c0000',
    0x95385: 'c700feffffff',
    0x95727: 'c78424ac000000feffffff',
    0x95742: '888424b4000000',
    0x97606: '83f8fe89442410',
    0x97635: '3b0d14c25c007514c786ac00000001000000',
}.items():
    check(site, pe.bytes(site, len(bytes.fromhex(code))), bytes.fromhex(code))
check(0x1319b8, pe.bytes(0x1319b8, 12), b'maps\\%s.jam\0')
print('Tick0 header, local buffer, reply marker and token comparison verified')
for site, code in {
    0x94ee9: '8845ff', 0x94f08: '884500', 0x94f13: '66894d00',
    0x94f76: '885500', 0x94fd3: '884d00', 0x94fe2: '884500', 0x95006: '8845ff',
    0x9507e: '8907c7450000000000',
    0x950c5: 'c745000000000083c5048bcd2bca8d54241c2bea890f',
    0x955f4: '3d000200007319', 0x95630: '3d000200007319',
    0x92fee: '5ec21000', 0x8e588: '8b87b00000008b501483ca11895014',
    0x8be96: '894424148b867801000089442418', 0x8bb0d: '89be78010000',
    0x97996: 'c7868400000001000000', 0x900dd: '8b4514518b0d44',
    0x900f9: 'ff5218', 0x8db21: 'ff5668', 0x8e66f: 'ff10', 0x8e74a: 'ff5110',
    0x97b3c: '2a794900', 0x8ff46: 'c744241400100000', 0x900d8: 'b900010000',
    0x9450e: '6a02', 0x94717: '6a01', 0x94e88: '68680b5e00', 0x94e95: 'be680b5e00',
}.items():
    check(site, pe.bytes(site, len(bytes.fromhex(code))), bytes.fromhex(code))
print('Tick0 body, Play, transport, host map and session policy verified')
