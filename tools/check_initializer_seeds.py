from pathlib import Path
import hashlib,re,struct,tomllib
root=Path(__file__).resolve().parents[1]
d=(root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(d).hexdigest()=='0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
base=struct.unpack_from('<I',d,0x104)[0]; n,p=struct.unpack_from('<II',d,0x11c)
sections=[struct.unpack_from('<6I',d,p-base+i*56) for i in range(n)]
def read(va,size):
 for _,start,_,offset,length,_ in sections:
  if start<=va and va+size<=start+length:return d[offset+va-start:offset+va-start+size]
 raise ValueError(hex(va))
# Original initializer iterator boundaries, checked against exact MOV immediates.
assert read(0x1e033e,5)==b'\xb8'+struct.pack('<I',0x294ee0)
assert read(0x1e0343,5)==b'\xbf'+struct.pack('<I',0x294eec)
assert read(0x1e0359,2)==b'\xff\xd0'
assert read(0x294ee8,4)==struct.pack('<I',0x1f6302)
assert read(0x1f6302,10)==bytes.fromhex('6800050000e819ccffff')
cfg=tomllib.loads((root/'config/game.toml').read_text(encoding='utf-8-sig'))
assert '0x001F6302' in cfg['functions']
mapped={int(x,16) for x in re.findall(r'\{0x([A-Fa-f0-9]+)u', (root/'generated/game/x86_func_mapping.cpp').read_text())}
seeded={int(x,0) for x in cfg['functions']}
count=0
for lo,hi in [(0x294ee0,0x294eec),(0x294ef0,0x295b48),(0x295b4c,0x295b60)]:
 for a in range(lo,hi,4):
  v=struct.unpack('<I',read(a,4))[0]
  if v not in (0,0xffffffff):
   assert v in mapped|seeded, f'unmapped initializer {v:08X} in {a:08X}'
   count+=1
print(f'PASS: exact XBE/iterator/target bytes, explicit seed and {count} initializers covered')
