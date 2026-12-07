"""Read private authored PAS locomotion rows and extract the original native scorer."""
from pathlib import Path
import gzip, hashlib, json, re, struct
from check_initializer_seeds import read

def locomotion(path):
    package=gzip.decompress(path.read_bytes());p=32;entries=[]
    assert package[:4]==b'KAPF'
    for _ in range(struct.unpack_from('<I',package,28)[0]):
        n=struct.unpack_from('<I',package,p)[0];p+=4
        name=package[p:p+n].rstrip(b'\0').decode();p+=n
        n=struct.unpack_from('<I',package,p)[0];p+=4;entries.append((name,n))
    data=None
    for name,n in entries:
        if name.endswith('.pas'):data=package[p:p+n]
        p=(p+n+3)&~3
    assert p==len(package) and data and data[:4]==b'TSAP'
    p=20
    def u():
        nonlocal p
        value=struct.unpack_from('<I',data,p)[0];p+=4;return value
    names=[]
    for _ in range(struct.unpack_from('<I',data,16)[0]):
        n=u();names.append(data[p:p+n].rstrip(b'\0').decode());p+=n
    groups=u()
    for _ in range(groups):
        gid,count,n=u(),u(),u();assert count<512 and n<64
        columns=[(u(),u(),u()) for _ in range(n)];rows=[]
        for _ in range(count):
            primary,secondary,ignored=u(),u(),u();values=[(u(),u()) for _ in range(u())]
            flags=[(u(),u(),u(),u()) for _ in range(u())]
            assert all(t==10 and k<64 for k,t,compare,value in flags)
            rows.append((primary,secondary,values,flags))
        column_data=[]
        for _ in range(u()):
            prop,kind,n=u(),u(),u();assert kind in (0,2,8,11,13,14) and n<1024
            values=[([u() for _ in range(u())] if kind==14 else u()) for _ in range(n)]
            column_data.append((prop,kind,values))
        assert len(column_data)==len(columns)
        if gid==0:
            assert all(k!=14 for _,k,_ in column_data)
            return names,columns,rows,column_data,hashlib.sha256(data).hexdigest()
    raise AssertionError('No native locomotion table in '+str(path))

output=['// PRIVATE authored animation table; do not distribute.\n']
identities={}
for fi,path in enumerate(sorted(Path('assets/hero').glob('*.gz'))):
    names,columns,rows,data,digest=locomotion(path);identities[path.name]=digest
    output.append(f'void LoadPas{fi}() {{\n')
    def w(a,v,kind='uint32_t'):output.append(f'W(0x{a:x},{kind}(0x{v & 0xffffffff:x}));\n')
    group,desc,rowbase,colptr,indices,arrays=0x100000,0x100100,0x101000,0x105000,0x106000,0x110000
    w(group,0);w(group+4,len(columns));w(group+8,desc);w(group+12,len(rows),'uint16_t');w(group+16,rowbase);w(group+20,colptr)
    for ci,(prop,kind,compare) in enumerate(columns):
        w(desc+ci*16+4,prop);w(desc+ci*16+8,kind);w(desc+ci*16+12,compare)
    for ri,(primary,secondary,values,flags) in enumerate(rows):
        row=rowbase+ri*28;idx=indices+ri*64
        w(row,primary,'uint16_t');w(row+2,secondary,'uint16_t');w(row+4,idx);w(row+24,group)
        for ci in range(len(columns)):w(idx+ci*2,0xffff,'uint16_t')
        for ci,value in values:w(idx+ci*2,value,'uint16_t')
        mask=value=0
        for bit,_,_,on in flags:
            mask|=1<<bit
            if on:value|=1<<bit
        w(row+8,value);w(row+12,value>>32);w(row+16,mask);w(row+20,mask>>32)
    for ci,(prop,kind,values) in enumerate(data):
        obj=arrays+ci*0x1000;w(colptr+ci*4,obj);w(obj+4,prop);w(obj+8,kind);w(obj+12,obj+0x20);w(obj+16,len(values))
        for vi,value in enumerate(values):w(obj+0x20+vi*4,value)
    output.append('}\n')
    output.append(f'const char* PasNames{fi}[]={{'+','.join(json.dumps(n) for n in names)+'};\n')
output.append('struct PasFamily {const char* name;void(*load)();const char** names;unsigned count;};\n')
output.append('PasFamily families[]={'+','.join('{'+json.dumps(p.name)+f',LoadPas{i},PasNames{i},sizeof(PasNames{i})/sizeof(*PasNames{i})'+'}' for i,p in enumerate(sorted(Path('assets/hero').glob('*.gz'))))+'};\n')
Path('analysis/shoulder_animation_pas_fixture.inc').write_text(''.join(output))

parts=[0x106f30,0x104ea0,0x105b30,0x105250,0x106220,0xe2e60,0x106490,0xe5360]
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'));bodies=[]
for a in parts:
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S);assert m
    body=m[0].replace('__imp__sub_', 'sub_')
    if a==0x106f30 and 'MinorityShoulderAnimationSelect(ctx, base)' not in body:
        body=body.replace('\t// 00106FA6 ','\tif (MinorityShoulderAnimationSelect(ctx, base)) goto loc_00106FAB;\n\t// 00106FA6 ')
        if 'loc_00106FAB:' not in body:body=body.replace('\t// 00106FAB ','loc_00106FAB:\n\t// 00106FAB ')
    bodies.append(body)
code='\n'.join(bodies);calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
constants={int(a,16) for a in re.findall(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',code)}
for line in code.splitlines():
    m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
    if m and 'X86_MEMF64' in line:constants.add(int(m[1],16)+4)
constants.update(range(0x2b2698,0x2b28ac,4));constants.update(range(0x10583c,0x1058d0,4))
output=[f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(parts))]+[code,'\nvoid LoadPasConstants(){\n']
for a in sorted(constants):
    try:v=int.from_bytes(read(a,4),'little')
    except ValueError:continue
    output.append(f'W(0x{a:x},uint32_t(0x{v:x}));\n')
output.append('}\n');Path('analysis/shoulder_animation_native_fixture.inc').write_text(''.join(output))
Path('analysis/shoulder-animation-original-witness.json').write_text(json.dumps({'pas_sha256':identities,'native_functions':[hex(a) for a in parts],
    'row_layout_original':'105100', 'table_layout_original':'1058D0',
    'layout_ranges':{hex(a):hashlib.sha256(read(a,n)).hexdigest() for a,n in [(0x105100,0x14f),(0x1058d0,0x25c)]}},indent=2)+'\n')
print('PASS: parsed authored locomotion rows for',len(identities),'hero packages; extracted native selector/scorer')

playback=[]
for a in [0x107560,0x108530,0x108b60,0x108340,0x105c50,0x106650,0x276e0,0x1bb00,0x105070,0x2a350,0x2a380,0x290a0]:
    m=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S);assert m
    body=m[0].replace('__imp__sub_', 'sub_')
    if a==0x108b60:body=body.replace('X86_FUNC(sub_00108B60)', 'X86_FUNC(OriginalPlayLocomotion)')
    playback.append(body)
playback='\n'.join(playback)
calls=set(re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',playback))
Path('analysis/shoulder_playback_native_fixture.inc').write_text(
    ''.join(f'X86_FUNC(sub_{a});\n' for a in sorted(calls))+playback+'\n')
