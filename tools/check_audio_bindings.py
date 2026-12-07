"""Guard title-proven audio API entries and their original shared implementation."""
from check_initializer_seeds import read,cfg
import struct

def call_target(at):
    b=read(at,5)
    assert b[0]==0xe8
    return at+5+struct.unpack('<i',b[1:])[0]

assert cfg['symbols']['IDirectSoundBuffer_SetMixBins']==0x24d192
assert cfg['symbols']['CDirectSoundStream_FlushEx']==0x24cf68
# The public buffer wrapper and stream wrapper converge on the same bins routine.
assert call_target(0x24d1a6)==0x24d045
assert call_target(0x24d076)==call_target(0x24d11a)==0x24c909
assert read(0x24d192,8)==bytes.fromhex('8b442404ff742408')
assert read(0x24d1ab,3)==bytes.fromhex('c20800')
# Four-argument stream forwarding wrapper keeps the 64-bit timestamp's two slots.
assert read(0x24d251,16)==bytes.fromhex('ff742410ff742410ff742410ff742410')
assert call_target(0x24d261)==0x24cf68
assert read(0x24cf93,10)==bytes.fromhex('837d14008b45088b4824')
assert read(0x24cfcb,3)==bytes.fromhex('c21000')
print('PASS: original audio entries, shared bins implementation, timestamp slots and stdcall cleanup')
