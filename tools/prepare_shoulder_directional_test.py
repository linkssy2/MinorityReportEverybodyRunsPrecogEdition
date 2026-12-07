"""Private standing gait clock/linear root contract and native evaluator fixture."""
from pathlib import Path
import hashlib,struct,tomllib,re
import prepare_shoulder_run_root_test as p
assert p.read(0x10f7e0,14)==bytes.fromhex('d94424048b5110d8490c8b442404')
assert p.read(0x10f7fb,3)==bytes.fromhex('894104')
assert p.read(0x130dcc,9)==bytes.fromhex('528d4850e80beafdff')
cfg=tomllib.loads(Path('config/game.toml').read_text(encoding='utf-8-sig'))
assert [h for h in cfg['hook'] if h['at']==0x10f7ea]==[dict(at=0x10f7ea,call='MinorityShoulderDirectionalClock')]
names=['JB_ARMED_QUICK_STRAFE_F_SHOTGUN','JB_ARMED_QUICK_STRAFE_L','JB_ARMED_QUICK_STRAFE_R','JB_ARMED_QUICK_STRAFE_B']
at=32
for _ in p.entries:
    length=p.u32(p.data,at);at+=8+length
clips={}
for name,size in p.entries:
    if name[:-5] in names:clips[name[:-5]]=p.data[at:at+size]
    at=(at+size+3)&~3
out=['// PRIVATE authored gait roots; do not distribute.\n'];records=[]
import prepare_unarmed_locomotion as source
nicki=Path('assets/hero/nikki.gz').read_bytes()
assert hashlib.sha256(nicki).hexdigest()=='3e5d3123a665f7d3a7375341af39f740d3d4c4602b454a73b8e1fdc0ddb40b35'
crouch='JB_CROUCH_CREEP_FORWARD'
clips[crouch]=source.package(nicki)[crouch+'.anml']
assert p.u32(clips[crouch],0x14)==59
names.append(crouch)
for direction in ('forward','left','right','backward'):
    name='sist_h2h_strafe_'+direction
    clips[name]=source.package(nicki)[name+'.anml']
    names.append(name)
for i,name in enumerate(names):
    clip=clips[name];track=p.u32(clip,0x58);channel=p.u32(clip,track+8);rotation=p.u32(clip,track+12)
    assert p.u32(clip,track+4)==1 and p.u32(clip,channel)==2 and p.u32(clip,rotation)==2
    assert all(struct.unpack_from('<4h',clip,rotation+12+j*12)==(32767,0,0,0) for j in range(2))
    duration=struct.unpack_from('<f',clip,0x10)[0];keys=[struct.unpack_from('<4I',clip,channel+8+j*16) for j in range(2)]
    out.append(f'constexpr uint32_t directional_keys_{i}[][4]={{'+','.join('{'+','.join(f'0x{v:08x}u' for v in key)+'}' for key in keys)+'};\n')
    records.append('{"'+name+'",'+f'{duration:.16g}f,directional_keys_{i}'+'}')
out.append('struct DirectionalAsset{const char* name;float duration;const uint32_t(*keys)[4];};\nconstexpr DirectionalAsset directional_assets[]={'+','.join(records)+'};\n')
Path('analysis/shoulder_directional_assets.inc').write_text(''.join(out))
assert p.read(0x12f84d,5)==bytes.fromhex('83c8ff8906')
loader=re.search(r'X86_FUNC\(__imp__sub_0012F7D0\) \{.*?\n\}',p.source,re.S)[0]
loader=loader[loader.index('\t// 0012F837 '):loader.index('\t// 0012F852 ')]
Path('analysis/shoulder_root_id_native_fixture.inc').write_text(
    '// PRIVATE original loader identity conversion; string decoding is a controlled input.\n'
    'X86_FUNC(sub_0002F980) { CHECK(false); }\n'
    'X86_FUNC(NativeLoadedRootId) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n'+loader+'\nX86_SAVE_FLAGS();\n}\n')
print('PASS original10F7EA clock seam/unscaled dt and four authored2-key identity-root standing gaits')
