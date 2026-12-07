"""Private native reload query and original Precrime PAS group0B fixture."""
from pathlib import Path
import gzip,hashlib,json,re,struct
from check_initializer_seeds import read,d

root=Path(__file__).resolve().parents[1]
parser=(root/'tools/prepare_shoulder_animation_test.py').read_text()
parser=parser[parser.index('def locomotion'):parser.index("output=['// PRIVATE")]
exec(parser.replace('if gid==0:', 'if gid==11:'))
names,columns,rows,data,digest=locomotion(root/'assets/hero/precrime.gz')
output=['// PRIVATE authored reload table; do not distribute.\nvoid LoadReloadPas(){\n']
def w(a,v,kind='uint32_t'):output.append(f'W(0x{a:x},{kind}(0x{v&0xffffffff:x}));\n')
group,desc,rowbase,colptr,indices,arrays=0x100000,0x100100,0x101000,0x105000,0x106000,0x110000
w(group,11);w(group+4,len(columns));w(group+8,desc);w(group+12,len(rows),'uint16_t');w(group+16,rowbase);w(group+20,colptr)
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
    assert kind!=14
    obj=arrays+ci*0x1000;w(colptr+ci*4,obj);w(obj+4,prop);w(obj+8,kind);w(obj+12,obj+0x20);w(obj+16,len(values))
    for vi,value in enumerate(values):w(obj+0x20+vi*4,value)
output.append('}\nconst char* ReloadNames[]={'+','.join(json.dumps(n) for n in names)+'};\n')
source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
selected=[0x12bcd0,0x106f30,0x104ea0,0x105b30,0x105250,0x106220,0xe2e60,0x106490,0xe5360]
parts=[]
for a in selected:
    code=re.search(r'X86_FUNC\(__imp__sub_'+f'{a:08X}'+r'\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
    code=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t[^\n]*Minority[^\n]*\n','',code)
    assert 'Minority' not in code
    parts.append(code)
code='\n'.join(parts);calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
constants=set(range(0x2b2698,0x2b28ac,4))|set(range(0x10583c,0x1058d0,4))
for line in code.splitlines():
    m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
    if m and 'X86_MEM' in line:
        a=int(m[1],16);constants.add(a)
        if 'X86_MEMF64' in line:constants.add(a+4)
output+=[''.join(f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(selected))),code,'\nvoid ReloadConstants(){\n']
for a in sorted(constants):
    try:v=int.from_bytes(read(a,4),'little')
    except ValueError:continue
    output.append(f'W(0x{a:x},uint32_t(0x{v:x}));\n')
output.append('}\n')
(root/'analysis/reload_pas_native_fixture.inc').write_text(''.join(output))
(root/'analysis/reload-pas-native-witness.json').write_text(json.dumps({'xbe_sha256':hashlib.sha256(d).hexdigest(),
    'pas_sha256':digest,'rows':len(rows),'columns':columns,'functions':[hex(a) for a in selected],
    'controlled_leaves':[hex(a) for a in sorted(calls-set(selected))]},indent=2)+'\n')
print('Prepared actual Precrime reload PAS rows:',len(rows),'native query/scorer functions:',len(selected))
