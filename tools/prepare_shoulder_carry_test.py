"""Private original stable-carry facing slice; native turn is reused unchanged."""
from pathlib import Path
import re
import tomllib
import prepare_shoulder_movement_test
from check_initializer_seeds import read

guards={
    0x11efa0:'81ec1401000053555657894c2410',
    0x11fa04:'8b442410f6406c020f843d0300008b8c24300100008b9424280100006800008040518b8c243401000083c0205052e8797cfeffe913030000',
    0x11fd4f:'8b442410837808090f8495f9ffff8b0d18f82d008b40045f5e495d890d18f82d005b81c414010000c20c00'}
for a,h in guards.items():assert read(a,len(bytes.fromhex(h))).hex()==h,hex(a)
cfg=tomllib.loads(Path('config/game.toml').read_text(encoding='utf-8-sig'))
assert [h for h in cfg['hook'] if h['at']==0x11fa32]==[{'at':0x11fa32,'call':'MinorityShoulderCarryFacing'}]
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
body=re.search(r'X86_FUNC\(__imp__sub_0011EFA0\) \{.*?\n\}',source,re.S)[0]
body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityShoulderCarryFacing\(ctx, base\);[^\n]*\n','',body)
prefix=body[:body.index('\t// 0011EFAE ')].replace('__imp__sub_0011EFA0','CarryFacingNative')
section=body[body.index('loc_0011FA04:'):body.index('loc_0011FA3C:')]
section=section.replace('\t// 0011FA32 ', '\tif(carry_hooks){X86_SAVE_FLAGS();MinorityShoulderCarryFacing(ctx,base);cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;}\n\t// 0011FA32 ')
tail=body[body.index('loc_0011FD4F:'):]
tail=tail.replace('goto loc_0011F6F2;', 'CHECK(false);') # Stage9 exit is outside this stable-stage slice.
assert section.count('MinorityShoulderCarryFacing(')==1
Path('analysis/shoulder_carry_native_fixture.inc').write_text('// PRIVATE original stable-stage slice, do not distribute.\n'+prefix+section+tail+'\n')
print('PASS original11FA32 call, complete stable-stage tail/dead local, configured hook and native prologue; lifecycle dispatch is a controlled boundary')
