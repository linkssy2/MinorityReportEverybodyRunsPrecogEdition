"""Original-XBE byte witnesses for diagnostic-only AI path probes."""
import hashlib
import struct
from check_initializer_seeds import read, cfg

hooks = {h['at']: h['call'] for h in cfg['hook']}
for address, name in {
    0xF13DA: 'MinorityProgressionPathBuilt',
    0xF0B14: 'MinorityProgressionPathSample',
    0xF0F44: 'MinorityProgressionPathFinish',
    0xCC1A0: 'MinorityProgressionWaypointEnd',
}.items():
    assert hooks.get(address) == name, (hex(address), name)
for address, witness in {
    0xF13DA: '8d4c2458e88d71fcff',
    0xF0B14: '3bef0f8426040000',
    0xF0F44: '804e12048b442410',
    0xCC1A0: '568b742408578bf9',
    0xF0990: '83ec4c53555657894c2410',
    0xF12B0: '83ec4c8b442454535556578b7c2460',
    0xF138A: '8b44246cd95c24143bc38b54246852',
    0xF13C1: '3ac3740c8d54241c528bcee8af',
    0xF13D1: '395e387504804e1204',
    0xF7C74: '89500c668b54240866895010',
    0xF0B29: '3bea0f8411040000',
    0xF0B53: '8b742410d9462cd8642414d85e24dfe0f6c4410f8566030000',
    0xCC1B3: '8b481050680303000051e8be61f9ff',
    0x6E0C2: '8b44241050680106000057e87e42ffff',
}.items():
    expected = bytes.fromhex(witness)
    assert read(address, len(expected)) == expected, (hex(address), read(address, len(expected)).hex())
assert struct.unpack('<I', read(0x6E6D8 + 3 * 4, 4))[0] == 0x6E068
assert read(0x29EFC4, 15) == b'OnWaypointDone\0'
assert read(0x29EFE0, 10) == b'OnAlerted\0'
assert read(0x29F04C, 18) == b'OnWaypointReached\0'
for address, size in [(0xF0990, 0x62A), (0xF12B0, 0x13F), (0xCC1A0, 0x53)]:
    print(f'original {address:08X}+{size:X} sha256={hashlib.sha256(read(address, size)).hexdigest()}')
print('PASS: original AI path constructor/update/completion, actor waypoint dispatch and diagnostic config hooks')
