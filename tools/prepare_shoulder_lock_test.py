"""Private manual-lock lifecycle + actual melee goal construction fixture."""
from pathlib import Path
import hashlib
import json
import re
import prepare_shoulder_combat_test
from check_initializer_seeds import read,cfg

hooks={0x54232:('MinorityShoulderLockFrame',None),
       0x5a8a9:('MinorityShoulderLockMelee',0x5a92f),
       0x5a5f3:('MinorityShoulderLockCandidate',0x5a839),
       0x5a813:('MinorityShoulderLockDistance',None),0x5a444:('MinorityShoulderLockMembership',None)}
for a,(call,target) in hooks.items():
    entries=[h for h in cfg['hook'] if h['at']==a]
    expected={'at':a,'call':call}
    if target is not None:expected['on_true']=target
    assert entries==[expected],hex(a)
guards={0x54232:'8bcd740d',0x5a8a9:'837944ff0f8498010000',0x5a92f:'8bf085f60f8406010000',
        0x5a5f3:'8b8e44010000c1e917f6c1010f8434020000',0x5a839:'8d4c243ce8cecefcff',
        0x5a813:'d854241cdfe0f6c401',0x5a444:'8d4e048bf8f60101',0x5a668:'d9542414d89c2480000000dfe0f6c4010f84bb010000',
        0x10dcdb:'b92e0000008bfbf3ab',0x107162:'8b48308b4c8834',0x107178:'c74130ffffffff',
        0x10dd20:'0fbff08b0cb5c81c2e008b1157ff52088d4c240c8904b3',0x5a90f:'6800008040',0x5a8c6:'8b4c2428e851b3fdff',
        0xed5d0:'833d9c162e00028b542414c6421801',0xed688:'8b3d98162e008bc18942444189',
        0xeda81:'d954242cd8742444e8de591000d85c2454dfe0f6c4057b4b8b8634010000',
        0xedc5d:'8bb634010000c1ee0381e6ff0300008bce8bc183e11f8bd3d3e28b4c2460c1f805091481',
        0xee380:'8b44240485c074238b803001000085c074198378301e75138b80ac00000085c07409837808037503b001c332c0c3',
        0xe5250:'8b414450e83778000083c404c3',0xeca90:'8b4424048b0d98162e00c1e00703c1c3'}
for a,h in guards.items():assert read(a,len(bytes.fromhex(h))).hex()==h,hex(a)
deep_ranges={0x27710:(0xa7,'71739f5a01c25089a036b2bbad7e6db54ec14138cc70eeb9f5eca785d8a99777'),
             0x10dcd0:(0x7e,'0e4f23bdfcc4658bc69ea169275b589d311c9af04495760f821d04b6d894f47e')}
for a,(size,sha) in deep_ranges.items():assert hashlib.sha256(read(a,size)).hexdigest()==sha,hex(a)
parts=[0x5a860,0xf7ba0,0xf7930,0xf6ce0,0xf6ca0]
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
out=[]
deep_parts={0xe5250:'native_lock_E5250',0xeca90:'native_lock_ECA90',0x27710:'native_lock_27710',0xee380:'native_lock_EE380'}
out += [f'X86_FUNC({name});' for name in deep_parts.values()]
for a,name in deep_parts.items():
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S);assert m
    body=m[0].replace('__imp__sub_', 'sub_')
    for address,replacement in deep_parts.items():body=body.replace(f'sub_{address:08X}',replacement)
    out.append(body)
for a in parts:
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S);assert m
    body=m[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityShoulder\w+\(ctx, base\);[^\n]*\n','',body)
    assert 'MinorityShoulder' not in body
    if a==0x5a860:
        marker='\t// 0005A8A9 '
        assert marker in body
        body=body.replace(marker,'\tif (native_hooks) { X86_SAVE_FLAGS(); if (MinorityShoulderLockMelee(ctx, base)) goto loc_0005A92F; cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }\n'+marker)
        # Generated internal jumps do not necessarily label this fall-through seam.
        if 'loc_0005A92F:' not in body:body=body.replace('\t// 0005A92F ','loc_0005A92F:\n\t// 0005A92F ')
    out.append(body)
calls=set(re.findall(r'\bsub_([0-9A-F]{8})\b','\n'.join(out)))
output=['// PRIVATE original native target goal bodies; do not distribute.\n']
output += [f'X86_FUNC(sub_{a});\n' for a in sorted(calls)]
output += out
Path('analysis/shoulder_lock_native_fixture.inc').write_text('\n'.join(output))
Path('analysis/shoulder-lock-native-witness.json').write_text(json.dumps({'hooks':{hex(a):[c,t]for a,(c,t)in hooks.items()},'guards':{hex(a):h for a,h in guards.items()},'ranges':{hex(a):[n,s]for a,(n,s)in deep_ranges.items()},'functions':[hex(a)for a in parts]+[hex(a)for a in deep_parts], 'boundaries':['Native hostility/team controlled by existing combat fixture','Regional membership producer is seeded; actual E5250/ECA90 lookup and27710 iterator run in close tests','Actual EE380 state exclusion runs in close tests','Target region C48C0','Host lock press serial/epoch and normal camera ownership']},indent=2)+'\n')
print('PASS manual-lock original seams/config and native target allocation/refresh/lookup fixture')
