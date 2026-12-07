"""Guard the original frame clock, dt path and diagnostic hook locations."""
import struct
from check_initializer_seeds import read, cfg

def call_target(at):
    b = read(at, 5)
    assert b[0] == 0xe8
    return at + 5 + struct.unpack('<i', b[1:])[0]

hooks = {h['at']: h['call'] for h in cfg['hook']}
assert hooks[0x38e6a] == 'MinorityTimingRaw'
assert hooks[0x1d6380] == 'MinorityTimingAccepted'
assert hooks[0x23810] == 'MinorityTimingWorld'
assert read(0x38e61, 11) == bytes.fromhex('e87ad41900d95c2414b320')
assert read(0x1d6380, 44) == bytes.fromhex(
    '8b157c032f00d94424048b442404d80d146328004289157c032f00'
    'a378032f00e8b3c70100010560032f00c3')
assert read(0x23810, 7) == bytes.fromhex('83ec1053555657')
assert read(0x3b063, 13) == bytes.fromhex('8b4424148b494050e8a087feff')
assert read(0x2387d, 16) == bytes.fromhex('8b4c2424518b0d08242e00e8b3251100')
assert call_target(0x38f9c) == 0x3aee0
assert call_target(0x3b06b) == 0x23810
assert call_target(0x23888) == 0x135e40
assert call_target(0x135ea0) == 0x135d40
# QPC is RDTSC; QPF and the host RDTSC use the Xbox CPU's 733333333 Hz.
assert read(0x1df197, 17) == bytes.fromhex('8b4c24040f31890189510433c040c20400')
assert struct.unpack('<I', read(0x1df1b2, 4))[0] == 733333333
# FRAME_LOCK defaults to zero; if positive the main frame uses 1 / FRAME_LOCK.
key = struct.unpack('<I', read(0x2ab450 + 12 * 4, 4))[0]
assert read(key, 11) == b'FRAME_LOCK\0'
assert read(0x2ab4b0 + 12 * 4, 4) == bytes(4)
assert read(0x38e81, 6) == bytes.fromhex('8b8228010000')
assert read(0x38e8f, 10) == bytes.fromhex('db442418d83d545a2800')
assert struct.unpack('<f', read(0x285be4, 4))[0] == struct.unpack('<f', bytes.fromhex('cdcccc3d'))[0]
assert read(0x38ef9, 8) == bytes.fromhex('c7442414cdcccc3d')
# Original renderer asks for 30 Hz, represented as two 60 Hz vblank ticks.
assert read(0x1d9478, 5) == bytes.fromhex('680000f041')
assert call_target(0x1d947d) == 0x1e55f0
assert struct.unpack('<f', read(0x286320, 4))[0] == 60.0
assert read(0x1e560d, 5) == bytes.fromhex('a3d06f2f00')
assert read(0x1e55b3, 20) == bytes.fromhex('39157c702f0074f88b357c702f002bf13bf072ec')
assert call_target(0x1e55d4) == cfg['symbols']['D3DDevice_Swap']
# The production hook runs before TEST EAX,EAX. Zero branches to PUSH 0 / Swap,
# bypassing only the vblank spin; original counter increment and swap flag remain.
assert next(h for h in cfg['hook'] if h['at'] == 0x1e559c) == {
    'at': 0x1e559c, 'call': 'MinorityPacingDivisor'}
assert read(0x1e5596, 16) == bytes.fromhex('a1d06f2f004285c0891574702f00742c')
assert read(0x1e55d2, 2) == bytes.fromhex('6a00')
assert read(0x1e55d9, 8) == bytes.fromhex('c605b4982d0001c3')
print('PASS: original clock, frame dt, lipsync dt caller chain and 30 Hz renderer wait')

# Restore the caller argument after the world epilogue, before its sole RET4.
assert hooks[0x244c4] == 'MinorityWeaponWheelTimeEnd'
assert read(0x244c4,3) == bytes.fromhex('c20400')
import re
from pathlib import Path
source=next(p.read_text() for p in Path('generated/game').glob('*.cpp') if 'X86_FUNC(__imp__sub_00023810)' in p.read_text())
start=source.index('X86_FUNC(__imp__sub_00023810)');end=source.find('X86_WEAK_FUNC(sub_00023810',start+1);frame=source[start:end if end!=-1 else None]
assert re.findall(r'// ([0-9A-F]{8}) ret',frame)==['000244C4']
print('PASS sole world return244C4 and wheel argument restoration seam')
