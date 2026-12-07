"""Extract private original hero portrait and apply paths for an offline fixture."""
from pathlib import Path
import hashlib, re, sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_initializer_seeds import read, root

for begin, end, expected in [
    (0x1b5283, 0x1b52e3, '2fb28597b4ad9fb670e15166bc3d69e7cae42679553860961cbdada5c461b8ed'),
    (0x1b08d0, 0x1b0a10, '62326eb3879fb466499814ad037b9bf4f7e19a0fa4a55847fb9b7a44849d6e83'),
    (0x1bd039, 0x1bd363, '049818d62ad3442df72f8f1ca0ae0cc5fe668f0a11c389d304b2e26802c94b8f'),
]:
    assert hashlib.sha256(read(begin, end-begin)).hexdigest() == expected, hex(begin)
source = '\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts = {int(m[1],16):m[0].replace('__imp__sub_','sub_') for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',source,re.S)}
action = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityStorageBack[^\n]*\n', '', parts[0x1bf020])
assert 'Minority' not in action
update = parts[0x1bf0a0]
prologue = update[update.index('\t// 001BF0A0 '):update.index('\t// 001BF0B6 ')]
tail = update[update.index('loc_001BF3F3:'):update.index('\n}', update.index('loc_001BF3F3:'))]
assert tail.count('MinorityPanelPointer') == 1
tail = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityStorageSelect[^\n]*\n', '', tail)
assert 'MinorityStorage' not in tail
native = action + '\n' + parts[0x1b08d0] + '\nX86_FUNC(NativeHeroesUpdate) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n' + prologue + '\n' + tail + '\n}'
targets = sorted(set(re.findall(r'\bsub_([0-9A-F]{8})\(ctx, base\)',native)))
controlled = {0x1bf020,0xb0be0,0xb0890,0xb3490,0xb3dd0,0x975f0,0x3d4c0,0x3d530,0x1cd7d0}
declarations = '\n'.join(f'X86_FUNC(sub_{x});' for x in targets)
stubs = '\n'.join(f'X86_FUNC(sub_{x}) {{ Unexpected(0x{x}); }}' for x in targets if int(x,16) not in controlled)
tables = []
for address,size in [(0x1b6724,24),(0x1bee80,0x130),(0x1bf084,20),(0x1bf8d8,40),(0x1b09f8,24)]:
    values=read(address,size)
    tables.append(f'{{ const uint8_t bytes[] = {{{",".join(str(v) for v in values)}}}; std::memcpy(base+0x{address:x},bytes,sizeof(bytes)); }}')
(root/'analysis/menu_heroes_native_fixture.inc').write_text('// PRIVATE original executable-derived fixture. Do not distribute.\n'+declarations+'\n'+native+'\n'+stubs+'\nvoid NativeTables(uint8_t* base) {\n'+'\n'.join(tables)+'\n}\n')
print('PASS original hero portrait mode2 geometry and native panel/apply paths extracted; no game launched.')
