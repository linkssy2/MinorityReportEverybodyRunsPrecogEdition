"""Private original firearm-visibility contract and native execution fixture."""
from pathlib import Path
import hashlib
import re
from check_initializer_seeds import read

for a,h in {
    0x2877b8:'e036150010381500',
    0x59c6c:'6a00',0x59c72:'578d8c24dc000000',
    0x59c88:'e8731b0000',0x59c93:'c78424d4000000b8772800',
    0x15379a:'3bbe10010000745b3bbe140100007453',
    0x5a1c3:'508d8c24c0000000518d8c24dc000000e8e89c0f00',
}.items():assert read(a,len(bytes.fromhex(h))).hex()==h,hex(a)
parts={0x2ab30,0x5b800,0x153ec0,0x153d80,0x153be0,0x153770,0x153810}
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
bodies=[]
for a in sorted(parts):
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S);assert m,hex(a)
    body=m[0].replace('__imp__sub_','sub_');assert 'MinorityShoulder' not in body
    bodies.append(body)
joined='\n'.join(bodies)
calls=set(re.findall(r'\bsub_([0-9A-F]{8})\b',joined))
out=['// PRIVATE original Xbox visibility functions. Do not distribute.\n']
out += [f'X86_FUNC(sub_{a});\n' for a in sorted(calls)]
out += [joined,'\nvoid LoadVisibilityConstants(){\n']
for a in [0x2859c0,0x2877b8,0x2877bc]:
    out.append(f'W(0x{a:x},uint32_t(0x{int.from_bytes(read(a,4),"little"):08x}));\n')
out.append('}\n')
Path('analysis/shoulder_lock_visibility_native_fixture.inc').write_text(''.join(out))
print('PASS original firearm occlusion subtype, construction, point arguments and self/target exclusions')
print('Native visibility boundaries:',[a for a in sorted(calls) if int(a,16) not in parts])
