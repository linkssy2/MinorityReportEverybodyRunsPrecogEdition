"""Private native packed sampler/FK fixture and independent authored inputs."""
from pathlib import Path
import hashlib,json,re,struct
import prepare_unarmed_locomotion as data

root=data.root
addresses=(0x132190,0x132320,0x1338d0,0x12f230,0x1d4f80,0xb01f0,0x4f450,0x1d5780,0x10f7e0)
source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts=[]
for a in addresses:
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t[^\n]*MinorityShoulder(?:CombatInterpolate|DirectionalClock)[^\n]*\n','',body)
    assert 'Minority' not in body
    parts.append(body)
code='\n'.join(parts)
calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
out='// PRIVATE original executable code and assets.\n'
out+=''.join(f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(addresses)))+code+'\n'
for a in sorted(calls-set(addresses)-{0x1f346c}):
    out+=f'X86_FUNC(sub_{a:08X}) {{std::fprintf(stderr,"unexpected boundary {a:08X}\\n");CHECK(false);}}\n'
def floats(v):return ','.join(f'{x:.17e}f' for x in v)
out+='constexpr int parents[]={'+','.join(str(n['parent']) for n in data.gait.rig)+'};\n'
out+='constexpr float rest[][16]={\n'+''.join('{'+floats(n['matrix'])+'},\n' for n in data.gait.rig)+'};\n'
clips=data.variants+[data.assets[n+'.anml'] for n in data.clip_names]+[data.donor]
for i,d in enumerate(clips):
    out+=f'constexpr uint8_t bytes_{i}[]={{'+','.join(str(v) for v in d)+'};\n'
out+='struct Clip {const uint8_t* data;uint32_t size;uint32_t tracks[59];};\nconstexpr Clip clips[]={\n'
for i,d in enumerate(clips):
    bones=data.bones(d)
    tracks=[data.u(d,bones[n['tail'][0]]+40) if n['tail'][0] in bones else 0 for n in data.gait.rig]
    out+=f'{{bytes_{i},sizeof(bytes_{i}),{{'+','.join(str(v) for v in tracks)+'}},\n'
out+='};\n'
for side in ('L','R'):
    out+=f'constexpr unsigned {side.lower()}_leg[]={{'+','.join(str(data.gait.index[side+'_'+part]) for part in ('THIGH','CALF','FOOT','TOE0'))+'};\n'
out+='constexpr unsigned spine2='+str(data.gait.index['SPINE2'])+';\n'
out+='constexpr unsigned hands[]={'+','.join(str(data.gait.index[s+'_HAND']) for s in ('L','R'))+'};\n'
out+=f'constexpr unsigned key_count={data.key_intervals+1};\n'
(root/'analysis/directional_gait_native_fixture.inc').write_text(out)
# Ideal solver values are an error oracle only. Contact/loop/limb metrics below
# are computed separately from packed data by the native C++ routines.
oracle=bytearray()
for poses in data.sampled_poses:
    for local in poses:
        for _,p in data.gait.world(local):oracle.extend(struct.pack('<3f',*p))
(root/'analysis/directional-gait-ideal-key-positions.bin').write_bytes(oracle)
(root/'analysis/directional-gait-native-witness.json').write_text(json.dumps(dict(
    original_xbe_sha256=hashlib.sha256(data.xbe).hexdigest(),
    functions=[f'{a:08X}' for a in addresses],
    clip_sha256=[hashlib.sha256(d).hexdigest() for d in clips],
    controlled_boundaries=['Channel cache initialized to exact lower key; native interpolation unchanged',
        'EBF rest matrices and exact animation-ID mapping; root evaluated separately from in-place skeleton',
        'Resource allocation, game state, rendering and world collision not simulated'],
    oracle='Ideal authoring key positions used only to bound packing error; contact spans use native packed samples',
),indent=2)+'\n')
print('PASS9 original native sampler/clock/math functions;13 original/derived clips;59-node rig; private key oracle')
