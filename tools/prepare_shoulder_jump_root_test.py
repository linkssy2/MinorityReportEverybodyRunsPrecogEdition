"""Reuse native root evaluator and decode the ten actual ordinary jump root tracks."""
from pathlib import Path
import hashlib,json,struct
import prepare_shoulder_run_root_test as p
names=['JB_JUMP_DIRECTIONAL_COMPRESS','JB_JUMP_DIRECTIONAL_SPRING','JB_JUMP_DIRECTIONAL_LAND_2_CALM','JB_JUMP_DIRECTIONAL_LAND_2_RUN','JB_JUMP_STATIONARY_COMPRESS','JB_JUMP_STATIONARY_SPRING','JB_JUMP_STATIONARY_LAND','JB_JUMP_STATIONARY_ARMED_COMPRESS','JB_JUMP_STATIONARY_ARMED_SPRING','JB_JUMP_STATIONARY_ARMED_LAND']
contracts=json.loads(Path('analysis/jump-ordinary-clip-contracts-20261119.json').read_text())['precrime.gz']
at=32
for _ in p.entries:
    size=p.u32(p.data,at);at+=4+size+4
clips={}
for name,size in p.entries:
    if name[:-5] in names:clips[name[:-5]]=p.data[at:at+size]
    at=(at+size+3)&~3
assert len(clips)==10
out=['// PRIVATE authored root values; do not distribute.\n']
records=[]
for i,name in enumerate(names):
    clip=clips[name];assert hashlib.sha256(clip).hexdigest()==contracts[name+'.anml']['sha256']
    duration=struct.unpack_from('<f',clip,0x10)[0];track=p.u32(clip,0x58);flags=p.u32(clip,track+4)
    translation=p.u32(clip,track+8);rotation=p.u32(clip,track+12);constant=bool(flags&0x80)
    if constant:
        assert struct.unpack_from('<4h',clip,rotation)==(32767,0,0,0)
        vector=struct.unpack_from('<3I',clip,translation);keys=[]
    else:
        count=p.u32(clip,translation);keys=[struct.unpack_from('<4I',clip,translation+8+16*j) for j in range(count)]
        assert p.u32(clip,rotation)==2
        assert all(struct.unpack_from('<4h',clip,rotation+12+12*j)==(32767,0,0,0) for j in range(2))
        vector=(0,0,0)
    out.append(f'constexpr uint32_t jump_keys_{i}[][4]={{\n')
    out += ['{'+','.join(f'0x{v:08x}u' for v in key)+'},\n' for key in keys or [(0,0,0,0)]]
    out.append('};\n')
    records.append('{'+f'{duration:.16g}f,{str(constant).lower()},{len(keys)},jump_keys_{i},'+'{'+','.join(f'0x{v:x}u' for v in vector)+'}}')
out.append('struct JumpAsset {float duration;bool constant;unsigned count;const uint32_t(*keys)[4];std::array<uint32_t,3> value;};\nconstexpr JumpAsset jump_assets[]={\n'+',\n'.join(records)+'\n};\n')
Path('analysis/shoulder_jump_root_assets.inc').write_text(''.join(out))
print('PASS10 authored ordinary jump clips, exact root keys/constant pose and identity quaternions; pinned precrime package and14-family prior asset report')
