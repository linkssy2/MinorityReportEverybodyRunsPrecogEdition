"""Validate retail input contracts and extract a private actual-code fixture."""
from pathlib import Path
import hashlib
import json
import re
import struct
import tomllib

root = Path(__file__).resolve().parents[1]
xbe = (root / 'assets/default.xbe').read_bytes()
assert hashlib.sha256(xbe).hexdigest() == '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
base = struct.unpack_from('<I', xbe, 0x104)[0]
count, table = struct.unpack_from('<II', xbe, 0x11c)
sections = [struct.unpack_from('<6I', xbe, table-base+i*56) for i in range(count)]
def read(va, size):
    for _, start, _, raw, length, _ in sections:
        if start <= va and va + size <= start + length:
            return xbe[raw+va-start:raw+va-start+size]
    raise ValueError(hex(va))

seams = (0x50102, 0x501ac, 0x50255, 0x50300)
for address in seams:
    assert read(address, 30).hex() == '8590fc000000740c85d57512099000010000eb0a85d57406099004010000', hex(address)
assert read(0x9b28f, 13).hex() == '83c404506a018bcee8a450fbff'
assert read(0x2a74c0+6*4, 4) == struct.pack('<I', 0x2a73fc)
assert read(0x2a73fc, 14) == b'PAD_BUTTON_L3\0'
ranges = [(0x50060, 0x2d6, 'b7818d56725272277d34df4cb71a0b143e7621ff41afc68ccbfc00f64502bb6a'),
          (0x4ff20, 25, 'aa9979420d34e723cd8dd925084dbcfc7fe67f0e0ea4e82977ff2cf6368c60ab'),
          (0x4fe90, 54, '41d9e268b215d1b7bfc423fa81f679182a6e59f23708d0f30b7909a0f0dde290'),
          (0x50340, 126, '15f100440db1a73ad9c70a2c1c6b374d1c766a09817c6e0022e6a5b7d2360820'),
          (0x507c0, 150, 'e76ec4df67e71cc719e8c6e8dd41cde8016dd7b363d8e512f2897ae3e2da107a'),
          (0x50860, 39, 'e3f428f0fdd93d19a08123483bb5931e9b11a6a8cb9a303f089a013c652b753c'),
          (0x57100, 78, '5549d47749fb266ac00cecce3b0ef0b0360caaf17e7b58dace5a6373a0bc79d9'),
          (0x57150, 196, 'fc41458c7b23559a6b320e54693681aaa06c9c75b2bc8264259745a38edb83c1')]
for va, size, sha in ranges:
    assert hashlib.sha256(read(va, size)).hexdigest() == sha, hex(va)
cfg = tomllib.loads((root / 'config/game.toml').read_text(encoding='utf-8-sig'))
for address in seams:
    assert [h for h in cfg['hook'] if h['at'] == address] == [{'at': address, 'call': 'MinorityPcActions'}]

pad = (root / 'assets/pad_xbox.cfg').read_bytes()
assert hashlib.sha256(pad).hexdigest() == '4eb4155ce54c1d05c593e2b9fb2cfe5a321f9074ad49482cb092d1f66dd34355'
offset = 0
def word():
    global offset
    v = struct.unpack_from('<I', pad, offset)[0]
    offset += 4
    return v
assert word() == 0x50434647 and word() == 0x3f800000
presets = []
for _ in range(word()):
    n = word(); name = pad[offset:offset+n].rstrip(b'\0').decode(); offset += n
    rows = [(word(), word()) for _ in range(word())]
    mapping = [0xffffffff] * 16
    for action, button in rows:
        assert 0 <= action < 16 and 0 <= button <= 16
        mapping[action] = button
    presets.append((name, mapping))
assert offset == len(pad) and len(presets) == 4

sources = '\n'.join(p.read_text() for p in (root / 'generated/game').glob('x86_recomp.*.cpp'))
selected = [0x50060, 0x4ff20, 0x4ff60, 0x4fe90, 0x50340, 0x50860]
output = ['// Private original executable/asset fixture; do not distribute.\n']
output += [f'X86_FUNC(sub_{a:08X});\n' for a in selected]
for a in selected:
    m = re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}', sources, re.S)
    assert m, hex(a)
    body = m[0].replace('__imp__sub_', 'sub_')
    # Regenerated code reloads flags on the same line as the hook. Strip that whole
    # pair before adding the fixture switch, including when running after a full build.
    body, stripped = re.subn(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityPc(?:Crouch|Actions)\(ctx, base\);[^\n]*\n', '', body)
    assert stripped <= 4 and not re.search(r'MinorityPc(?:Crouch|Actions)\(', body), hex(a)
    for address in seams:
        marker = f'\t// {address:08X} '
        if marker in body:
            body = body.replace(marker, '\tif (native_hooks) { X86_SAVE_FLAGS(); MinorityPcActions(ctx, base); cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }\n'+marker)
    assert body.count('MinorityPcActions(ctx, base);') == (4 if a == 0x50060 else 0)
    output.append(body+'\n')
output.append('constexpr uint32_t presets[4][16] = {\n')
output += ['{'+','.join(f'0x{v:x}u' for v in mapping)+'}, // '+name+'\n' for name, mapping in presets]
output.append('};\n')
(root / 'analysis/pc_crouch_native_fixture.inc').write_text(''.join(output))
assert read(0x287628, 12) == struct.pack('<3I', 2, 5, 4)
fire = ['// Private original fire queries, with shoulder overrides absent.\n']
for address in (0x57100, 0x57150):
    m = re.search(r'X86_FUNC\(__imp__sub_'+f'{address:08X}'+r'\) \{.*?\n\}', sources, re.S)
    assert m, hex(address)
    body = m[0].replace('__imp__sub_', 'sub_')
    body = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityShoulder\w+\(ctx, base\);[^\n]*\n', '', body)
    assert 'MinorityShoulder' not in body
    fire.append(body+'\n')
(root / 'analysis/pc_actions_fire_fixture.inc').write_text(''.join(fire))
(root / 'analysis/pc-crouch-native-witness.json').write_text(json.dumps({
    'hooks': [hex(a) for a in seams], 'input_function': '0x50060',
    'logical_actions': {'jump': 0, 'crouch': 1, 'block_grab': 3, 'unarmed_kick': 4, 'attack_fire': 5, 'arm_weapon': 6,
                        'previous_weapon': 7, 'next_weapon': 8},
    'native_fire_actions': [2, 5, 4],
    'original_ranges': [{'start': hex(a), 'size': n, 'sha256': sha} for a, n, sha in ranges],
    'presets': [{'name': name, 'mapping': mapping} for name, mapping in presets],
    'boundaries': ['host focused input snapshot', 'committed guest pages'],
}, indent=2)+'\n')
print('PASS original XBE/preset identity, action-edge seam/config and native input fixture extraction')

# Actual arm/holster request consumer, ending before subsequent firing/timers.
# Equipment availability and final weapon animation remain explicit boundaries.
assert hashlib.sha256(read(0x5913b, 0x8c)).hexdigest() == 'c62fb77394f7411b7b2543b325486e8afcb34a099cf36537d097365d0452f007'
m = re.search(r'X86_FUNC\(__imp__sub_00059080\) \{.*?\n\}', sources, re.S)
assert m
body = m[0].replace('__imp__sub_', 'sub_')
piece = body[body.index('\t// 0005913B '):body.index('loc_000591C7:')]
assert 'Minority' not in piece
(root/'analysis/pc_weapon_request_fixture.inc').write_text(
    '// PRIVATE original5913B..591C7 arm request slice; do not distribute.\n'
    'X86_FUNC(NativeWeaponRequest) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n'+piece+'\nloc_000591C7: return;\n}\n')
print('PASS original native arm/holster request slice5913B..591C7; equipment/animation are controlled boundaries')

# Keep native direction, consumed edge, inventory holes and modulo wrap. Stop
# before object attachment/script dispatch; those are unchanged by the mapping.
cycle_ranges = [(0x57ab3,0x10c),(0xf6a10,0x1d),(0xf7450,0x27),(0x35e00,0x82)]
cycle = ['// PRIVATE original57AB3..57BBF selection; attachment remains native.\n']
for a in (0xf6a10,0xf7450,0x35e00):cycle.append(f'X86_FUNC(sub_{a:08X});\n')
for a in (0xf6a10,0xf7450,0x35e00):
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',sources,re.S)
    assert m,hex(a)
    cycle.append(m[0].replace('__imp__sub_','sub_')+'\n')
m=re.search(r'X86_FUNC\(__imp__sub_00057A70\) \{.*?\n\}',sources,re.S)
assert m
body=m[0].replace('__imp__sub_','sub_')
piece=body[body.index('\t// 00057AB3 '):body.index('\t// 00057BBF ')]
for address,callback in [('00057AD4','MinorityPcWeaponCycle'),('00057B43','MinorityPcWeaponCycleStart')]:
    piece=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t'+callback+r'\(ctx, base\);[^\n]*\n','',piece)
    piece=piece.replace('\t// '+address+' ', '\tif(native_hooks){ X86_SAVE_FLAGS(); '+callback+'(ctx,base); cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;}\n\t// '+address+' ',1)
cycle.append('X86_FUNC(NativeCycleSelection) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n'+piece+'\nloc_00057C6B: return;\n}\n')
(root/'analysis/pc_cycle_native_fixture.inc').write_text(''.join(cycle))
(root/'analysis/pc-cycle-native-witness.json').write_text(json.dumps({
    'ranges':[{'address':hex(a),'size':n,'sha256':hashlib.sha256(read(a,n)).hexdigest()} for a,n in cycle_ranges],
    'previous_action':7,'next_action':8,'next_increment':'0x57b45','previous_decrement':'0x57b74',
    'boundary':'begins after type2F inventory lookup/initialization; stops before native equipment attachment/script dispatch',
},indent=2)+'\n')
print('PASS native weapon-cycle query/index/hole/wrap slice and real registry lookup extracted')
