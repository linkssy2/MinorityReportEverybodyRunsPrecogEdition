"""Pin the original ReadFileEx/APC/alertable-wait contract used during boot."""
from check_initializer_seeds import read
import struct
assert read(0x28559c,4)==struct.pack('<I',0x800000e8)
assert read(0x285584,4)==struct.pack('<I',0x800000db)
assert read(0x285660,4)==struct.pack('<I',0x80000063)
assert read(0x1d8b43,10)==bytes.fromhex('6830871d006870042f00')
assert read(0x1dad11,6)==bytes.fromhex('ff359c552800')
assert read(0x1dad1c,6)==bytes.fromhex('ff1584552800')
assert read(0x1d8730,13)==bytes.fromhex('8b4c240433c03bc8a258042f00')
assert read(0x1d8745,12)==bytes.fromhex('8b4c240803d189155c042f00')
assert read(0x1d8751,3)==bytes.fromhex('c20c00')
assert read(0x1d8b73,7)==bytes.fromhex('c60558042f0001')
assert read(0x1df28c,6)==bytes.fromhex('ff1560562800')
print('PASS: ReadFileEx uses ordinal232 APC, error/byte-count stdcall completion and alertable wait')

