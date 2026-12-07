"""Pin the retail melee seams and extract their private translated fixture."""
from pathlib import Path
import hashlib
import json
import re
import sys
from check_initializer_seeds import read, cfg

hooks = {0x5a92a: 'MinorityShoulderMeleeAim', 0x5a5bf: 'MinorityShoulderMeleeCone',
         0x55b94: 'MinorityShoulderMeleeCommand', 0x114ab9: 'MinorityShoulderMeleeTurn',
         0x114afc: 'MinorityShoulderMeleeTurn', 0x114abe: 'MinorityShoulderMeleeTurnDone',
         0x114b01: 'MinorityShoulderMeleeTurnDone', 0x109a50: 'MinorityShoulderMeleePrepare',
         0x110004: 'MinorityShoulderMeleeDefer'}
if '--integrated' in sys.argv:
    configured = {h['at']: h['call'] for h in cfg['hook']}
    assert all(configured.get(a) == name for a, name in hooks.items())
    assert next(h for h in cfg['hook'] if h['at'] == 0x110004)['on_true'] == 0x110034
for a, expected in {
    0x5a92a: 'e8c1faffff', 0x5a5bf: 'e84cd1fcff', 0x55b94: 'c22c00',
    0x114ab9: 'e8f22bffff', 0x114abe: '5e', 0x114afc: 'e8af2bffff', 0x114b01: '5e',
    0x114b95: 'c7460415000000c706fccd2800',
    0x116123: '8b8424c40000008b9424bc000000505652e8e7e8ffff8b4c24108b',
    0x5a5a3: 'd9053c762800d80d705a28008d4c243cdec9d80dc0592800d95c2424',
    0x109a50: '8b8830010000f6c502', 0x110004: '83fa157515', 0x110034: '4783ff2672',
    0x12dea0: '8b700885f6750a8b700c83c0fc3bf1740a',
    0x115275: 'd94328', # command node+28 == command+2C: scalar floating payload.
}.items():
    assert read(a, len(bytes.fromhex(expected))) == bytes.fromhex(expected), hex(a)
ranges = [(0x5a3f0, 0x468, '995adc3451475fbea1352bbb0bfdcb60c2014d2391fe7c5a0985e28850865584'),
          (0x5a860, 0x2e0, '6a07fcbc2df83ecd5b8eec74c2866d09ff0542db7588f8bf0690c70c2b01c484'),
          (0x55b30, 0x67, '0df7883a7e4477b7437807e0496cd363f4019cec5b43b5c3b06992b962b2e01e'),
          (0x114a20, 0xe9, '03852354dea04f425399b9e51e93e901d170294a09f86abae2e252069622359a'),
          (0x114b90, 0x9f, '0b1ee9285e2a04300150e58356d4a898c3931cafcd223787eea44563db7755ee'),
          (0x115fc0, 0x182, '2d103fdaab0c471ae98bf5d9673315c5ca91ffe5b49065b76d168031f659af00'),
          (0x10ffd0,0xa8,'4d8f9799da5939efc84f43ee386c4d50075fe294f617b55db77cbd32407ee15f'),
          (0x12d9d0,0x59,'e1e87897f472d63d2a9f212b191a182daddb92fba06befb46f40a6d3aa4a914e'),
          (0x12dab0,0x66,'cc71c8b013fd41aeb5e80d792132ca0a21162c4d4bfbe18d45cd4501d5732d8e'),
          (0x12de50,0x40,'0ea893dd6af0df409755c3227356a2df61f3d843005706cc6c2fc02363421540'),
          (0x106e50,0x61,'452b6c95c3f90b7397459e9902fbeb3d34fb9f758af1884f2ab5dc0cefe8a455'),
          (0xb49a0,0xf0,'26053760b95200290dd3b4deec18d6a994ab34f478f764b84e5f61b9e53c58fb'),
          (0xb4920,0x65,'ca56a8f8c7c0ecea8ecdebc7e76ad0e699e824b918db5b1b099840de1c522234'),
          (0x126b20,0x3f,'102747fa2d771b95d877aad573417015a495df6bb2cce69a97f36ece7a8643c6'),
          (0x55970,0x52,'8b296b6f439e9846e990015df627c68e3995946c139bc30137048e785ed9d437'),
          (0x12c90,3,'e18aacce29affcdddaa5f641ac1ec12552e0fe9d066e6408941b1792818b8619')]
for a, size, sha in ranges:
    assert hashlib.sha256(read(a, size)).hexdigest() == sha, hex(a)
assert read(0x29e8a0, 39) == b'player_controller::update_melee_target\0'
assert read(0x28ce00, 16).hex() == '404c110020491100c05f110020481100'

sources = '\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
all_parts = {int(m[1], 16): m[0] for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}', sources, re.S)}
selected = {0x55b30, 0x55810, 0x114a20, 0x35e00, 0x1076b0, 0x35be0, 0x35c20, 0x35c80,
            0x4f450, 0x1d5640, 0x1d5780, 0x1d4f80,
            0x10ffd0,0x12d9d0,0x12dab0,0x12de50,0x12de80,0x106e50,0xb49a0,0x126b20,0x55970,0xb4920,0x12c90}
selected |= {a for a in all_parts if 0x5a3f0 <= a < 0x5a860}
parts = []
for a in sorted(selected):
    body = all_parts[a].replace('__imp__sub_', 'sub_')
    body = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityShoulderMelee\w+\(ctx, base\);[^\n]*\n', '', body)
    body = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityShoulderLock(?:Candidate|Distance|Membership)\(ctx, base\);[^\n]*\n', '', body)
    marker='\t// 0005A444 '
    if marker in body:
        body=body.replace(marker,'#ifdef MR_SHOULDER_LOCK_INTEGRATION\n\tif (native_hooks && lock_membership_hook) { X86_SAVE_FLAGS(); MinorityShoulderLockMembership(ctx, base); cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }\n#endif\n'+marker)
    marker='\t// 0005A5F3 '
    if marker in body:
        body=body.replace(marker,'#ifdef MR_SHOULDER_LOCK_INTEGRATION\n\tif (native_hooks) { X86_SAVE_FLAGS(); if (MinorityShoulderLockCandidate(ctx, base)) goto loc_0005A839; cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }\n#endif\n'+marker)
    marker='\t// 0005A813 '
    if marker in body:
        body=body.replace(marker,'#ifdef MR_SHOULDER_LOCK_INTEGRATION\n\tif (native_hooks && lock_distance_hook) { X86_SAVE_FLAGS(); MinorityShoulderLockDistance(ctx, base); cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }\n#endif\n'+marker)
    for site, name in hooks.items():
        marker = f'\t// {site:08X} '
        if marker in body:
            invoke = f'if ({name}(ctx, base)) goto loc_00110034;' if site == 0x110004 else f'{name}(ctx, base);'
            body = body.replace(marker, f'\tif (native_hooks) {{ X86_SAVE_FLAGS(); {invoke} cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }}\n' + marker)
    parts.append(body)
joined = '\n'.join(parts)
calls = set(re.findall(r'\bsub_([0-9A-F]{8})\b', joined))
output = ['// Private translated original executable fixture; do not distribute.\n']
output += [f'X86_FUNC(sub_{address});\n' for address in sorted(calls)]
output += [joined, '\nvoid LoadNativeConstants() {\n']
constants = set()
constants.update(range(0x2b3230, 0x2b3230 + 38*4, 4))
constants.update([0x287500,0x287504])
for line in joined.splitlines():
    m = re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)', line)
    if m:
        address = int(m[1], 16)
        constants.add(address)
        if 'X86_MEMF64' in line:
            constants.add(address + 4)
for a in sorted(constants):
    try:
        value = int.from_bytes(read(a,4),'little')
    except ValueError:
        continue
    output.append(f'W(0x{a:x}, uint32_t(0x{value:08x}));\n')
output.append('}\n')
Path('analysis/shoulder_combat_native_fixture.inc').write_text(''.join(output))
Path('analysis/shoulder-combat-native-witness-20261105.json').write_text(json.dumps({
    'ranges': [{'start': hex(a), 'size': size, 'sha256': sha} for a,size,sha in ranges],
    'hooks': {hex(a): n for a,n in hooks.items()},
    'functions': [hex(a) for a in sorted(selected)],
    'fixture_boundaries': [hex(int(a,16)) for a in sorted(calls) if int(a,16) not in selected],
}, indent=2) + '\n')
print('PASS: original melee selector, command, state and turn seam bytes; private native fixture prepared')
