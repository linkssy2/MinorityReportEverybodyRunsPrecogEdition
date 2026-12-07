"""Extract private original movement/turn/animation-query bodies for a connected fixture."""
from pathlib import Path
import re
import struct
import check_shoulder_movement_contract
from check_initializer_seeds import read

parts = [0x3e950, 0x3fc90, 0x4a750, 0x49230, 0x1d380, 0x1d530, 0x4f450, 0x35be0, 0x35c20, 0x35c80,
         0x1d4e20, 0x1d5290, 0x1d5c30, 0x10fc90, 0x1102a0, 0x110390, 0x4c2b0, 0x55810,
         0x1076b0, 0x1d5640, 0x1d5780, 0x1d4f80]
hooks = {0x3e950: [(0x3ede3, 'MinorityShoulderMovementBasis')],
         0x10fc90: [(0x10fd8f, 'MinorityShoulderLocomotionFacing')],
         0x1102a0: [(0x11035f, 'MinorityShoulderCrouchTurnPermission'), (0x110383, 'MinorityShoulderLocomotionTurn'), (0x110388, 'MinorityShoulderNormalTurnPose')],
         0x110390: [(0x1103a0, 'MinorityShoulderAnimationRefresh'), (0x110a7a, 'MinorityShoulderAnimationBegin'), (0x110a7f, 'MinorityShoulderAnimationEnd')]}
sources = '\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
bodies=[]
for address in parts:
    name=f'sub_{address:08X}'
    match=re.search(r'X86_FUNC\(__imp__'+name+r'\) \{.*?\n\}', sources, re.S)
    assert match,name
    body=match[0].replace('__imp__'+name,name)
    # Gun-priority permission has its own connected firearm fixture.
    body=re.sub(r'^\t.*MinorityShoulderGunFacing\(ctx, base\).*\n', '', body, flags=re.M)
    for site, hook in hooks.get(address,[]):
        if hook+'(ctx, base)' not in body:
            body=body.replace(f'\t// {site:08X} ',f'\t{hook}(ctx, base);\n\t// {site:08X} ')
    if address==0x110390 and 'MinorityShoulderLocomotionSnap(ctx, base)' not in body:
        body=body.replace('\t// 001108EB ', '\tif (MinorityShoulderLocomotionSnap(ctx, base)) goto loc_00110911;\n\t// 001108EB ')
    bodies.append(body)
code='\n'.join(bodies)
calls={int(x,16) for x in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
constants=set()
for line in code.splitlines():
    m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
    if m and 'X86_MEM' in line:
        a=int(m[1],16);constants.add(a)
        if 'X86_MEMF64' in line: constants.add(a+4)
constants.update(range(0x3f1ec,0x3f210,4))
constants.add(0x286f10+0x284)
out=['// PRIVATE: original generated game code, do not distribute.\n']
out += [f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(parts))]
out += ['\n'.join(bodies),'\nvoid LoadMovementConstants() {\n']
for a in sorted(constants):
    try: v=struct.unpack('<I',read(a,4))[0]
    except ValueError: continue
    out.append(f'W(0x{a:x},uint32_t(0x{v:x}));\n')
out.append('}\n')
Path('analysis/shoulder_movement_native_fixture.inc').write_text(''.join(out))
print('Extracted original functions:', ', '.join(hex(a) for a in parts))
print('Controlled external leaves:', ', '.join(hex(a) for a in sorted(calls-set(parts))))
