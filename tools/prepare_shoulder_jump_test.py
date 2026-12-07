"""Private ordinary-jump accepted-command and update-return slices."""
from pathlib import Path
import re,tomllib
import prepare_shoulder_movement_test
from check_initializer_seeds import read
guards={0x118d47:'c7461000000000',0x118df4:'8b4f188b57108b4714',0x118e74:'8b473489464c',0x11a3b1:'8b4104ff0d18f82d005f83c43cc20c00'}
for a,h in guards.items():assert read(a,len(bytes.fromhex(h))).hex()==h,hex(a)
cfg=tomllib.loads(Path('config/game.toml').read_text(encoding='utf-8-sig'))
for a,name,target in [(0x118d47,'MinorityShoulderJumpCapture',None),(0x118df4,'MinorityShoulderJumpSnap',0x118e74),(0x11a3b1,'MinorityShoulderJumpFacing',None)]:
    expected={'at':a,'call':name}
    if target:expected['on_true']=target
    assert [h for h in cfg['hook'] if h['at']==a]==[expected]
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
def body(a):return re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
init=body(0x118c30)
# Remove regenerated hooks before injecting the fixture's explicit on/off control.
init=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityShoulderJumpCapture\(ctx, base\);[^\n]*\n','',init)
init=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tif \(MinorityShoulderJumpSnap\(ctx, base\)\).*?\n','',init)
init=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t\{ bool hook = MinorityShoulderJumpSnap\(ctx, base\);[^\n]*\n','',init)
assert 'MinorityShoulderJump' not in init
section=init[init.index('\t// 00118D47 '):init.index('\t// 00118E92 ')]
section=section.replace('\t// 00118D47 ','\tif(jump_hooks){X86_SAVE_FLAGS();MinorityShoulderJumpCapture(ctx,base);cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;}\n\t// 00118D47 ')
section=section.replace('\t// 00118DF4 ','\tif(jump_hooks && MinorityShoulderJumpSnap(ctx,base))goto loc_00118E74;\n\t// 00118DF4 ')
update=body(0x119c70);tail=update[update.index('loc_0011A3B1:'):]
tail=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityShoulderJumpFacing\(ctx, base\);[^\n]*\n','',tail)
tail=tail.replace('\t// 0011A3B1 ','\tif(jump_hooks){X86_SAVE_FLAGS();MinorityShoulderJumpFacing(ctx,base);cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;}\n\t// 0011A3B1 ')
out=['// PRIVATE original XBE slices; do not distribute.\n',body(0x1171f0),body(0x1d360)]
out+=['X86_FUNC(JumpInitNative){X86_LOAD_FLAGS();uint32_t ca=X86_MEM32(ctx.ebp),cb=1;\n',section,'X86_SAVE_FLAGS();}\n',
      'X86_FUNC(JumpReturnNative){X86_LOAD_FLAGS();uint32_t ca=0,cb=0;\n',tail]
Path('analysis/shoulder_jump_native_fixture.inc').write_text('\n'.join(out))
print('PASS pinned original jump capture/snap/velocity continuation and update-return seams/config; native lifecycle dispatch remains a controlled boundary')
