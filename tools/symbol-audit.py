from pathlib import Path
import struct,tomllib,json,collections
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
root=Path(__file__).resolve().parents[1]
d=(root/'assets/default.xbe').read_bytes(); base=struct.unpack_from('<I',d,0x104)[0]
n,p=struct.unpack_from('<II',d,0x11c)
sections=[]
for k in range(n):
 o=p-base+k*56; flags,va,vs,raw,rs,name=struct.unpack_from('<6I',d,o)
 name=d[name-base:d.index(b'\0',name-base)].decode()
 sections.append((name,va,vs,raw,rs,flags))
md=Cs(CS_ARCH_X86,CS_MODE_32);md.skipdata=True
cfg=tomllib.loads((root/'config/game.toml').read_text(encoding='utf-8-sig'))
sigs=tomllib.loads((root/'sdk/xdk/4831/signatures.toml').read_text())
known={v:k for k,v in cfg['symbols'].items() if v}
calls=collections.defaultdict(list)
for name,va,vs,raw,rs,flags in sections:
 if name!='.text':continue
 for a,size,mn,op in md.disasm_lite(d[raw:raw+rs],va):
  if mn=='call' and op.startswith('0x'):
   target=int(op,16)
   sec=next((s[0] for s in sections if s[1]<=target<s[1]+s[2]),'none')
   if sec in ('D3D','DSOUND','XMV','XGRPH') and target not in known:
    calls[(sec,target)].append(a)
out=[]
for (sec,target),sites in sorted(calls.items(),key=lambda x:(x[0][0],-len(x[1]))):
 s=next(s for s in sections if s[1]<=target<s[1]+s[2]);off=s[3]+target-s[1]
 ins=[]
 for a,size,mn,op in md.disasm_lite(d[off:off+110],target):
  ins.append(f'{a:08X}: {mn} {op}')
  if mn=='ret':break
 out.append({'section':sec,'target':f'{target:08X}','callers':[f'{a:08X}' for a in sites],'code':ins})
missing={k:('no signature supplied' if not sigs['symbols'].get(k) else 'signature not matched') for k,v in cfg['symbols'].items() if not v}
report={'missing':missing,'unhooked_direct_library_calls':out}
(root/'analysis/symbol-audit.json').write_text(json.dumps(report,indent=2))
print('Missing symbols:',dict(collections.Counter(missing.values())))
for r in out:print(r['section'],r['target'],len(r['callers']),r['code'][:3])
