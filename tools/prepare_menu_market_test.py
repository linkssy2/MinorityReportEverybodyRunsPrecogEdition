"""Extract private original Black Market input, confirmation and image-layout paths."""
from pathlib import Path
import re
from check_initializer_seeds import read, root
import check_menu_pointer_panels_contract

source = '\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts = {int(m[1],16):m[0].replace('__imp__sub_','sub_') for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',source,re.S)}
action = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityStorageBack[^\n]*\n', '', parts[0x1bf020])
assert 'Minority' not in action
update = parts[0x1bf0a0]
prologue = update[update.index('\t// 001BF0A0 '):update.index('\t// 001BF0B6 ')]
tail = update[update.index('loc_001BF3F3:'):update.index('\n}', update.index('loc_001BF3F3:'))]
tail = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityStorageSelect[^\n]*\n', '', tail)
assert tail.count('MinorityPanelPointer') == 1 and 'MinorityStorage' not in tail
native = action+'\n'+parts[0x1b8670]+'\n'+parts[0x1b0a10]+'\nX86_FUNC(NativeMarketUpdate) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n'+prologue+'\n'+tail+'\n}'
targets = sorted(set(re.findall(r'\bsub_([0-9A-F]{8})\(ctx, base\)',native)))
implemented = {0x1bf020,0x1b8670,0xb0be0,0xb0890,0xb3490,0xb3dd0,0xacb60,0xb0810,0x1c1d50,0x1c1d00,0x1b1480,0x1b1280,0x1c2880,0x1b81f0,0x1cd7d0}
declarations='\n'.join(f'X86_FUNC(sub_{x});' for x in targets)
stubs='\n'.join(f'X86_FUNC(sub_{x}) {{ Unexpected(0x{x}); }}' for x in targets if int(x,16) not in implemented)
tables=[]
for address,size in [(0x1bee80,0x130),(0x1bf084,20),(0x1bf8d8,40),(0x28f6d0,4),(0x2859c0,4),(0x286e5c,4)]:
    values=read(address,size)
    tables.append(f'{{ const uint8_t bytes[] = {{{",".join(str(v) for v in values)}}}; std::memcpy(base+0x{address:x},bytes,sizeof(bytes)); }}')
(root/'analysis/menu_market_native_fixture.inc').write_text('// PRIVATE executable-derived fixture. Do not distribute.\n'+declarations+'\n'+native+'\n'+stubs+'\nvoid NativeTables(uint8_t* base) {\n'+'\n'.join(tables)+'\n}\n')
print('PASS original market input, Buy confirmation/error and three-preview layout paths extracted.')
