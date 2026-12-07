"""Validate original firing input and extract the native fire-request path."""
from pathlib import Path
import re,json,hashlib
import prepare_pc_crouch_test as original

hooks={0x57100:('MinorityShoulderFireHeld',0x5714d),0x57150:('MinorityShoulderFireEdge',0x5716f)}
for a,(call,target) in hooks.items():
    assert [h for h in original.cfg['hook'] if h['at']==a]==[{'at':a,'call':call,'on_true':target}],hex(a)
assert original.read(0x57100,3).hex()=='535657'
assert original.read(0x5714d,1).hex()=='c3'
assert original.read(0x57150,4).hex()=='55578be9'
assert original.read(0x5716f,3).hex()=='c20400'
assert original.read(0x287628,12).hex()=='020000000500000004000000'
assert original.read(0x54234,2).hex()=='740d'
assert original.read(0x580be,24).hex()=='8b542414f682d8000000200f849f01000083bb8800000001'
for a,call in [(0x54234,'MinorityShoulderFireFrame'),(0x580be,'MinorityShoulderFireRequest')]:
    assert [h for h in original.cfg['hook'] if h['at']==a]==[{'at':a,'call':call}]
parts=[0x57100,0x57150,0x57ea0]
out=['// PRIVATE original firing helpers and request controller; do not distribute.\n']
for a in parts:out.append(f'X86_FUNC(sub_{a:08X});\n')
out.append('X86_FUNC(sub_000293D0);\n')
for a in parts:
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',original.sources,re.S);assert m
    body=m[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityShoulder\w+\(ctx, base\);[^\n]*\n','',body)
    assert 'MinorityShoulder' not in body
    if a in hooks:
        call,target=hooks[a]
        marker=f'\t// {a:08X} '
        body=body.replace(marker,f'\tif(native_hooks) {{ X86_SAVE_FLAGS(); if({call}(ctx,base)) goto loc_{target:08X}; cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }}\n'+marker)
        if f'loc_{target:08X}:' not in body:body=body.replace(f'\t// {target:08X} ',f'loc_{target:08X}:\n\t// {target:08X} ')
    out.append(body+'\n')
Path('analysis/shoulder_fire_native_fixture.inc').write_text(''.join(out))
Path('analysis/shoulder-fire-native-witness.json').write_text(json.dumps({'xbe_sha256':hashlib.sha256(original.xbe).hexdigest(),'hooks':{hex(a):[n,hex(t)] for a,(n,t)in hooks.items()},'native_functions':[hex(a)for a in parts],'fire_actions':[2,5,4],'boundaries':['Published PC input and normal camera ownership','293D0 returns no active weapon during release; ammunition/spawn not executed']},indent=2)+'\n')
print('PASS original fire input/return seams/config and actual native fire request extraction')
