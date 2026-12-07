"""Build private pivot-step variants from verified original idle/block resources."""
import hashlib,json,struct,math
import prepare_unarmed_locomotion as source
from jog_animation import conjugate,unit,dot,mul
from turn_animation import Turn

root=source.root;assets=source.assets;u,f,put,bones=source.u,source.f,source.put,source.bones
author=Turn(source.gait)
names=['JB_CALM_IDLE'+str(i) for i in range(1,6)]+['JB_ALERT_IDLE','JB_CROUCH_IDLE']
names+=['JB_ARMED_IDLE_'+v for v in ('PCRIFLE','SHOTGUN','BATON','STUNNER','GRENADE')]
names+=['JB_ARMED_CRH_IDLE_'+v for v in ('PCRIFLE','SHOTGUN','BATON','STUNNER')]
names+=['JB_BLOCK_HIGH_IDLE','JB_BLOCK_CROUCH_IDLE']
variants=[];reports=[];poses_all=[]
for name in names:
    original=assets[name+'.anml'];meta=bones(original);duration=f(original,16)
    assert next(iter(meta))=='' and len(original)<=16384
    cycles=max(1,round(duration/.8))
    # Native132499 selects nearest keys below .017s. Keep this private track
    # above that threshold and within the validated 254-interval limit.
    per_cycle=min(48,int((duration/cycles)/.0171),254//cycles)&~1
    intervals=cycles*per_cycle;assert intervals<255 and duration/intervals>.0171
    for direction in (-1,1):
        variant=bytearray(original);poses=[];metrics=[]
        for i in range(intervals+1):
            p,m=author.derive(name,i/intervals,direction,cycles);poses.append(p);metrics.extend(m)
        for bone in author.names:
            at=meta[bone];old=u(original,at+40);assert old and not u(original,old+16)
            track=len(variant);variant.extend(original[old:old+20]);put(variant,at+40,track)
            put(variant,track+4,u(original,old+4)&~128)
            # Some retail tracks are constants: convert their translation to
            # two identical keys when making the rotation time-varying.
            if u(original,old+8) and u(original,old+4)&128:
                position=struct.unpack_from('<3f',original,u(original,old+8));put(variant,track+8,len(variant))
                variant.extend(struct.pack('<2I4f4f',2,0,0,*position,duration,*position))
            put(variant,track+12,len(variant));variant.extend(struct.pack('<2I',intervals+1,0));previous=None
            for i,p in enumerate(poses):
                q=conjugate(unit(p[source.gait.index[bone]][0]))
                if previous is not None and dot(previous,q)<0:q=mul(q,-1)
                previous=q;values=[max(-32767,min(32767,round(v*32767))) for v in q]
                variant.extend(struct.pack('<f4h',duration*i/intervals,*values))
        # Visual pivot loops cannot replay use-item/fire/reload signals from
        # these source poses. The original resources retain all native events.
        removed=[]
        for bone,at in meta.items():
            for offset in (44,48):
                if u(original,at+offset):
                    removed.append((bone,offset,u(original,at+offset)))
                    put(variant,at+offset,0)
        expected=bytearray(original)
        for bone in author.names:put(expected,meta[bone]+40,u(variant,meta[bone]+40))
        for bone,offset,_ in removed:put(expected,meta[bone]+offset,0)
        assert variant[:len(original)]==expected
        source.validate(variant);variants.append(bytes(variant));poses_all.append(poses)
        reports.append(dict(name=name,direction=direction,duration=duration,cycles=cycles,cycle_seconds=duration/cycles,
            bytes=len(variant),changed_bones=author.names,disabled_event_tracks=removed,maximum_reach=max(m['reach'] for m in metrics),
            maximum_reach_correction=max(m['correction'] for m in metrics),maximum_error=max(m['error'] for m in metrics),
            minimum_toe_delta=min(m['toe_height'] for m in metrics),maximum_lift=max(m['lift'] for m in metrics),
            original_sha256=hashlib.sha256(original).hexdigest(),private_sha256=hashlib.sha256(variant).hexdigest()))
out=['// PRIVATE pivot-step data derived from local assets; do not distribute.\n#pragma once\n#include <cstdint>\nnamespace turn_pose_data {\n']
for i,variant in enumerate(variants):
    out.append(f'inline constexpr uint8_t clip_{i}[]={{\n');out.extend(','.join(str(v) for v in variant[k:k+32])+',\n' for k in range(0,len(variant),32));out.append('};\n')
for i,name in enumerate(names):
    original=assets[name+'.anml'];out.append(f'inline constexpr uint8_t original_{i}[]={{\n')
    out.extend(','.join(str(v) for v in original[k:k+32])+',\n' for k in range(0,len(original),32));out.append('};\n')
out.append('struct Clip {const char* name;const uint8_t* data;uint32_t size,bones;float duration;const uint8_t* original;uint32_t original_size;int direction;};\ninline constexpr Clip clips[]={\n')
for i,report in enumerate(reports):
    original=assets[report['name']+'.anml']
    out.append('{'+json.dumps(report['name'])+f',clip_{i},sizeof(clip_{i}),{u(original,20)},{f(original,16):.17e}f,original_{i//2},sizeof(original_{i//2}),{report["direction"]}'+'},\n')
out.append('};\n}\n');destination=root/'generated/private/turn_pose_data.h';text=''.join(out)
if not destination.exists() or destination.read_text()!=text:destination.write_text(text)
(root/'analysis/live-activation-20261119/turn-pose-derived.json').write_text(json.dumps(reports,indent=2)+'\n')
print('PASS36 private pivot variants; six leg rotations; original durations/root/upper; private action events disabled; bytes',sum(map(len,variants)))
