"""Native packed reload sampler/FK fixture; lower body is a fixed authored stance."""
import re,struct,json,hashlib
import prepare_reload_pose as reload
data=reload.source;root=data.root
addresses=(0x132190,0x132320,0x1338d0,0x12f230,0x1d4f80,0xb01f0,0x4f450,0x1d5780,0x10f7e0)
source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts=[]
for a in addresses:
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t[^\n]*MinorityShoulder(?:CombatInterpolate|DirectionalClock)[^\n]*\n','',body)
    assert 'Minority' not in body;parts.append(body)
code='\n'.join(parts);calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
out='// PRIVATE original native code/derived asset fixture.\n'
out+=''.join(f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(addresses)))+code+'\n'
for a in sorted(calls-set(addresses)-{0x1f346c}):out+=f'X86_FUNC(sub_{a:08X}) {{CHECK(false);}}\n'
def floats(v):return ','.join(f'{x:.17e}f' for x in v)
out+='constexpr int parents[]={'+','.join(str(n['parent']) for n in data.gait.rig)+'};\n'
out+='constexpr float rest[][16]={\n'+''.join('{'+floats(n['matrix'])+'},\n' for n in data.gait.rig)+'};\n'
clips=[];tracks=[]
for index in range(10):
    name=reload.names[index%5];partial=reload.variants[index] if index<5 else data.assets[name+'.anml']
    body=bytearray(partial);mapping=data.bones(partial);baseline=data.gait.pose(reload.author.lower(name),0);track=[]
    for i,node in enumerate(data.gait.rig):
        bone=node['tail'][0]
        if bone in mapping:track.append(data.u(partial,mapping[bone]+40));continue
        at=len(body);track.append(at);body.extend(struct.pack('<5I',0,128,at+20,at+32,0))
        q,p=baseline[i];q=data.conjugate(data.unit(q));body.extend(struct.pack('<3f4h',*p,*[round(v*32767) for v in q]))
    clips.append(bytes(body));tracks.append(track)
    out+=f'constexpr uint8_t bytes_{index}[]={{'+','.join(str(v) for v in body)+'};\n'
out+='struct Clip {const uint8_t* data;uint32_t size;uint32_t tracks[59];};\nconstexpr Clip clips[]={\n'
for i,track in enumerate(tracks):out+=f'{{bytes_{i},sizeof(bytes_{i}),{{'+','.join(map(str,track))+'}},\n'
out+='};\n'
for side in ('L','R'):out+=f'constexpr unsigned {side.lower()}_leg[]={{'+','.join(str(data.gait.index[side+'_'+p]) for p in ('THIGH','CALF','FOOT','TOE0'))+'};\n'
out+='constexpr unsigned spine2='+str(data.gait.index['SPINE2'])+';\n'
out+='constexpr unsigned hands[]={'+','.join(str(data.gait.index[s+'_HAND']) for s in ('L','R'))+'};\n'
out+='constexpr unsigned arms[][4]={'+','.join('{'+','.join(str(data.gait.index[s+'_'+p]) for p in ('CLAVICLE','UPPERARM','FOREARM','HAND'))+'}' for s in ('L','R'))+'};\n'
out+=f'constexpr unsigned key_count={reload.intervals+1};\n'
(root/'analysis/reload_pose_native_fixture.inc').write_text(out)
oracle=bytearray()
for poses in reload.poses_all[:5]:
    for local in poses:
        for _,p in data.gait.world(local):oracle.extend(struct.pack('<3f',*p))
(root/'analysis/ammo-holster-20261119/reload-ideal-key-positions.bin').write_bytes(oracle)
print('PASS9 original sampler/clock/math functions;5 private/5 retail partial clips; fixed authored lower stances; native FK geometry fixture')
