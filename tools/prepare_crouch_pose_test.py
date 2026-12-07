"""Original packed quaternion/matrix sampler for the private crouch pose."""
import re,struct
import prepare_crouch_pose as crouch
data=crouch.source;root=data.root
addresses=(0x132190,0x132320,0x1338d0,0x12f230,0x1d4f80,0xb01f0,0x4f450,0x1d5780,0x10f7e0)
source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts=[]
for a in addresses:
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t[^\n]*MinorityShoulder(?:CombatInterpolate|DirectionalClock)[^\n]*\n','',body)
    assert 'Minority' not in body;parts.append(body)
code='\n'.join(parts);calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
out='// PRIVATE original native code and derived asset fixture.\n'
out+=''.join(f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(addresses)))+code+'\n'
for a in sorted(calls-set(addresses)-{0x1f346c}):out+=f'X86_FUNC(sub_{a:08X}) {{CHECK(false);}}\n'
def floats(v):return ','.join(f'{x:.17e}f' for x in v)
out+='constexpr int parents[]={'+','.join(str(n['parent']) for n in data.gait.rig)+'};\n'
out+='constexpr float rest[][16]={\n'+''.join('{'+floats(n['matrix'])+'},\n' for n in data.gait.rig)+'};\n'
names=crouch.names+crouch.names+['JB_ARMED_CRH_IDLE_PCRIFLE','JB_ARMED_CRH_IDLE_SHOTGUN'];tracks=[]
for index,name in enumerate(names):
    body=crouch.variants[index] if index<16 else data.assets[name+'.anml'];mapping=data.bones(body)
    tracks.append([data.u(body,mapping[n['tail'][0]]+40) if n['tail'][0] in mapping else 0 for n in data.gait.rig])
    out+=f'constexpr uint8_t bytes_{index}[]={{'+','.join(str(v) for v in body)+'};\n'
out+='struct Clip {const uint8_t* data;uint32_t size;uint32_t tracks[59];};\nconstexpr Clip clips[]={\n'
for i,track in enumerate(tracks):out+=f'{{bytes_{i},sizeof(bytes_{i}),{{'+','.join(map(str,track))+'}},\n'
out+='};\n'
for side in ('L','R'):out+=f'constexpr unsigned {side.lower()}_leg[]={{'+','.join(str(data.gait.index[side+'_'+p]) for p in ('THIGH','CALF','FOOT','TOE0'))+'};\n'
out+='constexpr unsigned pelvis='+str(data.gait.index['PELVIS'])+',spine2='+str(data.gait.index['SPINE2'])+';\n'
out+='constexpr unsigned hands[]={'+','.join(str(data.gait.index[s+'_HAND']) for s in ('L','R'))+'};\n'
out+='constexpr unsigned arms[][4]={'+','.join('{'+','.join(str(data.gait.index[s+'_'+p]) for p in ('CLAVICLE','UPPERARM','FOREARM','HAND'))+'}' for s in ('L','R'))+'};\n'
out+='constexpr unsigned key_count=1;\n'
(root/'analysis/crouch_pose_native_fixture.inc').write_text(out)
print('PASS9 original sampler/clock/math functions;16 private16retail2idle clips; native FK geometry fixture')
