from pathlib import Path
import re
from check_native_preferences_contract import read
root=Path(__file__).resolve().parents[1]
source="\n".join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
selected={0xb6060,0x372b0,0xbb190,0x11270}
bodies=[]
for a in sorted(selected):
 m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)
 assert m,hex(a)
 bodies.append(m[0].replace('__imp__sub_','sub_'))
calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',"\n".join(bodies))}
out=['// Private original dispatcher fixture. Do not distribute.']
for a in sorted(selected|calls):out.append(f'X86_FUNC(sub_{a:08X});')
for a in sorted(calls-selected):out.append(f'X86_FUNC(sub_{a:08X}) {{ std::abort(); }}')
out+=bodies
for a,n,name in [(0xb646c,0x68,'jumps'),(0x2aceb8,124,'types')]:
 out.append(f'constexpr unsigned char {name}[] = {{'+','.join(str(v) for v in read(a,n))+'};')
(root/'analysis/native_cheats_fixture.inc').write_text("\n".join(out))
