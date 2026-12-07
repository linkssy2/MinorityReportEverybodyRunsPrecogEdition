"""Private Nicki pivot clips and exact retail rig data; original assets stay intact."""
from pathlib import Path
import hashlib, json, struct
import prepare_unarmed_locomotion as source
from jog_animation import Ebf, Gait, matrix_quat, conjugate, unit, dot, mul
from turn_animation import Turn

root=source.root
packed=(root/'assets/hero/nikki.gz').read_bytes()
assert hashlib.sha256(packed).hexdigest()=='3e5d3123a665f7d3a7375341af39f740d3d4c4602b454a73b8e1fdc0ddb40b35'
assets=source.package(packed)
g=Gait.__new__(Gait)
g.assets=assets;g.bones=source.bones;g.rig=Ebf(assets['hero_nikki.ebf']).parse()
g.index={n['tail'][0]:i for i,n in enumerate(g.rig)}
g.parents=[n['parent'] for n in g.rig]
g.rest=[(matrix_quat(n['matrix']),tuple(n['matrix'][12:15])) for n in g.rig]
g.cache={};g.bone_maps={n:source.bones(d) for n,d in assets.items() if n.endswith('.anml')}
assert len(g.rig)==65
assert [g.rig[i]['tail'][0] for i in (8,9,10,11,54,55)]==['PONYTAIL1','PONYTAIL11','PONYTAIL12','PONYTAIL13','breast_right','breast_left']
author=Turn(g);variants=[];reports=[]
names=['niki_calm_idle','niki_alert_h2h_idle','niki_alert_h2h_idle_behavior1','niki_alert_h2h_idle_behavior2']
for name in names:
    original=assets[name+'.anml'];meta=source.bones(original);duration=source.f(original,16)
    assert len(meta)==64 and len(original)<=32768
    cycles=max(1,round(duration/.8));intervals=cycles*(min(48,int(duration/cycles/.0171),254//cycles)&~1)
    assert 0<intervals<255 and duration/intervals>.0171
    for direction in (-1,1):
        variant=bytearray(original);poses=[];metrics=[]
        for frame in range(intervals+1):
            pose,metric=author.derive(name,frame/intervals,direction,cycles)
            poses.append(pose);metrics.extend(metric)
        for bone in author.names:
            at=meta[bone];old=source.u(original,at+40)
            assert old and not source.u(original,old+16)
            track=len(variant);variant.extend(original[old:old+20]);source.put(variant,at+40,track)
            source.put(variant,track+4,source.u(original,old+4)&~128)
            if source.u(original,old+8) and source.u(original,old+4)&128:
                position=struct.unpack_from('<3f',original,source.u(original,old+8))
                source.put(variant,track+8,len(variant))
                variant.extend(struct.pack('<2I4f4f',2,0,0,*position,duration,*position))
            source.put(variant,track+12,len(variant));variant.extend(struct.pack('<2I',intervals+1,0));previous=None
            for frame,pose in enumerate(poses):
                q=conjugate(unit(pose[g.index[bone]][0]))
                if previous is not None and dot(previous,q)<0:q=mul(q,-1)
                previous=q
                variant.extend(struct.pack('<f4h',duration*frame/intervals,*[max(-32767,min(32767,round(v*32767))) for v in q]))
        expected=bytearray(original)
        for bone in author.names:source.put(expected,meta[bone]+40,source.u(variant,meta[bone]+40))
        for at in meta.values():
            for offset in (44,48):source.put(variant,at+offset,0);source.put(expected,at+offset,0)
        assert variant[:len(original)]==expected
        source.validate(variant)
        assert max(m['error'] for m in metrics)<.00001 and max(m['reach'] for m in metrics)<1.001
        variants.append(bytes(variant))
        reports.append(dict(name=name,direction=direction,duration=duration,cycles=cycles,
                            max_reach=max(m['reach'] for m in metrics),max_error=max(m['error'] for m in metrics),
                            original_sha256=hashlib.sha256(original).hexdigest()))
out=['// PRIVATE original-derived Nicki data. Do not distribute.\n#pragma once\n#include <cstdint>\nnamespace nicki_pose_data {\n']
for i,data in enumerate(variants):out.append(f'inline constexpr uint8_t clip_{i}[]={{'+','.join(map(str,data))+'};\n')
for i,name in enumerate(names):out.append(f'inline constexpr uint8_t original_{i}[]={{'+','.join(map(str,assets[name+'.anml']))+'};\n')
out.append('struct Clip {const char* name;const uint8_t* data;uint32_t size,bones;float duration;const uint8_t* original;uint32_t original_size;int direction;};\ninline constexpr Clip clips[]={\n')
for i,r in enumerate(reports):
    out.append('{'+json.dumps(r['name'].upper())+f',clip_{i},sizeof(clip_{i}),64,{r["duration"]:.17e}f,original_{i//2},sizeof(original_{i//2}),{r["direction"]}'+'},\n')
out.append('};\n}\n')
destination=root/'generated/private/nicki_pose_data.h';text=''.join(out)
if not destination.exists() or destination.read_text()!=text:destination.write_text(text)
(root/'analysis/nicki-pose-derived.json').write_text(json.dumps(dict(archive_sha256=hashlib.sha256(packed).hexdigest(),reports=reports),indent=2)+'\n')
print('PASS eight Nicki pivot clips; only six leg rotations changed; original upper poses, lengths and clocks retained; pivot events removed')
rig_text='// PRIVATE retail Nicki skeleton. Do not distribute.\n#pragma once\nnamespace nicki_rig {\n'
rig_text+='inline constexpr int parents[]={'+','.join(str(n['parent']) for n in g.rig)+'};\n'
rig_text+='inline constexpr float rest[][16]={'+','.join('{'+','.join(f'{v:.17e}f' for v in n['matrix'])+'}' for n in g.rig)+'};\n}\n'
rig_path=root/'generated/private/nicki_rig_data.h'
if not rig_path.exists() or rig_path.read_text()!=rig_text:rig_path.write_text(rig_text)
