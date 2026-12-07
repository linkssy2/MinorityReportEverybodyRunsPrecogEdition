"""Extract private retail root evaluation/delta code and authored run keys."""
from pathlib import Path
import gzip
import hashlib
import json
import re
import struct
import tomllib

root = Path(__file__).resolve().parents[1]
xbe = (root / 'assets/default.xbe').read_bytes()
xbe_sha = '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
assert hashlib.sha256(xbe).hexdigest() == xbe_sha
image_base = struct.unpack_from('<I', xbe, 0x104)[0]
n, table = struct.unpack_from('<II', xbe, 0x11c)
sections = [struct.unpack_from('<6I', xbe, table-image_base+56*i) for i in range(n)]
def read(a, size):
    for _, start, _, raw, length, _ in sections:
        if start <= a and a+size <= start+length:
            return xbe[raw+a-start:raw+a-start+size]
    raise ValueError(hex(a))

guards = {0x13069d: '84db0f8447010000', 0x1311db: '8b4424108b4808e8f949f0ff84db',
          0x1304ed: '74158bcfe82a57f0ff8b7f5457b9d0222e00e84ceff1ff',
          0x130f03: '0f9cc384db74198bcfe80f4df0ff8b7f5457b9a0232e00e831e5f1ff8b6c2410',
          0x1307d5: '8b4e08d947048b1151d91c246850222e00ff92f0010000',
          0x287428: '40d50200', 0x2872f8: '60b70200808c0200',
          0x28d44c: '40761300b01d1300c01d1300d037130030381300003a1300d0381300'}
for a, h in guards.items():
    assert read(a, len(bytes.fromhex(h))).hex() == h, hex(a)
hooks = {0x13069d: 'MinorityShoulderRunRootSingle', 0x1311db: 'MinorityShoulderRunRootBlend'}
cfg = tomllib.loads((root/'config/game.toml').read_text(encoding='utf-8-sig'))
for a, hook in hooks.items():
    assert [h for h in cfg['hook'] if h['at'] == a] == [{'at': a, 'call': hook}]

parts = [0x130450,0x130c60,0x12ffa0,0x12ffff,0x12fe50,0x132e00,0x133080,0x133200,
         0x133830,0x1338d0,0x1337e0,0x133a00,0x12f230,0x1333d0,0x133430,0x132b80,
         0x131e00,0x10f7e0,0x12fd90,0x12fdf0,0x2d540,0x2b760,0x28cd0,0x35be0,
         0x35c20,0x35c80,0x4f450,0xaed20,0xb01f0,0x1d730,0x1d760,0x16e40,0xaf420,
         0x1d5640,0x1d4f80,0x11feb0,0x1d5780,0x1d440,0x1d3e0,0x1d410,0x121950]
source = '\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
bodies = []
for a in parts:
    m = re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}', source, re.S)
    assert m, hex(a)
    body = m[0].replace('__imp__sub_', 'sub_')
    for site, hook in hooks.items():
        # A regenerated hook and its flag reload share one line. Remove both.
        body = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t'+hook+r'\(ctx, base\);[^\n]*\n', '', body)
        assert hook+'(' not in body
        marker = f'\t// {site:08X} '
        if marker in body:
            kind = 0 if site == 0x13069d else 1
            body = body.replace(marker, f'\t++seam_calls[{kind}]; if (native_hooks) {{ X86_SAVE_FLAGS(); {hook}(ctx, base); cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }}\n'+marker)
            assert body.count(hook+'(ctx, base)') == 1
    if a == 0x10f7e0:
        body = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityShoulderDirectionalClock\(ctx, base\);[^\n]*\n', '', body)
        marker='\t// 0010F7EA '
        body=body.replace(marker,'\tif(native_hooks){X86_SAVE_FLAGS();MinorityShoulderDirectionalClock(ctx,base);cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;}\n'+marker)
        assert body.count('MinorityShoulderDirectionalClock(ctx,base)')==1
    assert 'Minority' not in body or a in (0x130450, 0x130c60,0x10f7e0)
    bodies.append(body)
code = '\n'.join(bodies)
calls = {int(v,16) for v in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
out = ['// PRIVATE original game code and assets; do not distribute.\n']
out += [f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(parts))]
out += [code, '\n']
# Preserve the production CRT math bridge. All other omitted branches fail closed.
for a in sorted(calls-set(parts)-{0x1f346c,0x37b00}):
    out.append(f'X86_FUNC(sub_{a:08X}) {{ std::fprintf(stderr,"unexpected native boundary {a:08X}\\n"); CHECK(false); }}\n')

packed = (root/'assets/hero/precrime.gz').read_bytes()
assert hashlib.sha256(packed).hexdigest() == '106b8e1786770f0ae9154e453688dedb03023da5f0deea63bbf0251ab034d712'
data = gzip.decompress(packed)
assert data[:4] == b'KAPF'
u32 = lambda d,a: struct.unpack_from('<I',d,a)[0]
at=32; entries=[]
for _ in range(u32(data,28)):
    size=u32(data,at);at+=4;name=data[at:at+size].rstrip(b'\0').decode();at+=size
    size=u32(data,at);at+=4;entries.append((name,size))
clip=None;carry=None
for name,size in entries:
    if name == 'JB_CALM_RUN.anml': clip=data[at:at+size]
    if name == 'JB_grab_move_forward.anml': carry=data[at:at+size]
    at=(at+size+3)&~3
assert clip and hashlib.sha256(clip).hexdigest() == '44508ffe2656387d3a5e9081d5b5761d78513a01807944b598bd058aed50fe24'
track=u32(clip,0x58);channel=u32(clip,track+8);count=u32(clip,channel)
keys=[struct.unpack_from('<4I',clip,channel+8+16*i) for i in range(count)]
rotation=u32(clip,track+12)
assert all(struct.unpack_from('<4h',clip,rotation+12+12*i) == (32767,0,0,0) for i in range(u32(clip,rotation)))
out.append(f'constexpr float run_duration = {struct.unpack_from("<f",clip,0x10)[0]:.16g}f;\n')
out.append('constexpr uint32_t run_keys[][4] = {\n')
out += ['{'+','.join(f'0x{v:08x}u' for v in key)+'},\n' for key in keys]
out.append('};\n')
assert carry and hashlib.sha256(carry).hexdigest() == 'e3b3e96893f53bb7637da729b9afddb122c650c748cdedf439fd88d6bc8d9eb0'
carry_track=u32(carry,0x58);carry_channel=u32(carry,carry_track+8);carry_count=u32(carry,carry_channel)
carry_rotation=u32(carry,carry_track+12)
assert struct.unpack_from('<f',carry,0x10)[0] == 1
assert all(struct.unpack_from('<4h',carry,carry_rotation+12+12*i)==(32767,0,0,0) for i in range(u32(carry,carry_rotation)))
out.append('constexpr uint32_t carry_keys[][4] = {\n')
out += ['{'+','.join(f'0x{v:08x}u' for v in struct.unpack_from('<4I',carry,carry_channel+8+16*i))+'},\n' for i in range(carry_count)]
out.append('};\n')
(root/'analysis/shoulder_run_root_native_fixture.inc').write_text(''.join(out))
(root/'analysis/shoulder-run-root-native-witness.json').write_text(json.dumps({
    'original_xbe_sha256': xbe_sha,
    'original_guards': {f'{a:08X}': h for a,h in guards.items()},
    'native_functions': [f'{a:08X}' for a in parts],
    'hook_calls_per_extracted_body': 1,
    'authored_clip_sha256': hashlib.sha256(clip).hexdigest(),
    'key_count': count,
    'identity_rotation_keys': u32(clip,rotation),
    'carry_clip_sha256':hashlib.sha256(carry).hexdigest(), 'carry_key_count':carry_count,
    'carry_identity_rotation_keys':u32(carry,carry_rotation),
    'controlled_boundaries': ['Focused host Run/view snapshot and pending-melee state',
        'Guest committed pages', '37B00 fixed true; auxiliary player-state skip branch',
        'Identity authored root quaternion represented by absent optional rotation channel',
        'Preallocated entity delta accumulator; omitted allocation/event branches fail closed'],
}, indent=2)+'\n')
print(f'PASS original root seams/config, {len(parts)} native functions and {count} authored John run keys')

