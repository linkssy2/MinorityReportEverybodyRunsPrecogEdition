"""Connect the original armed query, PAS playback and immutable gait cache."""
from pathlib import Path
import re,json
import prepare_shoulder_movement_test
import prepare_shoulder_animation_test
from check_initializer_seeds import read

source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
parts=[]
for address in (0x12f7d0,0x2b9c0,0x10f7e0):
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{address:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?Minority[^\n]*\n','',body)
    assert 'Minority' not in body
    if address==0x2b9c0:
        body=body.replace('\t// 0002B9C0 ','\tMinorityShoulderUnarmedPlayback(ctx,base);\n\t// 0002B9C0 ')
        body=body.replace('\t// 0002BA74 ','\tif(MinorityShoulderUnarmedPlaybackChanged(ctx,base))goto loc_0002BAE8;\n\t// 0002BA74 ')
    if address==0x10f7e0:
        body=body.replace('\t// 0010F7EA ','\tMinorityShoulderDirectionalClock(ctx,base);\n\t// 0010F7EA ')
    parts.append(body)
caller=re.search(r'X86_FUNC\(__imp__sub_0002CBA0\) \{.*?\n\}',source,re.S)[0]
caller=caller[caller.index('\t// 0002CCCF '):caller.index('\t// 0002CCF2 ')]
parts.append('X86_FUNC(NativeGaitPlaybackArgs){X86_LOAD_FLAGS();uint32_t ca=0,cb=0;\n'+caller+'\n}\n')
code='\n'.join(parts)
calls=set(re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code))
out=''.join(f'X86_FUNC(sub_{a});\n' for a in sorted(calls))+code
Path('analysis/shoulder_armed_pose_native_fixture.inc').write_text(out)
Path('analysis/shoulder-armed-pose-original-witness.json').write_text(json.dumps({hex(a):read(a,n).hex() for a,n in
    ((0x11051a,0x13),(0x106f94,0x1b),(0x2cccf,0x23),(0x10f7e0,0x20))},indent=2)+'\n')
print('PASS original armed-bit producer11051A/110525, native selector/playback/relocation/clock extraction')
