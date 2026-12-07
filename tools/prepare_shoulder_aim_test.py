"""Private original firearm command/ray fixture. No original assets are redistributed."""
from pathlib import Path
import re
from check_initializer_seeds import read
import check_shoulder_aim_contract

sources = '\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
all_parts = {int(m[1],16):m[0] for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',sources,re.S)}
selected = {0x57730,0x5b650,0x147b30,0x147520,0x2d080,0x28ef0,0x35e00,0x1d380,0xb49a0,0x106e50,0x12d9d0,0x12c00,0x12c90,0x1102a0,0x10ba30,0x12de80,0xae820,0x10b8e0,0x1855a0,0x187170}
hooks = {0x5793a:'MinorityShoulderGunDirection',0x579b6:'MinorityShoulderGunPoint',0x576b1:'MinorityShoulderGunTarget',0x1475fc:'MinorityShoulderAimExcludeHero',0x11033e:'MinorityShoulderGunFacing',0x1601b:'MinorityShoulderProjectileAim'}
tail=all_parts[0x57458]
tail=tail[tail.index('\t// 0005769B '):]
all_parts[0x5769b]='X86_FUNC(__imp__sub_0005769B) {\n\tX86_LOAD_FLAGS();\n\tuint32_t ca=0,cb=0;\n'+tail
selected.add(0x5769b)
velocity=all_parts[0x15f80]
velocity=velocity[velocity.index('\t// 0001620A '):velocity.index('\t// 00016272 ')]
all_parts[0x1620a]='X86_FUNC(__imp__sub_0001620A) {\n\tX86_LOAD_FLAGS();\n\tuint32_t ca=0,cb=0;\n'+velocity+'\n}\n'
selected.add(0x1620a)
selected.add(0x16dd0)
emission=all_parts[0x15f80]
emission=emission[emission.index('\t// 00015FA4 '):emission.index('\t// 0001601B ')]
all_parts[0x15fa4]='X86_FUNC(__imp__sub_00015FA4) {\n\tX86_LOAD_FLAGS();\n\tuint32_t ca=0,cb=0;\n'+emission+'\n\t// 0001601B fixture stops before projectile allocation\n}\n'
selected.add(0x15fa4)
parts=[]
for address in sorted(selected):
    body=all_parts[address].replace('__imp__sub_','sub_')
    # Remove generated injections before adding the fixture's switchable real hook.
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = MinorityShoulderAimExcludeHero\(ctx, base\);[^\n]*|if \(MinorityShoulderAimExcludeHero\(ctx, base\)\)[^\n]*|MinorityShoulder(?:Gun\w+|LocomotionTurn|CrouchTurnPermission|NormalTurnPose|ProjectileAim)\(ctx, base\);[^\n]*)\n','',body)
    for site,name in hooks.items():
        marker=f'\t// {site:08X} '
        if marker in body:
            invoke=f'if ({name}(ctx, base)) goto loc_00147762;' if site==0x1475fc else f'{name}(ctx, base);'
            body=body.replace(marker,f'\tif (native_hooks) {{ X86_SAVE_FLAGS(); {invoke} cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }}\n'+marker)
    parts.append(body)
joined='\n'.join(parts)
calls=set(re.findall(r'\bsub_([0-9A-F]{8})\b',joined))
output=['// Private original-XBE translated fixture. Do not distribute.\n']
output += [f'X86_FUNC(sub_{a});\n' for a in sorted(calls)]
output += [joined,'\nvoid LoadNativeConstants() {\n']
constants={0x287774,0x2874ec}
for line in joined.splitlines():
    m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
    if m:
        a=int(m[1],16);constants.add(a)
        if 'X86_MEMF64' in line:constants.add(a+4)
for a in sorted(constants):
    try:v=int.from_bytes(read(a,4),'little')
    except ValueError:continue
    output.append(f'W(0x{a:x},uint32_t(0x{v:08x}));\n')
output.append('}\n')
Path('analysis/shoulder_aim_native_fixture.inc').write_text(''.join(output))
print('Native fixture boundaries:',[a for a in sorted(calls) if int(a,16) not in selected])
