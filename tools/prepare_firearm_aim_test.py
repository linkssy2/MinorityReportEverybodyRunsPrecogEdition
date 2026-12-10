from pathlib import Path
import re,json
from check_initializer_seeds import read
root=Path(__file__).resolve().parents[1]
assert read(0x136688,8)==bytes.fromhex('d9442408d84c240c')
text=(root/'generated/game/x86_recomp.30.cpp').read_text()
parts=[]
for a in (0x1365d0,0x136680):
 m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',text,re.S);assert m
 s=m[0].replace('__imp__sub_','sub_')
 s=re.sub(r'^\s*MinorityFirearmAimConvergence\(ctx, base\);[^\n]*\n','',s,flags=re.M)
 if a==0x136680:s=s.replace('// 00136688 ', 'if(patched) MinorityFirearmAimConvergence(ctx,base);\n\t// 00136688 ')
 parts.append(s)
constants={int(a,16)for a in re.findall(r'//[^\n]*\[(0x[0-9A-F]+)\]','\n'.join(parts))}
fixture=(root/'tests/firearm_aim_convergence_test.cpp').read_text().replace('../src/game/','../../src/game/')
fixture=fixture.replace('// CONSTANTS','\n'.join(f'W(0x{a:x},uint32_t(0x{int.from_bytes(read(a,4),"little"):x}));'for a in sorted(constants)))
sample=json.loads((root/'analysis/high-fps-20261209/rifle-mixer-unlimited.json').read_text())['samples'][-1]
checks=[]
for m in sample['mixers']:
 offset=m['offset'];checks.append(f'Setup();W(proc+{offset}+4,pair+{len(m["pairs"])*64}u);')
 for i,q in enumerate(m['pairs']):
  checks.extend(f'W(pair+{i*64+4+j*4},{float(v):.17e}f);'for j,v in enumerate(q))
 # ReadProcessMemory may capture post-blend quaternions, after native1364D0
 # normalizes them. The cached angle describes the earlier measurement. Only
 # use these pairs for candidate acceptance, not a native-failure witness.
 checks.append(f'patched=true;CHECK(Advance(900,{offset}));')
fixture=fixture.replace('// LIVE MIXERS','\n'.join(checks))
(root/'analysis/high-fps-20261209/firearm-aim-fixture.cpp').write_text(fixture+'\n'+'\n'.join(parts))
print('PASS original aim distance/timestep seam bytes and native helper extraction')
