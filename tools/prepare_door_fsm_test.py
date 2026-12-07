"""Private original door/trigger/team FSM witness; no production hook injection."""
from pathlib import Path
import hashlib,json,re,struct
from check_initializer_seeds import read

parts=[0x60060,0x60670,0x61980,0x619d0,0x61a30,0x61a80,0x621e0,0x62350,0x62380,0x62410,0x647b0,0x64eb0,0x65ff0,0x663b0]
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
out=[];ranges={}
for a in parts:
 m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S);assert m,hex(a)
 body=m[0].replace('__imp__sub_','sub_')
 body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t[^\n]*Minority\w+[^\n]*\n','',body)
 assert 'Minority' not in body
 addresses=[int(x,16)for x in re.findall(r'// ([0-9A-F]{8}) ',body)]
 size=max(addresses)-a+4
 ranges[hex(a)]={'length':size,'sha256':hashlib.sha256(read(a,size)).hexdigest()}
 out.append(body)
calls=sorted(set(int(x,16) for x in re.findall(r'\bsub_([0-9A-F]{8})\b','\n'.join(out))))
defined=set(parts);controlled={0x31070,0x35e00,0x61c00,0x650a0,0xd9e20,0x933e0}
header=['// PRIVATE original bodies; do not distribute.']+[f'X86_FUNC(sub_{a:08X});' for a in calls]
header+=out
factory=re.search(r'X86_FUNC\(__imp__sub_0006D900\) \{.*?\n\}',source,re.S)[0]
copy=factory[factory.index('\t// 0006DA44 '):factory.index('\t// 0006DA50 ')]
copy=re.sub(r'\nloc_0006DA50:\s*$','\n',copy)
header.append('X86_FUNC(native_actor_psr_copy){\n'+copy+'\n}')
for a in calls:
 if a not in defined|controlled:header.append(f'X86_FUNC(sub_{a:08X}){{ std::fprintf(stderr,"unexpected native boundary {a:08X}\\n");CHECK(false); }}')
Path('analysis/door_fsm_native_fixture.inc').write_text('\n'.join(header)+'\n')

mrt=Path('assets/levels/L01_CS1/L01_A/L01_A.MRT').read_bytes()
entities=json.loads(Path('analysis/l01-mrtl-entities.json').read_text())
blocks={};dimensions={}
for index in [0,8,15,16,41,42,43,94]:
 a=int(entities[index]['offset'],16);end=int(entities[index+1]['offset'],16)
 p=mrt.index(b'PSR_',a,end);size,events,actions=struct.unpack_from('<3I',mrt,p+4)
 assert size==events*12+actions*8
 blocks[index]=mrt[p+16:p+16+size];dimensions[index]=(events,actions)
seed=['void NativeData(){']
for a,size in [(0x62320,0x30),(0x287d2c,24),(0x287d90,24),(0x287a18,24)]:
 data=read(a,size);seed.append('{ const uint8_t d[]={'+','.join(str(x)for x in data)+'};std::memcpy(guest.data()+'+hex(a)+',d,sizeof(d));}')
seed.append('}')
for index,data in blocks.items():
 seed.append(f'const uint8_t psr_{index}[]={{'+','.join(str(x)for x in data)+'};')
 seed.append(f'constexpr unsigned events_{index}={dimensions[index][0]},actions_{index}={dimensions[index][1]};')
Path('analysis/door_fsm_data_fixture.inc').write_text('\n'.join(seed)+'\n')
Path('analysis/door-fsm-witness.json').write_text(json.dumps({'original_xbe_sha256':'0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8','functions':ranges,'original_mrt_sha256':hashlib.sha256(mrt).hexdigest(),'original_psr_indices':list(blocks),'boundaries':['Actual original event lookup/graph dispatch, request/notification FSM, trigger occupancy edge and team completion run','Occupancy query result is controlled; no corpse eligibility or regional admission claim','Original script coroutine start is recorded; duration/translation completion is driven explicitly, not a physical geometry simulation','Handle resolution returns the seeded original graph objects; audio action targets absent','Team AI update is controlled; zero-member and armed-byte completion executes natively']},indent=2)+'\n')
print('PASS prepared original door/trigger/team FSM and original later-hallway PSRs')
