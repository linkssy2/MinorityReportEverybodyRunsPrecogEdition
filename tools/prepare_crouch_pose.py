"""Private armed crouch upper poses; original lower gait, root, clock and events."""
import hashlib,json,math,struct
import prepare_unarmed_locomotion as source
from jog_animation import conjugate,qmul,unit,dot,mul

root=source.root;g=source.gait;assets=source.assets
u,f,put,bones=source.u,source.f,source.put,source.bones
names=['JB_ARMED_CRH_CREEP_'+direction+'_'+weapon for weapon in ('PCRIFLE','SHOTGUN')
       for direction in ('F','L','R','B','FL','FR','BL','BR')]
changed=['SPINE','SPINE1','SPINE2','NECK','HEAD']+source.arm_names
variants=[];sampled_poses=[];reports=[];interval_counts=[]
for name in names:
    original=assets[name+'.anml'];variant=bytearray(original);meta=bones(original)
    donor='JB_ARMED_CRH_IDLE_'+name.rsplit('_',1)[1]
    assert len(name)<40 and len(original)<=16384 and len(meta)==57
    duration=f(original,16);intervals=min(64,math.floor(duration/.025))
    assert intervals>=16 and duration/intervals>.017
    poses=[]
    for frame in range(intervals+1):
        phase=frame/intervals;out=g.pose(name,phase);idle=g.pose(donor,phase)
        authored_world=g.world(out);idle_world=g.world(idle)
        for bone in changed:
            i=g.index[bone];out[i]=(idle[i][0],out[i][1])
        # Preserve the moving pelvis and all legs. Counter only its animated
        # orientation at SPINE, so the complete upper chain keeps the same
        # aiming stance as this weapon's original crouch idle.
        i=g.index['SPINE'];out[i]=(qmul(conjugate(authored_world[g.index['PELVIS']][0]),idle_world[i][0]),out[i][1])
        poses.append(out)
    for bone in changed:
        at=meta[bone];old=u(original,at+40);assert old and not u(original,old+16)
        track=len(variant);variant.extend(original[old:old+20]);put(variant,at+40,track)
        flags=u(original,old+4);put(variant,track+4,flags&~128)
        for offset in (8,12,16):put(variant,track+offset,0)
        if position:=u(original,old+8):
            if flags&128:
                put(variant,track+8,len(variant));variant.extend(struct.pack('<2If',1,0,0.)+original[position:position+12])
            else:put(variant,track+8,position)
        put(variant,track+12,len(variant));variant.extend(struct.pack('<2I',intervals+1,0));previous=None
        for frame,pose in enumerate(poses):
            q=conjugate(unit(pose[g.index[bone]][0]))
            if previous is not None and dot(previous,q)<0:q=mul(q,-1)
            previous=q;packed=[max(-32767,min(32767,round(v*32767))) for v in q]
            variant.extend(struct.pack('<f4h',duration*frame/intervals,*packed))
    expected=bytearray(original)
    for bone in changed:put(expected,meta[bone]+40,u(variant,meta[bone]+40))
    assert variant[:len(original)]==expected and variant[:48]==original[:48]
    source.validate(variant)
    variants.append(bytes(variant));sampled_poses.append(poses);interval_counts.append(intervals)
    reports.append(dict(name=name,donor=donor,original_size=len(original),private_size=len(variant),duration=duration,
        intervals=intervals,changed_rotations=changed,original_sha256=hashlib.sha256(original).hexdigest(),
        private_sha256=hashlib.sha256(variant).hexdigest()))
families=[]
for path in sorted((root/'assets/hero').glob('*.gz')):
    if path.name in ('eyepatch.gz','hero_cs.gz','jack_cs.gz','moseley.gz','nara.gz','nikki.gz'):continue
    entries=source.package(path.read_bytes())
    assert all(entries[name+'.anml']==assets[name+'.anml'] for name in names+['JB_ARMED_CRH_IDLE_PCRIFLE','JB_ARMED_CRH_IDLE_SHOTGUN'])
    families.append(path.name)
assert len(families)==11
out=['// PRIVATE crouch aiming poses derived from local original assets.\n#pragma once\n#include <cstdint>\nnamespace crouch_pose_data {\n']
for i,name in enumerate(names):
    for label,data in [('clip',variants[i]),('original',assets[name+'.anml'])]:
        out.append(f'inline constexpr uint8_t {label}_{i}[]={{\n')
        out.extend(','.join(str(v) for v in data[k:k+32])+',\n' for k in range(0,len(data),32));out.append('};\n')
out.append('struct Clip {const char* name;const uint8_t* data;uint32_t size,bones;float duration;const uint8_t* original;uint32_t original_size;};\ninline constexpr Clip clips[]={\n')
for i,name in enumerate(names):
    out.append('{'+json.dumps(name)+f',clip_{i},sizeof(clip_{i}),57,{f(assets[name+".anml"],16):.17e}f,original_{i},sizeof(original_{i})'+'},\n')
out.append('};\n}\n')
destination=root/'generated/private/crouch_pose_data.h';text=''.join(out)
if not destination.exists() or destination.read_text()!=text:destination.write_text(text)
(root/'analysis/gun-controls-replay-20261119/crouch-pose-derived.json').write_text(json.dumps(dict(families=families,variants=reports),indent=2)+'\n')
print('PASS16 private crouch upper poses; original root/pelvis/legs/translations/events/durations; max original',max(r['original_size'] for r in reports),'bytes; max name',max(map(len,names)))

