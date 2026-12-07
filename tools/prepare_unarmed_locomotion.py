"""Derive private shoulder jogs from the user's original skeleton/animation data."""
from pathlib import Path
import gzip,hashlib,json,struct,math
from jog_animation import Gait, Ebf, conjugate, unit, dot, mul

root=Path(__file__).resolve().parents[1]
source=root/'assets/hero/precrime.gz'
packed=source.read_bytes()
assert hashlib.sha256(packed).hexdigest()=='106b8e1786770f0ae9154e453688dedb03023da5f0deea63bbf0251ab034d712'
def u(d,a): return struct.unpack_from('<I',d,a)[0]
def f(d,a): return struct.unpack_from('<f',d,a)[0]
def put(d,a,v): struct.pack_into('<I',d,a,v)
def package(packed):
    d=gzip.decompress(packed);assert d[:4]==b'KAPF';p=32;entries=[]
    for _ in range(u(d,28)):
        n=u(d,p);p+=4;name=d[p:p+n].rstrip(b'\0').decode();p+=n
        size=u(d,p);p+=4;entries.append((name,size))
    result={}
    for name,size in entries:
        result[name]=d[p:p+size];p=(p+size+3)&~3
    assert p==len(d)
    return result
assets=package(packed)
# Original A8D90 decodes four 64-bit groups, ten six-bit characters per group.
xbe=(root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(xbe).hexdigest()=='0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
image=u(xbe,0x104);table=u(xbe,0x120)
def read(a,n):
    for i in range(u(xbe,0x11c)):
        _,va,_,raw,size,_=struct.unpack_from('<6I',xbe,table-image+56*i)
        if va<=a and a+n<=va+size:return xbe[raw+a-va:raw+a-va+n]
    raise ValueError(hex(a))
alphabet=read(0x289958,64)
def decode_name(encoded):
    out=bytearray()
    for i in range(4):
        word=int.from_bytes(encoded[i*8:i*8+8],'little')
        for shift in range(58,3,-6):
            c=alphabet[(word>>shift)&63]
            if not c:return out.decode()
            out.append(c)
    return out.decode()
def bones(d):
    result={decode_name(d[0x30+i*56:0x50+i*56]):0x30+i*56 for i in range(u(d,0x14))}
    assert len(result)==u(d,0x14)
    return result
def validate(d):
    count=u(d,0x14);assert 0<count<=64 and 0x30+count*56<=len(d)
    for i in range(count):
        meta=0x30+i*56
        assert u(d,meta+32)<count and u(d,meta+36)<count
        track=u(d,meta+40)
        if track:
            assert track+20<=len(d)
            constant=bool(u(d,track+4)&128)
            for offset,key_size,const_size in ((8,16,12),(12,12,8),(16,16,12)):
                channel=u(d,track+offset)
                if not channel:continue
                if constant:assert channel+const_size<=len(d)
                else:
                    assert channel+8<=len(d);keys=u(d,channel);assert 0<keys<256 and channel+8+keys*key_size<=len(d)
                    times=[f(d,channel+8+k*key_size) for k in range(keys)]
                    assert all(math.isfinite(t) for t in times) and times==sorted(times)
        for offset in (44,48):
            events=u(d,meta+offset)
            assert not events or events+16<=len(d)
donor=assets['JB_CALM_RUN.anml'];donor_bones=bones(donor)
arm_names=[s+'_'+part for s in ('L','R') for part in ('CLAVICLE','UPPERARM','FOREARM','HAND','FINGER0','FINGER01','FINGER1','FINGER11','FINGER2','FINGER21','FINGER3','FINGER31','FINGER4','FINGER41')]
assert len(arm_names)==28 and all(n in donor_bones for n in arm_names)
clip_names=['JB_ARMED_QUICK_STRAFE_F_SHOTGUN','JB_ARMED_QUICK_STRAFE_L','JB_ARMED_QUICK_STRAFE_R','JB_ARMED_QUICK_STRAFE_B']
gait=Gait(assets,bones)
variants=[];reports=[];sampled_poses=[]
key_intervals=32
leg_names=[s+'_'+part for s in ('L','R') for part in ('THIGH','CALF','FOOT','TOE0')]
# Original registry: entity::FOOTSTEP_L/R are event indices9/10.
assert read(0x2b35a,2)==b'\x6a\x09' and read(0x2b387,2)==b'\x6a\x0a'
for variant_index in range(8):
    armed=variant_index>=4;clip_name=clip_names[variant_index%4];direction=('F','L','R','B')[variant_index%4]
    original=assets[clip_name+'.anml'];variant=bytearray(original);original_bones=bones(original)
    duration=f(original,16);poses=[];metrics=[]
    for frame in range(key_intervals+1):
        p,measure=gait.derive(direction,frame/key_intervals,armed);poses.append(p);metrics.extend(measure)
    # Exact cyclic endpoints; quantization is checked by the native sampler fixture.
    poses[-1]=poses[0];sampled_poses.append(poses)
    changed=[] if armed and direction=='F' else list(arm_names) if direction=='F' else ['PELVIS','SPINE','SPINE1','SPINE2']+leg_names+([] if armed else ['NECK','HEAD']+arm_names)
    for bone in changed:
        meta=original_bones[bone];old_track=u(original,meta+40);assert old_track and not u(original,old_track+16)
        track=len(variant);variant.extend(original[old_track:old_track+20]);put(variant,meta+40,track)
        put(variant,track+4,u(original,old_track+4)&~128)
        for offset in (8,12,16):put(variant,track+offset,0)
        bone_index=gait.index[bone]
        if bone=='PELVIS' or u(original,old_track+8):
            put(variant,track+8,len(variant));variant.extend(struct.pack('<2I',key_intervals+1,0))
            for frame,p in enumerate(poses):variant.extend(struct.pack('<4f',duration*frame/key_intervals,*p[bone_index][1]))
        put(variant,track+12,len(variant));variant.extend(struct.pack('<2I',key_intervals+1,0));previous=None
        for frame,p in enumerate(poses):
            q=conjugate(unit(p[bone_index][0]))
            if previous is not None and dot(previous,q)<0:q=mul(q,-1)
            previous=q;packed_q=[max(-32767,min(32767,round(v*32767))) for v in q]
            variant.extend(struct.pack('<f4h',duration*frame/key_intervals,*packed_q))
    root_changes=[];event_changes=[]
    if direction!='F':
        track=u(original,original_bones['']+40);channel=u(original,track+8)
        assert u(original,track+4)==1 and u(original,channel)==2
        last=list(struct.unpack_from('<4f',original,channel+24));length=math.hypot(last[1],last[3]);distance=5.758424675*duration
        last[1]*=distance/length;last[3]*=distance/length
        struct.pack_into('<4f',variant,channel+24,*last);root_changes.append((channel+24,16))
        event=u(original,original_bones['PELVIS']+44);assert event and u(original,event+8)==3
        donor_event=u(donor,donor_bones['PELVIS']+44)
        donor_times={u(donor,donor_event+20+k*8):f(donor,donor_event+16+k*8)/f(donor,16)*duration for k in range(u(donor,donor_event+8))}
        events=[(f(original,event+16+k*8),u(original,event+20+k*8)) for k in range(3)]
        revised=sorted((donor_times[flag] if flag in (0x200,0x400) else time,flag) for time,flag in events)
        assert sorted(flag for _,flag in revised)==sorted(flag for _,flag in events)
        for k,(time,flag) in enumerate(revised):struct.pack_into('<fI',variant,event+16+k*8,time,flag)
        event_changes.append((event+16,24))
    # Prefix changes are limited to selected track pointers, linear root distance
    # and the two proven footstep timestamps. All other records are byte-identical.
    reference=bytearray(original)
    for bone in changed:put(reference,original_bones[bone]+40,u(variant,original_bones[bone]+40))
    for at,size in root_changes+event_changes:reference[at:at+size]=variant[at:at+size]
    assert variant[:len(original)]==reference
    assert variant[:0x30]==original[:0x30]
    validate(original);validate(variant)
    variants.append(bytes(variant))
    reports.append(dict(name=clip_name,armed=armed,original_sha256=hashlib.sha256(original).hexdigest(),variant_sha256=hashlib.sha256(variant).hexdigest(),original_size=len(original),variant_size=len(variant),duration=duration,changed_bones=changed,maximum_reach=max((m['reach'] for m in metrics),default=0),maximum_solver_error=max((m['foot_error'] for m in metrics),default=0),events_before=events if direction!='F' else [],events_after=revised if direction!='F' else []))
families=[]
for path in sorted((root/'assets/hero').glob('*.gz')):
    if path.name in ('eyepatch.gz','hero_cs.gz','jack_cs.gz','moseley.gz','nara.gz','nikki.gz'):continue
    entries=package(path.read_bytes())
    assert entries['JB_CALM_RUN.anml']==donor
    assert all(entries[n+'.anml']==assets[n+'.anml'] for n in clip_names)
    rig_files=[n for n in entries if n.endswith('.ebf')];assert len(rig_files)==1
    rig=Ebf(entries[rig_files[0]]).parse();by_name={n['tail'][0]:n for n in rig}
    for name in ['PELVIS','SPINE','SPINE1','SPINE2','NECK','HEAD']+arm_names+leg_names:
        other=by_name[name];expected=gait.rig[gait.index[name]]
        assert other['matrix']==expected['matrix'] and other['parent']==expected['parent']
    families.append(path.name)
assert len(families)==11
out=['// PRIVATE animation data derived from the local original assets; do not distribute.\n#pragma once\n#include <cstdint>\nnamespace shoulder_pose_data {\n']
for i,data in enumerate(variants):
    out.append(f'inline constexpr uint8_t clip_{i}[]={{\n')
    out.extend(','.join(str(v) for v in data[k:k+32])+',\n' for k in range(0,len(data),32))
    out.append('};\n')
for i,n in enumerate(clip_names):
    data=assets[n+'.anml'];assert len(data)<=8192
    out.append(f'inline constexpr uint8_t original_{i}[]={{\n')
    out.extend(','.join(str(v) for v in data[k:k+32])+',\n' for k in range(0,len(data),32))
    out.append('};\n')
out.append('struct Clip {const char* name;const uint8_t* data;uint32_t size,bones;float duration;const uint8_t* original;uint32_t original_size;bool armed;};\ninline constexpr Clip clips[]={\n')
for i in range(8):
    n=clip_names[i%4];out.append('{'+json.dumps(n)+f',clip_{i},sizeof(clip_{i}),{u(variants[i],0x14)},{f(variants[i],16):.16g}f,original_{i%4},sizeof(original_{i%4}),'+('true' if i>=4 else 'false')+'},\n')
out.append('};\n}\n')
destination=root/'generated/private/unarmed_locomotion_data.h';destination.parent.mkdir(parents=True,exist_ok=True)
text=''.join(out)
if not destination.exists() or destination.read_text()!=text:destination.write_text(text)
(root/'analysis/unarmed-locomotion-derived.json').write_text(json.dumps(dict(families=families,donor_sha256=hashlib.sha256(donor).hexdigest(),variants=reports,total_bytes=sum(map(len,variants)),original_assets_modified=False),indent=2)+'\n')
print(f'PASS8 private jog variants, armed/unarmed,11 verified rigs; {sum(map(len,variants))} bytes;5.7584 travel, original durations, only proven footstep events retimed')
