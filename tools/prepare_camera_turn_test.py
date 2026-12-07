"""Pin and extract the private native body-turn path for an offline fixture."""
from pathlib import Path
import hashlib
import json
import re
import struct
from check_initializer_seeds import read, cfg

assert read(0x1076b0, 6) == bytes.fromhex('81ec8c000000')
assert read(0x10795d, 3) == bytes.fromhex('c21000')
assert read(0x2b2c90, 28) == b'body_controller::rotate_body'
assert read(0x2b31dc, len(b'bs_locomotion::update\0')) == b'bs_locomotion::update\0'
assert read(0x10f93d, 6) == bytes.fromhex('c7008ccc2800')
assert cfg['symbols']['_CIacos'] == 0x1f346c
assert cfg['symbols']['crt_acos'] == 0x1f3489
for site, target in [(0x110fe7, 0x1102a0), (0x110383, 0x1076b0),
                     (0x42dca, 0x1d5500)]:
    assert read(site, 1) == b'\xe8'
    assert site + 5 + struct.unpack('<i', read(site + 1, 4))[0] == target

parts = [0x1076b0, 0x1d5500, 0x35be0, 0x35c20, 0x35c80, 0x4f450,
         0x1d5640, 0x1d5780, 0x1d4f80]
external = [0x1d730]
host = [0x1f346c]
sources = '\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
output = ['// Private original translated code; do not distribute.\n']
for address in parts + external + host:
    output.append(f'X86_FUNC(sub_{address:08X});\n')
for address in parts:
    name = f'sub_{address:08X}'
    match = re.search(r'X86_FUNC\(__imp__' + name + r'\) \{.*?\n\}', sources, re.S)
    assert match, name
    output.append(match[0].replace('__imp__' + name, name) + '\n')
constants = set()
for line in ''.join(output).splitlines():
    if 'X86_MEM' not in line:
        continue
    match = re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)', line)
    if match:
        address = int(match[1], 16)
        constants.add(address)
        if 'X86_MEMF64' in line:
            constants.add(address + 4)
output.append('void LoadNativeConstants() {\n')
for address in sorted(constants):
    try:
        value = struct.unpack('<I', read(address, 4))[0]
    except ValueError:
        continue
    output.append(f'    W(0x{address:x}, uint32_t(0x{value:08x}));\n')
output.append('}\n')
Path('analysis/camera_turn_native_fixture.inc').write_text(''.join(output))
ranges = [(0x1076b0, 0x107960), (0x1102a0, 0x11038f), (0x110ec0, 0x110fff),
          (0x10f930, 0x10f9a0), (0x42d75, 0x42dcf)]
Path('analysis/camera-turn-native-witness.json').write_text(json.dumps({
    'original_ranges': [{'start': hex(a), 'end': hex(b), 'sha256': hashlib.sha256(read(a, b-a)).hexdigest()}
                        for a, b in ranges],
    'fixture_functions': [hex(a) for a in parts],
    'production_math_source': 'sdk/runtime/xdk/crt_math.cpp',
    'production_math_sha256': hashlib.sha256(Path('sdk/runtime/xdk/crt_math.cpp').read_bytes()).hexdigest(),
    'production_math_bindings': {'_CIacos': hex(cfg['symbols']['_CIacos']), 'crt_acos': hex(cfg['symbols']['crt_acos'])},
    'unreached_parent_paths': [hex(a) for a in external],
}, indent=2) + '\n')
print('PASS: exact native turn, locomotion caller/constructor, and camera yaw call contracts; private fixture extracted')
