"""Private native robot corpse activation/lifecycle fixture; no game launch."""
from pathlib import Path
import gzip,hashlib,json,re,struct
root=Path(__file__).resolve().parents[1]
image=(root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(image).hexdigest()=='0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
base=struct.unpack_from('<I',image,0x104)[0];count,table=struct.unpack_from('<II',image,0x11c)
sections=[struct.unpack_from('<6I',image,table-base+i*56) for i in range(count)]
def read(a,n):
    for _,va,_,raw,size,_ in sections:
        if va<=a and a+n<=va+size:return image[raw+a-va:raw+a-va+n]
    raise ValueError(hex(a))
assert read(0x119ba,6)==bytes.fromhex('ff0d18f82d00')
assert read(0x1415e0,2)==bytes.fromhex('33c9')
assert read(0x141618,3)==bytes.fromhex('5f5ec2')
source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts={int(m[1],16):m[0].replace('__imp__sub_','sub_') for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',source,re.S)}
selected={0x11910,0x114c0,0xbbf10,0x35e00,0x29370,0xc97b0,0xf7a90,0xf7b10,0xe57d0,0xe57f0,
          0x141580,0x141530,0x14c100,0x13c350,0x13c930,0x13c0a0,0x13b9b0,0x13b850,0x13c810,0x13c240,0x13c040,
          0x13c990,0x13ac20,0x13ab10,0x13ab90,0x13aa50,0x13a9c0,0x13aab0,0x13c630,0x13c3a0,
          0x1416b0,0x141a10,0x149340,0x139d70,0x13afd0,0x4f450,0xb01f0,0x1d4f80,
          0x153140,0x152f20,0x152f60,0x152fa0,0x152fe0,0x153020,0x153060,0x1530a0,
          0x1531d0,0x158560,0x157e50,0x14c250,0x13a450,0x13a5b0,0x13a320}
boundaries={0x1f2f37,0x1f2bcd,0x1f2bdb,0x12f30,0x35c20,0x139ce0,0x1f3170,0x1f346c,
            0xb49a0,0x2d900,0xc6250,0xbb5b0,0xbc740,0x1f3154,0xf7c00,0x29390,
            0x2a540,0x106e50,0x112bd0,0xe2190,0xbbb10,0xbb630,0x32fe0,
            0x35be0,0x13a7d0,0x13a960,0x139fc0}
while True:
    calls={int(a,16) for p in selected for a in re.findall(r'\bsub_([0-9A-F]{8})\b',parts[p])}
    extra=calls-selected-boundaries
    if not extra:break
    assert len(selected|extra)<150,(len(selected),extra)
    assert all(a in parts for a in extra),[hex(a) for a in extra if a not in parts]
    selected|=extra
code=[]
for address in sorted(selected):
    p=parts[address]
    # Only these two configured hooks belong to this connected fixture.
    if address==0x11910:
        if 'MinorityRobotCorpsePhysics(ctx, base)' not in p:p=p.replace('\t// 000119BA ','\tMinorityRobotCorpsePhysics(ctx, base);\n\t// 000119BA ')
        assert p.count('MinorityRobotCorpsePhysics(ctx, base)')==1
        p=p.replace('MinorityRobotCorpsePhysics(ctx, base);','if (robot_hook_enabled) MinorityRobotCorpsePhysics(ctx, base);')
    if address==0x141580:
        if 'MinorityRobotPhysicsAllocationFailed(ctx, base)' not in p:p=p.replace('\t// 001415E0 ','\tif (MinorityRobotPhysicsAllocationFailed(ctx, base)) goto loc_00141618;\n\t// 001415E0 ')
        if 'loc_00141618:' not in p:p=p.replace('\t// 00141618 ','loc_00141618:\n\t// 00141618 ')
        assert p.count('MinorityRobotPhysicsAllocationFailed(ctx, base)')==1
    # Reject invalid constructor/geometry results at the actual native write.
    lines=[];pc='unknown'
    for line in p.splitlines():
        m=re.search(r'// ([0-9A-F]{8}) ',line)
        if m:pc=m[1]
        if 'X86_MEMF32(ea) =' in line:
            line=line.replace('; }',f'; ++finite_writes; if(!std::isfinite(X86_MEMF32(ea))){{std::fprintf(stderr,"nonfinite native write {pc} address%08x\\n",ea);CHECK(false);}} }}')
        lines.append(line)
    code.append('\n'.join(lines))
joined='\n'.join(code)
calls=set(re.findall(r'\bsub_([0-9A-F]{8})\b',joined))
out=['// PRIVATE native code derived from the original XBE. Do not distribute.\n']
out += [f'X86_FUNC(sub_{a});\n' for a in sorted(calls)]
out += [joined,'\nbool RobotNativeDispatch(X86Context& ctx,uint8_t* base,uint32_t target){switch(target){\n']
out += [f'case 0x{a:x}:sub_{a:08X}(ctx,base);return true;\n' for a in sorted(selected)]
out += ['default:return false;}}\nvoid LoadRobotConstants(){\n']
constants=set(range(0x28d584,0x28d710,4))
for line in joined.splitlines():
    m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
    if m:
        a=int(m[1],16);constants.add(a)
        if 'X86_MEMF64' in line:constants.add(a+4)
for a in sorted(constants):
    try:v=int.from_bytes(read(a,4),'little')
    except ValueError:continue
    out.append(f'W(0x{a:x},uint32_t(0x{v:08x}));\n')
out.append('}\n')
rig=json.loads((root/'analysis/backpedal-robot-20261119/guardbot-rig.json').read_text())
assert len(rig['nodes'])==36 and rig['subtree_start']==0x2764 and rig['subtree_end']==0x3de4
# Verify the isolated hierarchy directly against the original level package.
packed=gzip.decompress((root/rig['package']).read_bytes());assert packed[:4]==b'KAPF'
at=32;entries=[]
for _ in range(struct.unpack_from('<I',packed,28)[0]):
    size=struct.unpack_from('<I',packed,at)[0];at+=4;name=packed[at:at+size].rstrip(b'\0').decode();at+=size
    size=struct.unpack_from('<I',packed,at)[0];at+=4;entries.append((name,size))
for name,size in entries:
    if name=='L02_A.ebf':ebf=packed[at:at+size]
    at=(at+size+3)&~3
assert at==len(packed) and hashlib.sha256(ebf).hexdigest()==rig['ebf_sha256']
at=rig['subtree_start'];verified=[]
def take(fmt):
    global at
    result=struct.unpack_from('<'+fmt,ebf,at);at+=struct.calcsize('<'+fmt)
    return result[0] if len(result)==1 else list(result)
def string():
    global at
    size=take('I');result=ebf[at:at+size].rstrip(b'\0').decode();at+=size;return result
def node(parent):
    kind=take('I');assert kind in (1,8)
    names=[string() for _ in range(3)];matrix=take('16f');children=take('I');index=len(verified)
    value=dict(names=names,matrix=matrix,parent=parent,kind=kind);verified.append(value)
    for _ in range(children):node(index)
    animation=string();type_=take('I');assert type_!=2
    value['tail']=[animation,type_,string(),take('I')]
    assert take('I')==0
node(-1)
assert at==rig['subtree_end'] and verified==rig['nodes']
out.append('constexpr int robot_parents[]={'+','.join(str(n['parent']) for n in rig['nodes'])+'};\n')
out.append('constexpr float robot_rest[][16]={\n')
for n in rig['nodes']:out.append('{'+','.join(f'{x:.17e}f' for x in n['matrix'])+'},\n')
out.append('};\nconstexpr const char* robot_names[]={'+','.join(json.dumps(n['tail'][0]) for n in rig['nodes'])+'};\n')
keys=json.loads((root/'analysis/backpedal-robot-20261119/guardbot-bone-keys.json').read_text())
out.append('constexpr uint32_t robot_keys[]={')
for row in keys['rows']:
    assert int.from_bytes(read(0x29c4a0+row['key']*4,4),'little')==int(row['address'],16)
    assert read(int(row['address'],16),len(row['name'])+1)==row['name'].encode()+b'\0'
out.append(','.join(str(n['key']) for n in keys['rows'])+'};\n')
out.append('constexpr const char* robot_key_names[]={'+','.join(json.dumps(n['name'][6:].replace(' ','_')) for n in keys['rows'])+'};\n')
out.append('constexpr float robot_world_positions[][3]={\n')
for n in rig['nodes']:
    xyz=rig['rest_world_bone_positions'].get(n['tail'][0],[0,0,0])
    out.append('{'+','.join(f'{x:.17e}f' for x in xyz)+'},\n')
out.append('};\n')
(root/'analysis/robot_ragdoll_native_fixture.inc').write_text(''.join(out))
(root/'analysis/robot-ragdoll-native-witness.json').write_text(json.dumps({'original_sha256':hashlib.sha256(image).hexdigest(),
    'functions':[hex(a) for a in sorted(selected)],'controlled_boundaries':[hex(int(a,16)) for a in sorted(calls) if int(a,16) not in selected],
    'rig':{'source':rig['package'],'ebf_sha256':rig['ebf_sha256'],'nodes':36},
    'limits':['allocator, ready rest-pose resource and world-matrix publication controlled','global pose publisher counted; collision solver is not executed']},indent=2)+'\n')
print('PASS pinned corpse/failure seams; extracted',len(selected),'native functions and original36-node guardbot rig.')
print('Controlled boundaries:',','.join(hex(int(a,16)) for a in sorted(calls) if int(a,16) not in selected))
