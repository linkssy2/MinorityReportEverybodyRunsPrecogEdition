"""Private native results action dispatch and handlers; no game launch."""
from pathlib import Path
import re, struct, sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_initializer_seeds import read, root
source = '\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts = {int(m[1],16):m[0].replace('__imp__sub_','sub_') for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',source,re.S)}
action = parts[0x1bf020]
action = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityStorageBack[^\n]*\n', '', action)
assert 'Minority' not in action
update = parts[0x1bf0a0]
prologue = update[update.index('\t// 001BF0A0 '):update.index('\t// 001BF0B6 ')]
tail = update[update.index('loc_001BF3F3:'):update.index('\n}', update.index('loc_001BF3F3:'))]
assert tail.count('MinorityPanelPointer') == 1
tail = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityStorageSelect[^\n]*\n', '', tail)
assert 'MinorityStorage' not in tail
native = action + '\nX86_FUNC(NativeResultsUpdate) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n' + prologue + '\n' + tail + '\n}'
targets = sorted(set(re.findall(r'\bsub_([0-9A-F]{8})\(ctx, base\)',native)))
controlled = {0x1bf020,0x1c2c70,0xb49a0,0xe2190,0xbb600,0x3b3c0,0xa3640}
declarations = '\n'.join(f'X86_FUNC(sub_{x});' for x in targets)
stubs = '\n'.join(f'X86_FUNC(sub_{x}) {{ Unexpected(0x{x}); }}' for x in targets if int(x,16) not in controlled)
tables = []
for address,size in [(0x1b6724,24),(0x1bee80,0x130),(0x1bf084,20),(0x1bf8d8,40)]:
    values=read(address,size)
    tables.append(f'{{ const uint8_t bytes[] = {{{",".join(str(v) for v in values)}}}; std::memcpy(base+0x{address:x},bytes,sizeof(bytes)); }}')
(root/'analysis/menu_results_native_fixture.inc').write_text('// PRIVATE original executable-derived fixture. Do not distribute.\n'+declarations+'\n'+native+'\n'+stubs+'\nvoid NativeTables(uint8_t* base) {\n'+'\n'.join(tables)+'\n}\n')
assert read(0x1bf403,3)==bytes.fromhex('83f809')
assert read(0x1bcfc6,28)==bytes.fromhex('68dcb12b00e8a05c000083c404b8030000005f5e5d5b83c460c20400')
print('PASS prepared native state4 dispatch,1BF020/panel action handlers; controlled audio, allocation/queue and exit-selection leaves')

assert read(0x1bfd51,10).hex()=='8b54243c52e865090100'
assert read(0x1ac160,5).hex()=='e88b400200'
assert read(0x1ac16b,6).hex()=='89863c050000'
assert read(0x1d021d,6).hex()=='c70688f92800'
assert read(0x1bfd64,18).hex()=='8b0de0f62e008981484100008b8d3c050000'
storage=parts[0x1bf920]
storage=storage[storage.index('\t// 001BFD51 '):storage.index('\t// 001BFD70 ')]
if 'MinorityStorageDialogPointer' not in storage:
    storage=storage.replace('\t// 001BFD55 ','\tX86_SAVE_FLAGS(); MinorityStorageDialogPointer(ctx,base);\n\t// 001BFD55 ')
storage=storage.replace('MinorityStorageDialogPointer(ctx, base);','if(storage_pointer_enabled)MinorityStorageDialogPointer(ctx, base);').replace('MinorityStorageDialogPointer(ctx,base);','if(storage_pointer_enabled)MinorityStorageDialogPointer(ctx,base);')
dialog=parts[0x1d06c0]
seeds=[]
for a in sorted(set(int(x,16) for x in re.findall(r'0x(0028[0-9A-F]{4})',dialog))):
    seeds.append(f'{{ const uint8_t b[] = {{{",".join(str(v) for v in read(a,4))}}}; std::memcpy(base+0x{a:x},b,4); }}')
(root/'analysis/storage_dialog_native_fixture.inc').write_text('// PRIVATE original choice handler and storage-result publication.\nX86_FUNC(sub_001F2B58); X86_FUNC(sub_001C2C70); X86_FUNC(sub_001D0650);\n'+dialog+'\nX86_FUNC(StorageDialogUpdate) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n'+storage+'\nloc_001BFD7C: X86_SAVE_FLAGS();\n}\nvoid StorageSeeds(uint8_t* base){'+''.join(seeds)+'}\n')
