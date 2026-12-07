"""Derive private manual reload arm clips for John, Nikki and Moseley rigs."""
import hashlib,json,struct,math
import prepare_unarmed_locomotion as source
from reload_animation import Reload
from jog_animation import conjugate,unit,dot,mul,Gait,Ebf,matrix_quat

root=source.root;assets=source.assets;u,f,put,bones=source.u,source.f,source.put,source.bones
author=Reload(source.gait)
names=['JB_ARMED_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE','JB_ARMED_QUICK_STRAFE_B_RELOAD',
       'JB_ARMED_CRH_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE','JB_ARMED_CRH_STRAFE_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE',
       'JB_armed_reload_shotgun']
intervals=48
variants=[];poses_all=[];report=[]
def derive_clips(gait,rig):
    author=Reload(gait)
    for name in names:
        original=assets[name+'.anml'];variant=bytearray(original);meta=bones(original)
        assert next(iter(meta))=='SPINE' and u(original,0x14)==47
        poses=[];metrics=[]
        for i in range(intervals+1):
            p,m=author.derive(name,i/intervals);poses.append(p);metrics.append(m)
        poses_all.append(poses)
        struct.pack_into('<f',variant,16,author.duration)
        for bone in author.names:
            at=meta[bone];old=u(original,at+40);assert old and not u(original,old+16)
            track=len(variant);variant.extend(original[old:old+20]);put(variant,at+40,track)
            put(variant,track+4,u(original,old+4)&~128)
            for offset in (8,12,16):put(variant,track+offset,0)
            # Existing local translations are unchanged; preserve their exact track.
            if u(original,old+8):put(variant,track+8,u(original,old+8))
            put(variant,track+12,len(variant));variant.extend(struct.pack('<2I',intervals+1,0));previous=None
            for i,p in enumerate(poses):
                q=conjugate(unit(p[gait.index[bone]][0]))
                if previous is not None and dot(previous,q)<0:q=mul(q,-1)
                previous=q;values=[max(-32767,min(32767,round(v*32767))) for v in q]
                variant.extend(struct.pack('<f4h',author.duration*i/intervals,*values))
        # A new manual loading gesture is not a charged-fire action. Its authority
        # is the existing aa_reload slot clock, not USE_ITEM/RELOAD_WEAPON signals.
        # Original clips remain intact for native charged fire and auto rechamber.
        removed=[]
        for bone,at in meta.items():
            for offset in (44,48):
                event=u(original,at+offset)
                if event:
                    removed.append((bone,offset,event))
                    put(variant,at+offset,0)
        expected=bytearray(original);struct.pack_into('<f',expected,16,author.duration)
        for bone in author.names:put(expected,meta[bone]+40,u(variant,meta[bone]+40))
        for bone,offset,_ in removed:put(expected,meta[bone]+offset,0)
        assert variant[:len(original)]==expected
        source.validate(variant)
        variants.append(bytes(variant))
        report.append(dict(name=name,rig=rig,duration=author.duration,original_duration=f(original,16),bytes=len(variant),
            maximum_reach=max(m['reach'] for m in metrics),maximum_target_error=max(m['error'] for m in metrics),
            changed_bones=author.names,disabled_event_tracks=removed,
            original_sha256=hashlib.sha256(original).hexdigest(),private_sha256=hashlib.sha256(variant).hexdigest()))
derive_clips(source.gait,0)
for rig,hero in enumerate(('nikki','moseley'),1):
    entries=source.package((root/'assets/hero'/f'{hero}.gz').read_bytes())
    for name in names:assert entries[name+'.anml']==assets[name+'.anml']
    gait=Gait.__new__(Gait);gait.assets={**assets,**entries}
    gait.rig=Ebf(next(v for k,v in entries.items() if k.endswith('.ebf'))).parse()
    gait.index={n['tail'][0]:i for i,n in enumerate(gait.rig)}
    gait.parents=[n['parent'] for n in gait.rig]
    gait.rest=[(matrix_quat(n['matrix']),tuple(n['matrix'][12:15])) for n in gait.rig]
    gait.cache={};gait.bone_maps={n:bones(d) for n,d in gait.assets.items() if n.endswith('.anml')}
    derive_clips(gait,rig)
out=['// PRIVATE derived manual reload data; do not distribute.\n#pragma once\n#include <cstdint>\nnamespace reload_pose_data {\n']
for i,(name,variant) in enumerate(zip(names*3,variants)):
    for label,data in [('clip',variant),('original',assets[name+'.anml'])]:
        out.append(f'inline constexpr uint8_t {label}_{i}[]={{\n')
        out.extend(','.join(str(v) for v in data[k:k+32])+',\n' for k in range(0,len(data),32));out.append('};\n')
out.append('struct Clip {const char* name;const uint8_t* data;uint32_t size,bones;float duration;uint32_t rig;const uint8_t* original;uint32_t original_size;};\ninline constexpr Clip clips[]={\n')
for i,name in enumerate(names*3):
    original=assets[name+'.anml']
    out.append('{'+json.dumps(name.upper())+f',clip_{i},sizeof(clip_{i}),47,{f(original,16):.17e}f,{i//5},original_{i},sizeof(original_{i})'+'},\n')
out.append('};\n}\n')
destination=root/'generated/private/reload_pose_data.h';text=''.join(out)
if not destination.exists() or destination.read_text()!=text:destination.write_text(text)
(root/'analysis/ammo-holster-20261119/reload-pose-derived.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS15 private manual reload arm clips for John, Nikki and Moseley;1.15s; original lower-body/root/torso/head tracks; native action completion owns ammo; bytes',sum(map(len,variants)))
