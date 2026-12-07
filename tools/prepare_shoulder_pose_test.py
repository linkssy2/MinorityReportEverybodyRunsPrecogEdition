"""Private original loader and native same-name playback cache fixture."""
from pathlib import Path
import re,hashlib,json,tomllib
from check_initializer_seeds import read
import prepare_unarmed_locomotion as assets
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
parts=[]
for a in (0x12f7d0,0x2b9c0,0x132320,0x132190):
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
    body='\n'.join(line for line in body.splitlines() if 'MinorityShoulderUnarmedPlayback' not in line)
    # The magazine fixture owns transaction admission at this separate seam;
    # this fixture tests the shared immutable clip cache and native relocation.
    body='\n'.join(line for line in body.splitlines() if 'MinorityWeaponReloadPlayback' not in line)
    if a==0x132320:
        body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t[^\n]*MinorityShoulderCombatInterpolate[^\n]*\n','',body)
    if a==0x2b9c0:
        body=body.replace('\t// 0002B9C0 ','\tMinorityShoulderUnarmedPlayback(ctx,base);\n\t// 0002B9C0 ')
        body=body.replace('\t// 0002BA74 ','\tif(MinorityShoulderUnarmedPlaybackChanged(ctx,base)) goto loc_0002BAE8;\n\t// 0002BA74 ')
    parts.append(body)
code='\n'.join(parts)
cache=re.search(r'X86_FUNC\(__imp__sub_00108530\) \{.*?\n\}',source,re.S)[0]
cache=cache[cache.index('\t// 00108816 '):cache.index('loc_00108894:')]
cache='\n'.join(l for l in cache.splitlines() if 'MinorityShoulderUnarmedPlaybackRequired' not in l)
code+='\nX86_FUNC(NativePasCache) {X86_LOAD_FLAGS();uint32_t ca=0,cb=0;\nif(pas_hook&&MinorityShoulderUnarmedPlaybackRequired(ctx,base))goto loc_001088AE;\n'+cache+'\nloc_00108894:pas_reload=false;return;\nloc_001088AE:loc_001088B2:pas_reload=true;return;\n}\n'
calls=set(re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code))
constants={int(a,16) for a in re.findall(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',code)}
for line in code.splitlines():
    m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
    if m and 'X86_MEMF64' in line:constants.add(int(m[1],16)+4)
out=''.join(f'X86_FUNC(sub_{n});\n' for n in sorted(calls))+code+'\nvoid PoseConstants(){\n'
for a in sorted(constants):
    try:v=int.from_bytes(read(a,4),'little')
    except ValueError:continue
    out+=f'W(0x{a:x},uint32_t(0x{v:x}));\n'
out+='}\nconstexpr uint8_t pose_donor[]={'+','.join(str(v) for v in assets.donor)+'};\n'
Path('analysis/shoulder_pose_native_fixture.inc').write_text(out)
cfg=tomllib.loads(Path('config/game.toml').read_text(encoding='utf-8-sig'))
for a,n,end in ((0x2b9c0,'MinorityShoulderUnarmedPlayback',None),(0x2ba74,'MinorityShoulderUnarmedPlaybackChanged',0x2bae8),(0x108816,'MinorityShoulderUnarmedPlaybackRequired',0x1088ae),(0xa2c40,'MinorityShoulderUnarmedWorldEnded',None)):
    expected=dict(at=a,call=n)
    if end:expected['on_true']=end
    assert [h for h in cfg['hook'] if h['at']==a]==[expected]
Path('analysis/shoulder-pose-native-witness.json').write_text(json.dumps({hex(a):hashlib.sha256(read(a,n)).hexdigest() for a,n in ((0x12f7d0,0x144),(0x2b9c0,0x1d7),(0x108816,0x98))},indent=2)+'\n')
print('PASS original loader/playback cache extraction and4production hook definitions')
