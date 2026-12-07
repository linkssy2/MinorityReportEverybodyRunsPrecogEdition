from pathlib import Path
import struct,hashlib,tomllib
d=Path('assets/default.xbe').read_bytes()
assert hashlib.sha256(d).hexdigest()=='0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
base=struct.unpack_from('<I',d,0x104)[0]
count,table=struct.unpack_from('<II',d,0x11c)
def read(address,length):
    for i in range(count):
        _,va,_,raw,size=struct.unpack_from('<5I',d,table-base+i*56)
        if va<=address and address+length<=va+size:return d[raw+address-va:raw+address-va+length]
    raise ValueError(hex(address))
assert read(0x1e58ca,6)==bytes.fromhex('8bb0f8010000')
assert read(0x1e58b3,2)==bytes.fromhex('7415') # empty opaque queue lands on AO too
assert read(0x1e7713,3)==bytes.fromhex('83c040') # actual perspective output is render+40
assert read(0x1e7510,6)==bytes.fromhex('8a8350020000') # orthographic selector
c=tomllib.loads(Path('config/game.toml').read_text(encoding='utf-8-sig'))
assert [h for h in c['hook'] if h['at']==0x1e58ca]==[dict(at=0x1e58ca,call='MinorityAmbientOcclusionWorldPass')]
print('PASS original AO opaque/blended queue seam, perspective storage and orthographic selector')

generated=Path('generated/game/x86_recomp.50.cpp').read_text()
seam=generated[generated.index('loc_001E58CA:'):][:300]
assert seam.index('MinorityAmbientOcclusionWorldPass') < seam.index('// 001E58CA mov esi')
print('PASS empty and nonempty opaque paths join before AO hook')
