"""Private exact English identities and original text layout/lifetime fixture."""
from pathlib import Path
import re,struct
from check_initializer_seeds import read,cfg,d,sections
assert [h for h in cfg['hook'] if h['at']==0x1cdd30] == [dict(at=0x1cdd30,call='MinorityPcTutorial',on_true=0x1cdeb0)]
assert read(0x1cdd30,4).hex()=='5153568b' and read(0x1cdeb0,1)==b'\xc3'
assert read(0x1eaf03,5).hex()=='e8c860ffff' # frame allocation, followed by text copy
header=Path('src/common/instruction_text.h').read_text()
expected={(int(h,16),int(n)):k for h,n,k in re.findall(r'\{0x([0-9a-f]+)ull, (\d+), Kind::(\w+)\}',header)}
def digest(b):
    h=14695981039346656037
    for c in b:h=((h^c)*1099511628211)&0xffffffffffffffff
    return h
found={}
for line in Path('assets/locales/english.lng').read_bytes().splitlines():
    if b' = ' not in line:continue
    b=line.split(b' = ',1)[1].strip()[1:-1].strip()
    key=digest(b),len(b)
    if key in expected:found[key]=b
assert found.keys()==expected.keys() and len(found)==58
out=['// PRIVATE exact strings from original locale.\nstruct InstructionCase { const char* text; pc::instruction::Kind kind; };\nstatic const InstructionCase instruction_cases[] = {\n']
for key,b in found.items():
    literal=''.join(chr(c) if 32<=c<=126 and c not in (34,92) else f'\\{c:03o}' for c in b)
    out.append(f'{{"{literal}",pc::instruction::Kind::{expected[key]}}},\n')
Path('analysis/tutorial_strings.inc').write_text(''.join(out)+'};\n')
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
addresses=[0x27e30,0xb04e0,0xb0520,0xb0810,0xb0820,0xb0890,0xb0a90,0xb0b20,0xb0be0,0xb0d80,0xb0fb0,0xb1150,0x1cdd30,0x1ce810,0x1cea40,0x1cec30,0x1d1860,0x1e0f70,0x1e0f80,0x1eae90]
bodies=[]
for a in addresses:
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S);assert m
    body=m[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityPcTutorial\(ctx, base\);[^\n]*\n','',body)
    assert 'MinorityPcTutorial(' not in body
    if a==0x1cdd30:
        body=body.replace('\t// 001CDD30 ', '\tif (native_hooks && MinorityPcTutorial(ctx,base)) { ctx.esp+=4; return; }\n\t// 001CDD30 ',1)
    bodies.append(body)
calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)','\n'.join(bodies))}|set(addresses)
Path('analysis/tutorial_native_fixture.inc').write_text('// PRIVATE original title code.\n'+''.join(f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls))+'\n'.join(bodies))
image=bytearray(0x400000)
for flags,va,size,raw,n,name in sections:
    if va+n<=len(image):image[va:va+n]=d[raw:raw+n]
Path('analysis/tutorial_native_image.bin').write_bytes(image)
print('PASS 58 English semantic identities, original render/return and frame-owned text copy;20 original functions extracted')
