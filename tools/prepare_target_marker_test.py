"""Pin the native ground-reticle branch; leave its geometry emission as a counted leaf."""
from pathlib import Path
import hashlib, re
from check_initializer_seeds import read, cfg

assert hashlib.sha256(read(0x19b660,0x3f)).hexdigest() == 'a0703e46c3d48000d54b069d8311c1048eccc4b5778d257c7d8f9e324d5dec63'
assert read(0x19b695,9).hex() == '8bce5ee9f3fcffff5e'
assert read(0x19b69d,2).hex() == '5ec3'
hook=next(h for h in cfg['hook'] if h['at']==0x19b695)
assert hook['call']=='MinorityShoulderHideFootMarker' and hook['on_true']==0x19b69d
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
body=re.search(r'X86_FUNC\(__imp__sub_0019B660\) \{.*?\n\}',source,re.S)[0]
body=body.replace('__imp__sub_','sub_')
body=re.sub(r'^\t.*MinorityShoulderHideFootMarker\(ctx, base\).*\n','',body,flags=re.M)
start=body.index('loc_0019B390:');end=body.index('loc_0019B660:')
body=body[:start]+'loc_0019B390:\n ++ground_draws; ctx.esp+=4; return;\n'+body[end:]
seam='\t// 0019B695 '
assert body.count(seam)==1
body=body.replace(seam,'\tif (hooks) { X86_SAVE_FLAGS(); bool skip=MinorityShoulderHideFootMarker(ctx,base); cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf; if(skip) goto loc_0019B69D; }\n'+seam)
decls='\n'.join('X86_FUNC(sub_'+a+');' for a in sorted(set(re.findall(r'\bsub_([0-9A-F]{8})\b',body))))
Path('analysis/target_marker_native_fixture.inc').write_text('// Private original code; do not distribute.\n'+decls+'\n'+body)
print('PASS original ground-reticle branch, unarmed gate and unchanged epilogue; geometry emission is controlled')
