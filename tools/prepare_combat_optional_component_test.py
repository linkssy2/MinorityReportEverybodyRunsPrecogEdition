"""Private original melee tail, command query and optional-component setter."""
from pathlib import Path
import hashlib, json, re, struct, tomllib

root = Path(__file__).resolve().parents[1]
image = (root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(image).hexdigest() == '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
base = struct.unpack_from('<I', image, 0x104)[0]
count, table = struct.unpack_from('<II', image, 0x11c)
sections = [struct.unpack_from('<6I', image, table-base+i*56) for i in range(count)]
def read(a, n):
    for _, va, _, raw, size, _ in sections:
        if va <= a and a+n <= va+size: return image[raw+a-va:raw+a-va+n]
    raise ValueError(hex(a))
assert read(0x1170f2,4) == bytes.fromhex('8b4c2410')
assert read(0x1295a8,6) == bytes.fromhex('888194000000')
assert read(0x117112,7) == bytes.fromhex('8b8c24bc000000')
cfg = tomllib.loads((root/'config/game.toml').read_text())
assert [h for h in cfg['hook'] if h['at']==0x1170f2] == [dict(at=0x1170f2, call='MinorityMeleeMissingProcedural', on_true=0x117112)]
source = '\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts = {int(m[1],16):m[0].replace('__imp__sub_','sub_') for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',source,re.S)}
tail = parts[0x115fc0]
tail = tail[tail.index('\t// 001170CC '):tail.index('\t// 00117121 ')]
tail = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t\{ bool hook = MinorityMeleeMissingProcedural\(ctx, base\);[^\n]*\n','',tail)
assert 'Minority' not in tail
tail = tail.replace('\t// 001170F2 ', '\tif (native_hook) { X86_SAVE_FLAGS(); bool skip=MinorityMeleeMissingProcedural(ctx,base); cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; if(skip) goto loc_00117112; }\n\t// 001170F2 ')
output = ['// PRIVATE original executable-derived fixture. Do not distribute.',
          'X86_FUNC(sub_0012DE80); X86_FUNC(sub_001295A0); X86_FUNC(sub_0002BE90);',
          parts[0x12de80].replace('sub_0012DE80','NativeQuery'),
          parts[0x1295a0].replace('sub_001295A0','NativeSetter'),
          'X86_FUNC(NativeMeleeTail) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n'+tail+'\nX86_SAVE_FLAGS();\n}']
(root/'analysis/combat_optional_component_native_fixture.inc').write_text('\n'.join(output)+'\n')
(root/'analysis/combat-optional-component-native-witness.json').write_text(json.dumps(dict(
    original_xbe_sha256=hashlib.sha256(image).hexdigest(),
    hook='1170F2 -> 117112', tail='1170CC..117121',
    native_functions=['12DE80 command-list query','1295A0 byte/dword procedural setter'],
    boundaries=['Earlier melee-state selection is outside this tail fixture',
                'Following2BE90 attachment query is controlled; native preceding call/stack/arguments execute',
                'Guest page0 is protected; original null path must reproduce exact write+94',
                'Producer/null ownership is independently audited; this fixture proves the consuming seam']),indent=2)+'\n')
print('PASS prepared original1170CC..117121 melee tail,12DE80 query,1295A0 setter and pinned1170F2 hook')
