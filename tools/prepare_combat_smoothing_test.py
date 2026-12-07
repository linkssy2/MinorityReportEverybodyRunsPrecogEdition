"""Extract the original quaternion sampler and private authored melee witnesses."""
from pathlib import Path
import gzip, hashlib, json, math, re, struct, tomllib

root = Path(__file__).resolve().parents[1]
xbe = (root/'assets/default.xbe').read_bytes()
digest = hashlib.sha256(xbe).hexdigest()
assert digest == '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
u = lambda d,a: struct.unpack_from('<I', d, a)[0]
f = lambda d,a: struct.unpack_from('<f', d, a)[0]
base = u(xbe,0x104)
sections = [struct.unpack_from('<6I',xbe,u(xbe,0x120)-base+56*i) for i in range(u(xbe,0x11c))]
def read(a,n):
    for _,va,_,raw,size,_ in sections:
        if va <= a and a+n <= va+size: return xbe[raw+a-va:raw+a-va+n]
    raise ValueError(hex(a))

guards = {0x1324d7:'d9442440',0x13254c:'8d54241c52',0x13317d:'e89ef1ffff',0x1332d1:'e84af0ffff'}
for a,expected in guards.items(): assert read(a,len(bytes.fromhex(expected))).hex() == expected,hex(a)
cfg=tomllib.loads((root/'config/game.toml').read_text(encoding='utf-8-sig'))
assert [h for h in cfg['hook'] if h['at']==0x1324d7] == [dict(at=0x1324d7,call='MinorityShoulderCombatInterpolate',on_true=0x13254c)]
assert struct.unpack('<f',read(0x28d4a4,4))[0] == struct.unpack('<f',struct.pack('<f',.017))[0]
assert struct.unpack('<f',read(0x2859c0,4))[0] == .5
parts=[0x133080,0x133200,0x132320,0x132190,0x1d5780,0x1d4f80,0x11feb0,0x10f7e0]
source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
bodies=[]
for a in parts:
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S);assert m,hex(a)
    body=m[0].replace('__imp__sub_','sub_')
    if a==0x132320:
        body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t[^\n]*MinorityShoulderCombatInterpolate\(ctx, base\)[^\n]*\n','',body)
        assert 'MinorityShoulderCombatInterpolate' not in body
        body=body.replace('\t// 001324D7 ', '\t++seam_calls; X86_SAVE_FLAGS(); if (CheckedInterpolate(ctx, base)) goto loc_0013254C;\n\t// 001324D7 ')
    bodies.append(body)
code='\n'.join(bodies)
calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
out=['// PRIVATE original code and authored data; do not distribute.\n']
out += [f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(parts))]
out += [code,'\n']
for a in sorted(calls-set(parts)-{0x1f346c}):
    out.append(f'X86_FUNC(sub_{a:08X}) {{std::fprintf(stderr,"unexpected native boundary {a:08X}\\n");CHECK(false);}}\n')

packed=(root/'assets/hero/precrime.gz').read_bytes()
assert hashlib.sha256(packed).hexdigest()=='106b8e1786770f0ae9154e453688dedb03023da5f0deea63bbf0251ab034d712'
data=gzip.decompress(packed);assert data[:4]==b'KAPF';at=32;entries=[]
for _ in range(u(data,28)):
    n=u(data,at);at+=4;name=data[at:at+n].rstrip(b'\0').decode();at+=n
    size=u(data,at);at+=4;entries.append((name,size))
stats=[];selected=[]
for name,size in entries:
    c=data[at:at+size];at=(at+size+3)&~3
    if not re.fullmatch(r'JB_MELEE_[QS]{1,3}\.anml',name):continue
    short=total=0;candidates=[]
    for bone in range(u(c,0x14)):
        track=u(c,0x30+bone*0x38+0x28)
        if not track or u(c,track+4)&128:continue
        channel=u(c,track+12)
        if not channel:continue
        count=u(c,channel)
        keys=[struct.unpack_from('<3I',c,channel+8+12*i) for i in range(count)]
        ts=[f(c,channel+8+12*i) for i in range(count)]
        qs=[struct.unpack_from('<4h',c,channel+12+12*i) for i in range(count)]
        for k,(a,b) in enumerate(zip(ts,ts[1:])):
            total+=1
            if 0 < b-a <= .017:
                short+=1
                if bone:
                    dot=abs(sum(x*y for x,y in zip(qs[k],qs[k+1])))/math.sqrt(sum(x*x for x in qs[k])*sum(x*x for x in qs[k+1]))
                    candidates.append((math.acos(min(1,dot)),bone,k,keys))
    assert candidates
    angle,bone,k,keys=max(candidates)
    i=len(selected);selected.append((name[:-5],f(c,16),bone,k,len(keys)))
    out.append(f'constexpr uint32_t authored_keys_{i}[][3]={{\n')
    out.extend('{'+','.join(f'0x{x:08x}u' for x in key)+'},\n' for key in keys)
    out.append('};\n')
    stats.append(dict(clip=name,sha256=hashlib.sha256(c).hexdigest(),short_intervals=short,total_intervals=total,witness_bone=bone,witness_interval=k,max_step_degrees=angle*360/math.pi))
out.append('struct AuthoredTrack {const char* name;float duration;unsigned bone,interval,count;const uint32_t (*keys)[3];};\n')
out.append('constexpr AuthoredTrack authored[]={\n')
for i,(name,duration,bone,k,count) in enumerate(selected):
    value=repr(duration);value += '.0' if '.' not in value else ''
    out.append('{'+json.dumps(name)+f',{value}f,{bone},{k},{count},authored_keys_{i}'+'},\n')
out.append('};\n')
(root/'analysis/combat_smoothing_native_fixture.inc').write_text(''.join(out))
(root/'analysis/combat-smoothing-native-witness.json').write_text(json.dumps(dict(original_xbe_sha256=digest,guards={hex(a):s for a,s in guards.items()},native_functions=[hex(a) for a in parts],clips=stats),indent=2)+'\n')
print(f'PASS original sampler/config guards; {len(parts)} native functions; {len(stats)} authored melee clips, {sum(s["short_intervals"] for s in stats)} dense quaternion intervals')
