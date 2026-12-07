"""Guard the three title-proven XDK 4831 bindings against address/ABI drift."""
from check_initializer_seeds import read,cfg
import struct

def call_target(at):
    b=read(at,5)
    assert b[0]==0xe8
    return at+5+struct.unpack('<i',b[1:])[0]

assert cfg['symbols']['D3DDevice_BeginPush']==0x20b2a0
assert cfg['symbols']['D3DDevice_EndPush']==0x20ad00
assert cfg['symbols']['D3DDevice_LoadVertexShaderProgram']==0x208700
assert call_target(0x1eaab3)==0x20b2a0
assert call_target(0x1ead73)==0x20ad00
assert call_target(0x1e6200)==0x208700
# EndPush reads its sole stack argument, updates CDevice::Push, pops four bytes.
assert read(0x20ad00,15)==bytes.fromhex('8b4424048b0de05a21008901c20400')
# BeginPush returns its buffer with one stack argument; program upload pops two.
assert read(0x20b2eb,3)==bytes.fromhex('c20400')
assert read(0x208700,9)==bytes.fromhex('8b442404530fb75802')
assert read(0x208763,3)==bytes.fromhex('c20800')
# Original font producer begins QUADLIST and emits nonincrementing INLINE_ARRAY.
assert read(0x1eaab8,6)==bytes.fromhex('c700fc170400')
assert read(0x1eaabe,7)==bytes.fromhex('c7400408000000')
assert read(0x1eaadf,6)==bytes.fromhex('81c218180040')
print('PASS: three graphics bindings, original call sites, stack pops and inline packet producer')
