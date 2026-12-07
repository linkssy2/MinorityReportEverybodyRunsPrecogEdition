"""Connected original idle/block playback cache, constructor and clock fixture."""
from pathlib import Path
import re
import prepare_shoulder_movement_test
import prepare_shoulder_pose_test
from check_initializer_seeds import read
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
parts=[]
for a in (0x1354d0,0x131470,0x10f7e0,0x10f790):
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityShoulderDirectionalClock\(ctx, base\);[^\n]*\n','',body)
    parts.append(body)
code='\n'.join(parts);calls=set(re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code))
out='// PRIVATE original native playback/clock. Do not distribute.\n'+''.join(f'X86_FUNC(sub_{a});\n' for a in sorted(calls))+code
Path('analysis/shoulder_turn_native_fixture.inc').write_text(out)
for a,h in {0x110388:'5d5b5f5ec20c00',0x10c7b3:'83610cfb'}.items():assert read(a,len(bytes.fromhex(h))).hex()==h,hex(a)
print('PASS actual2B9C0/1354D0/131470+10F7E0/10F790 and post-turn seams; channel-wrapper allocation/string registration remain controlled')
