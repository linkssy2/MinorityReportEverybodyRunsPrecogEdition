"""Extract private original translated look-at functions for the camera fixture."""
from pathlib import Path
import re
import struct
import check_camera_contract
from check_initializer_seeds import read

parts = {0x1d380: 1, 0x1d530: 1, 0x29a50: 2, 0x35be0: 3, 0x35c20: 3, 0x35c80: 3,
         0x3de00: 4, 0x3e6a0: 4, 0x3fd30: 4, 0x3fc90: 4, 0x49230: 5,
         0x4f450: 6, 0xaec10: 16, 0x1d4e20: 47, 0x1d5290: 47, 0x1d5c30: 47}
external = [0x1d730, 0xaed20, 0xb01f0]
output = ['// Private generated fixture; do not distribute original game code.\n']
for address in list(parts) + external:
    output.append(f'X86_FUNC(sub_{address:08X});\n')
for address, part in parts.items():
    source = Path(f'generated/game/x86_recomp.{part}.cpp').read_text()
    name = f'sub_{address:08X}'
    match = re.search(r'X86_FUNC\(__imp__' + name + r'\) \{.*?\n\}', source, re.S)
    assert match, name
    body = match[0].replace('__imp__' + name, name)
    output.append(body + '\n')
# Execute the original two collision-call argument builders, with only their
# geometry solver leaves controlled by the test. The whole424D0 byte contract
# is pinned above; no rewritten argument construction stands in for native code.
source = Path('generated/game/x86_recomp.5.cpp').read_text()
collision = source[source.index('loc_0004335E:\n'):source.index('loc_000434FB:\n')]
assert collision.count('MinorityShoulderPosition(ctx, base)') == 1
collision = collision.replace('MinorityShoulderPosition(ctx, base)', 'HeightPosition(ctx, base)')
prefix = '\tX86_LOAD_FLAGS();\n\tuint32_t ca=0, cb=0;\n'
output.extend([
    'void HeightPosition(X86Context&, uint8_t*);\n',
    'X86_FUNC(sub_0004AE80);\nX86_FUNC(sub_0004AFD0);\nX86_FUNC(sub_0004B020);\n',
    'X86_FUNC(NativeHeightCollision) {\n' + prefix + collision +
    'loc_000434FB:\nloc_00043534:\n\tX86_SAVE_FLAGS();\n}\n',
])
history = source[source.index('\t// 00043A41 '):source.index('\t// 00043A61 ')]
transition = source[source.index('loc_000434FB:\n'):source.index('loc_00043534:\n')]
assert 'MinorityShoulderCollisionTransition(ctx, base)' in transition
output.append('X86_FUNC(NativeCollisionTransition) {\n' + prefix + transition + 'loc_00043534:\n\tX86_SAVE_FLAGS();\n}\n')
reset = source[source.index('\t// 00043A26 '):source.index('loc_00043A41:\n')]
assert 'MinorityShoulderCornerReset(ctx, base)' in reset
output.append('X86_FUNC(sub_000416B0);\nX86_FUNC(NativeCornerReset) {\n' + prefix + reset + 'loc_00043A41:\n\tX86_SAVE_FLAGS();\n}\n')
output.append('X86_FUNC(NativeHeightHistory) {\n' + prefix + history + '\tX86_SAVE_FLAGS();\n}\n')
constant_addresses = set()
for line in ''.join(output).splitlines():
    if 'X86_MEM' not in line:
        continue
    match = re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)', line)
    if match:
        address = int(match[1], 16)
        constant_addresses.add(address)
        if 'X86_MEMF64' in line:
            constant_addresses.add(address + 4)
output.append('void LoadNativeConstants() {\n')
for address in sorted(constant_addresses):
    try:
        value = struct.unpack('<I', read(address, 4))[0]
    except ValueError:  # Original BSS is zero-initialized by the fixture.
        continue
    output.append(f'    W(0x{address:x}, uint32_t(0x{value:08x}));\n')
output.append('}\n')
Path('analysis/camera_native_fixture.inc').write_text(''.join(output))
print('PASS: extracted actual original orientation, normalization, matrix-copy and transform helpers')
