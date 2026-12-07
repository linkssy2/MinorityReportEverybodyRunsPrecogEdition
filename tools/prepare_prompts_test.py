"""Private original icon enqueue/render functions and exact hook contracts."""
import hashlib,re
from pathlib import Path
from check_initializer_seeds import read,cfg
assert hashlib.sha256(Path('assets/default.xbe').read_bytes()).hexdigest() == '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
hooks={0x1cdb50:('MinorityInputPrompt',0x1cdcac),0x1cd5f0:('MinorityPcDialogIcon',0x1cd6b3)}
for address,(name,target) in hooks.items():
    assert [h for h in cfg['hook'] if h['at']==address] == [dict(at=address,call=name,on_true=target)]
assert read(0x1cdb50,4).hex()=='8b542418'
assert read(0x1cdcac,3).hex()=='c21c00'
assert read(0x1cd5f0,6).hex()=='83ec10568bf1'
assert read(0x1cd6b3,1)==b'\xc3'
assert read(0x1b4a40,8).hex()=='8b5424400fbe041a'
assert read(0x1cdea4,5).hex()=='e8a7fcffff'
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
bodies=[]
for address,(name,target) in hooks.items():
    match=re.search(r'X86_FUNC\(__imp__sub_'+f'{address:08X}'+r'\) \{.*?\n\}',source,re.S);assert match
    body=match[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?'+name+r'\(ctx, base\);[^\n]*\n','',body)
    assert name+'(' not in body
    body=body.replace(f'\t// {address:08X} ',f'\tif(native_hooks && {name}(ctx,base)) {{ ctx.esp += '+('32' if address==0x1cdb50 else '4')+'; return; }\n'+f'\t// {address:08X} ',1)
    bodies.append(body)
calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)','\n'.join(bodies))}
out=['// PRIVATE original title code. Do not distribute.\n']
out += [f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls)]
out+=bodies
Path('analysis/prompts_native_fixture.inc').write_text(''.join(out))
print('PASS original icon enqueue, combo semantic index, text glyph caller and dialog render/return hook contracts')
