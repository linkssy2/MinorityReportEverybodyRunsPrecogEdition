"""Pin and execute the original HUD visibility, position and copied-quad queue."""
from pathlib import Path
import hashlib,json,re,struct

root=Path(__file__).resolve().parents[1]
(root/'analysis/fist-hud-20261119').mkdir(exist_ok=True)
xbe=(root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(xbe).hexdigest()=='0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
u=lambda at:struct.unpack_from('<I',xbe,at)[0]
def read(at,size):
    for i in range(u(0x11c)):
        p=u(0x120)-u(0x104)+56*i
        va,raw,length=u(p+4),u(p+12),u(p+16)
        if va<=at and at+size<=va+length:return xbe[raw+at-va:raw+at-va+size]
    raise ValueError(hex(at))

assert read(0x1cc800,6)==bytes.fromhex('8b87d8000000')
assert read(0x1cc90b,6)==bytes.fromhex('8b8fd8000000')
assert read(0x293b0,7)==bytes.fromhex('8b813c010000c3')
assert read(0x1ed4d5,10)==bytes.fromhex('8b466083c40c85c0752b')
source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
functions=[0x1cc780,0x1cb390,0x1ca8c0,0x293b0,0x1ee020,0x1e23f0]
parts=[]
for address in functions:
    begin=source.index(f'X86_FUNC(__imp__sub_{address:08X}) {{')
    end=source.index('\nX86_WEAK_FUNC(',begin)
    code=source[begin:end].replace('__imp__sub_','sub_')
    if address==0x1cc780:
        code=re.sub(r'\tX86_SAVE_FLAGS\(\);\n[^\n]*MinorityUnarmedWeaponHud\(ctx, base\)[^\n]*\n','',code)
        assert 'MinorityUnarmedWeaponHud' not in code
        code=code.replace('\t// 001CC800 ', '\tX86_SAVE_FLAGS();\n\t{ const bool hook=fist_hook && MinorityUnarmedWeaponHud(ctx,base); cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;if(hook)goto loc_001CC90B; }\n\t// 001CC800 ')
    parts.append(code)
calls=sorted(set(re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)','\n'.join(parts))))
text='// PRIVATE original title code; do not distribute.\n'
text+=''.join(f'X86_FUNC(sub_{int(a,16):08X});\n' for a in calls)
text+='\n'.join(parts)+'\n'
(root/'analysis/weapon_fist_hud_native_fixture.inc').write_text(text)
ranges=[(0x1cc780,0x1cc96e),(0x1cb390,0x1cb3f8),(0x1ee020,0x1ee07d),(0x1e23f0,0x1e2456),(0x1ed4d5,0x1ed50a)]
(root/'analysis/fist-hud-20261119/native-witness.json').write_text(json.dumps({
    'xbe_sha256':hashlib.sha256(xbe).hexdigest(),
    'ranges':[{ 'start':hex(a),'end':hex(b),'sha256':hashlib.sha256(read(a,b-a)).hexdigest()} for a,b in ranges],
    'boundary':'Original visibility dispatcher, dimensions/position arithmetic, quad initialization and queue copy execute. Other HUD draws, screen dimensions, frame arena allocation and queue submission are controlled. Downstream GPU rendering is not executed.'},indent=2)+'\n')
print('Prepared native unarmed HUD visibility, slot origin, quad initialization and queue-copy fixtures.')
