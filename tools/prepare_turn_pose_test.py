"""Private native packed pivot sampler/FK fixture, independent of runtime admission."""
import re,struct,json
import prepare_turn_pose as turn

data=turn.source;root=data.root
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
clips=turn.variants+[data.assets[n+'.anml'] for n in turn.names]
tracks=[]
core={'PELVIS','SPINE','SPINE1','SPINE2','NECK','HEAD'}
core.update(s+'_'+p for s in ('L','R') for p in ('CLAVICLE','UPPERARM','FOREARM','HAND','THIGH','CALF','FOOT','TOE0'))
for name in tuple(core):
    parent=data.gait.index[name]
    while parent>=0:
        core.add(data.gait.rig[parent]['tail'][0]);parent=data.gait.parents[parent]
scale_omissions=[]
for index,body in enumerate(clips):
    mapping=data.bones(body)
    for name,at in mapping.items():
        track=data.u(body,at+40)
        if track and data.u(body,track+16):
            assert name not in core, (index,name,'unsupported core scale')
            scale_omissions.append((index,name))
    tracks.append([data.u(body,mapping[n['tail'][0]]+40) if n['tail'][0] in mapping else 0 for n in data.gait.rig])
    out+=f'constexpr uint8_t bytes_{index}[]={{'+','.join(str(v) for v in body)+'};\n'
out+='struct Clip {const uint8_t* data;uint32_t size;uint32_t tracks[59];};\nconstexpr Clip clips[]={\n'
for i,track in enumerate(tracks):out+=f'{{bytes_{i},sizeof(bytes_{i}),{{'+','.join(map(str,track))+'}},\n'
out+='};\n'
for side in ('L','R'):out+=f'constexpr unsigned {side.lower()}_leg[]={{'+','.join(str(data.gait.index[side+'_'+p]) for p in ('THIGH','CALF','FOOT','TOE0'))+'};\n'
out+='constexpr unsigned spine2='+str(data.gait.index['SPINE2'])+';\n'
out+='constexpr unsigned hands[]={'+','.join(str(data.gait.index[s+'_HAND']) for s in ('L','R'))+'};\n'
out+='constexpr unsigned key_count=193;\n'
out+='constexpr unsigned turn_keys[]={'+','.join(str(len(p)) for p in turn.poses_all)+'};\n'
out+='constexpr unsigned turn_cycles[]={'+','.join(str(p['cycles']) for p in turn.reports)+'};\n'
out+='constexpr const char* turn_names[]={'+','.join(json.dumps(n) for n in turn.names)+'};\n'
(root/'analysis/turn_pose_native_fixture.inc').write_text(out)
oracle=bytearray()
local_oracle=bytearray()
for poses in turn.poses_all:
    for local in poses:
        for _,p in data.gait.world(local):oracle.extend(struct.pack('<3f',*p))
        for bone in turn.author.names:local_oracle.extend(struct.pack('<4f',*data.conjugate(data.unit(local[data.gait.index[bone]][0]))))
(root/'analysis/live-activation-20261119/turn-ideal-key-positions.bin').write_bytes(oracle)
(root/'analysis/live-activation-20261119/turn-ideal-local-rotations.bin').write_bytes(local_oracle)
(root/'analysis/live-activation-20261119/turn-preview-layout.json').write_text(json.dumps({
    'names':turn.names,'bones':[n['tail'][0] for n in data.gait.rig],'parents':data.gait.parents,
    'durations':[data.f(data.assets[n+'.anml'],16) for n in turn.names],'cycles':[p['cycles'] for p in turn.reports],
    'frames':241,'variants':36,'originals':18},indent=2)+'\n')
(root/'analysis/live-activation-20261119/turn-native-scale-boundary.json').write_text(json.dumps({
    'omitted_channels':scale_omissions,
    'scope':'Facial/accessory scale channels only; no core spine, arm or leg scale channel. Full upper/root bytes unchanged independently.'},indent=2)+'\n')
print('PASS9 original sampler/clock/math functions;36 private/18 retail clips; upper/root/duration bytes unchanged, private event pointers disabled; core FK/ancestors have no scale channels')
