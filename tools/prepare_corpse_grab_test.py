"""Extract bounded private native corpse carry/release lifecycle code."""
from pathlib import Path
import hashlib
import json
import re
import struct

root = Path(__file__).resolve().parents[1]
image = (root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(image).hexdigest() == '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
base = struct.unpack_from('<I', image, 0x104)[0]
count, table = struct.unpack_from('<II', image, 0x11c)
sections = [struct.unpack_from('<6I', image, table-base+i*56) for i in range(count)]
def read(va, size):
    for _, start, _, raw, length, _ in sections:
        if start <= va and va+size <= start+length:
            return image[raw+va-start:raw+va-start+size]
    raise ValueError(hex(va))

assert read(0x28d018,16) == struct.pack('<4I',0x126ac0,0x1206c0,0x11ff80,0x120ce0)
assert read(0xbabf1,2) == b'\x6a\x1b'
assert read(0xb91fb,8)[4:] == struct.pack('<I',0xbbf10)
assert read(0x6d364,6) == bytes.fromhex('f6413c017526')
sources = '\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts = {int(m[1],16):m[0].replace('__imp__sub_','sub_') for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',sources,re.S)}
selected = {0x1206c0,0x11a60,0x113b0,0x1c9f70,0x11ff80,0x139dc0,0x13c7d0,
            0xbbb10,0xf7c60,0xbbf10,0x11910,0x114c0,0xc97b0,0xe57c0,0xe57d0,0xe57f0,
            0x29390,0x29370,0x2d900,0x6d320,0x61a80,0x6d720,0x6d2b0,0x35e00,0xec7a0,0xecb80,0xf7a90,0xf7b10}
extracted=[]
for address in sorted(selected):
    body=parts[address]
    if address==0x11910:
        # This legacy fixture keeps original corpse behavior; the robot-only
        # activation and its native builder have a separate connected fixture.
        body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityRobotCorpsePhysics\(ctx, base\); cf = ctx.cf; zf = ctx.zf; sf = ctx.sf; of = ctx.of; pf = ctx.pf;\n','',body)
    if address==0x1206c0:
        body=body.split('\t// 0012074F ',1)[0]+'\tentry_boundary=true; return;\n}'
    if address==0xbbf10:
        original='X86_PUSH32(0xBC183u); sub_00011910(ctx, base);'
        assert body.count(original)==1
        body=body.replace(original,'X86_PUSH32(0xBC183u); if (omit_registration) ctx.esp+=12; else sub_00011910(ctx, base);')
    assert 'Minority' not in body, hex(address)
    extracted.append(body)
joined='\n'.join(extracted)
calls=set(re.findall(r'\bsub_([0-9A-F]{8})\b',joined))
output=['// PRIVATE native XBE-derived code; do not distribute.\n']
output += [f'X86_FUNC(sub_{a});\n' for a in sorted(calls)]
output += [joined,'\nvoid LoadNativeConstants(){\n']
constants=set(range(0x28d018,0x28d034,4))|set(range(0x2880b8,0x2880d8,4))|set(range(0x2ae2f0,0x2ae2fc,4))
for line in joined.splitlines():
    m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
    if m:
        address=int(m[1],16);constants.add(address)
        if 'X86_MEMF64' in line:constants.add(address+4)
for address in sorted(constants):
    try: value=int.from_bytes(read(address,4),'little')
    except ValueError:continue
    output.append(f'W(0x{address:x},uint32_t(0x{value:08x}));\n')
output.append('}\n')
(root/'analysis/corpse_grab_native_fixture.inc').write_text(''.join(output))
boundaries=[hex(int(a,16)) for a in sorted(calls) if int(a,16) not in selected]
(root/'analysis/corpse-grab-native-fixture-witness.json').write_text(json.dumps({
    'image_sha256':hashlib.sha256(image).hexdigest(),'functions':[hex(a) for a in sorted(selected)],
    'entry_slice':{'start':'0x1206c0','end_exclusive':'0x12074f','sha256':hashlib.sha256(read(0x1206c0,0x8f)).hexdigest()},
    'boundary_functions':boundaries,'limits':['paired pose continuation after12074F excluded','controlled allocator/task scheduler/physics settlement and external resources'],
},indent=2)+'\n')
print('PASS original image/state/task/death guard contracts; private lifecycle fixture extracted')
print('Controlled boundaries:',','.join(boundaries))
