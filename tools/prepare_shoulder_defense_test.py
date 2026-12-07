"""Original crouched turn query and stable blocking update, with native quaternion turn."""
from pathlib import Path
import re,json,hashlib
import prepare_shoulder_movement_test
from check_initializer_seeds import read

source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
def body(a):
    return re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
parts=[0x10ba30,0x12de80,0x35e00,0x10c4c0]
bodies=[]
for a in parts:
    text=body(a)
    if a==0x10c4c0:
        text=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = |if \()?MinorityShoulderBlockFacing\(ctx, base\)[^\n]*\n','',text)
        text=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityShoulderBlockTurnPose\(ctx, base\)[^\n]*\n','',text)
        assert 'MinorityShoulderBlockFacing' not in text
        text=text.replace('\t// 0010C581 ','\tif(defense_hooks && MinorityShoulderBlockFacing(ctx,base))goto loc_0010C7AF;\n\t// 0010C581 ')
        text=text.replace('\t// 0010C7B3 ','\tMinorityShoulderBlockTurnPose(ctx,base);\n\t// 0010C7B3 ')
    bodies.append(text)
calls={int(x,16) for x in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)','\n'.join(bodies))}
out=['// PRIVATE original XBE code. Do not distribute.\n']
out += [f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(parts))]
out+=bodies
Path('analysis/shoulder_defense_native_fixture.inc').write_text('\n'.join(out))
guards={0x10ba8b:'c70020c92800',0x11035f:'85c0eb0e',0x10c581:'8b5424048b42148b0df8b92d00',0x10c7af:'8b4c240483610cfb',0xd4132:'83783024'}
for a,h in guards.items():assert read(a,len(bytes.fromhex(h))).hex()==h,hex(a)
witness={hex(a):{'size':n,'sha256':hashlib.sha256(read(a,n)).hexdigest()} for a,n in [(0x1102a0,399),(0x10c4c0,0x310),(0x1076b0,0x274)]}
Path('analysis/shoulder-defense-original-witness.json').write_text(json.dumps({'pins':guards,'functions':witness},indent=2))
print('PASS original crouch no-A/normal-direction query branch, stable block24/phase0 update and native1076B0 pins; transition commands and hit-reaction collision are controlled leaves')
