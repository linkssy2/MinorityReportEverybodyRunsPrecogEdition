"""Pin the original flare-only draw entry and stack-compatible return."""
import struct, tomllib
from check_initializer_seeds import read, root
assert read(0x18e4d0, 12) == bytes.fromhex('83ec78538bd9d98378010000')
assert read(0x18e7bb, 10) == bytes.fromhex('5f5e5d5b83c478c20c00')
assert struct.unpack('<I', read(0x28e080 + 13*4, 4))[0] == 0x18e4d0
assert read(0x18e8b5, 6) == bytes.fromhex('c70780e02800')
assert read(0x2b7110, 8) == b'nflares\0'
assert read(0x18ea4b, 6) == bytes.fromhex('8db780010000')
assert read(0x18e7a3, 6) == bytes.fromhex('8b8380010000')
assert read(0x18e79e, 5) == bytes.fromhex('e8adf9ffff')
cfg=tomllib.loads((root/'config/game.toml').read_text())
hooks=[h for h in cfg['hook'] if h['call']=='MinorityHideLensFlare']
assert hooks == [dict(at=0x18e4d0,call='MinorityHideLensFlare',on_true=0x18e7c2),
                 dict(at=0x19ff20,call='MinorityHideLensFlare',on_true=0x1a0031)]
assert read(0x19f596,2) == bytes.fromhex('6a10') # LIGHT_GLOW type16 factory
assert read(0x19f59c,5) == bytes.fromhex('e8bffeffff') # constructor19F460
assert read(0x19f47d,6) == bytes.fromhex('c70650ef2800')
assert struct.unpack('<I',read(0x28ef50+13*4,4))[0] == 0x19ff20
assert read(0x19ff20,6) == bytes.fromhex('83ec2c568bf1')
assert read(0x1a0031,3) == bytes.fromhex('c20c00')
assert read(0x1a000f,5) == bytes.fromhex('6810ff1900') # queued glow callback
print('PASS: LENSFLARE and LIGHT_GLOW factories/vtables and prologue-free RET12 routes')

