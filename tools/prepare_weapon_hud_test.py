"""Private original ammo-number formatting slice; no title/asset mutation."""
from pathlib import Path
import hashlib, json, re, struct

root = Path(__file__).resolve().parents[1]
xbe = (root / 'assets/default.xbe').read_bytes()
assert hashlib.sha256(xbe).hexdigest() == '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
u = lambda at: struct.unpack_from('<I', xbe, at)[0]
def read(at, size):
    for i in range(u(0x11c)):
        p = u(0x120) - u(0x104) + 56*i
        va, raw, length = u(p+4), u(p+12), u(p+16)
        if va <= at and at+size <= va+length:
            return xbe[raw+at-va:raw+at-va+size]
    raise ValueError(hex(at))

assert read(0x1cc0f1, 10).hex() == '8b6f1c8bcfe895b4f1ff'
assert read(0x1cc0fb, 15).hex() == '66ff057ac62a0081fb544142428bf8'
assert read(0x2bdcb8, 4) == b'/\x00\x00\x00'
source = '\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
start = source.index('\t// 001CC0F1 ')
end = source.index('\t// 001CC1C4 ', start)
code = source[start:end].replace('__imp__sub_', 'sub_')
code = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityWeaponAmmoHud\(ctx, base\);[^\n]*\n', '', code)
assert 'MinorityWeaponAmmoHud' not in code
code = code.replace('\t// 001CC0FB ', '\tif (hud_hook) MinorityWeaponAmmoHud(ctx,base);\n\t// 001CC0FB ')
calls = sorted(set(re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)', code)))
out = '// PRIVATE original title code. Do not distribute.\n'
out += ''.join(f'X86_FUNC(sub_{a});\n' for a in calls)
out += 'X86_FUNC(NativeAmmoFormat) {\nuint32_t ca=0,cb=0;uint8_t cf=0,zf=0,sf=0,of=0,pf=0;\n'+code+'}\n'
(root/'analysis/weapon_hud_native_fixture.inc').write_text(out)
(root/'analysis/weapon-hud-native-witness.json').write_text(json.dumps({
    'original_xbe_sha256': hashlib.sha256(xbe).hexdigest(),
    'slice': '1CC0F1..1CC1C3',
    'slice_sha256': hashlib.sha256(read(0x1cc0f1, 0x1cc1c4-0x1cc0f1)).hexdigest(),
    'hook_original': read(0x1cc0fb, 0x15).hex(),
    'separator': read(0x2bdcb8, 4).decode('ascii'),
    'boundaries': 'Native E7590 capacity and string allocation/format leaves controlled. Original numeric operand/branch/concatenation sequence executes; renderer unchanged and not run.'
}, indent=2)+'\n')
print('Prepared original ammo HUD format slice with pinned native separator/operand contract.')
