"""Execute private original compound construction and animated capsule updates."""
from pathlib import Path
import gzip, hashlib, json, re, shutil, struct, subprocess, sys, tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from check_initializer_seeds import read

def capsule_records(path):
    data=gzip.decompress(path.read_bytes()); at=32; entries=[]
    assert data[:4]==b'KAPF'
    for _ in range(struct.unpack_from('<I',data,28)[0]):
        n=struct.unpack_from('<I',data,at)[0];at+=4
        name=data[at:at+n].rstrip(b'\0').decode();at+=n
        n=struct.unpack_from('<I',data,at)[0];at+=4;entries.append((name,n))
    records=[];digest=None
    for name,n in entries:
        if name.endswith('.col'):
            col=data[at:at+n];assert col[:4]==b'LLOC';p=12
            digest=hashlib.sha256(col).hexdigest()
            for _ in range(struct.unpack_from('<I',col,8)[0]):
                size=struct.unpack_from('<I',col,p)[0];p+=4
                name=col[p:p+size].rstrip(b'\0').decode();p+=size
                assert struct.unpack_from('<I',col,p)[0]==0;p+=4
                values=struct.unpack_from('<7f',col,p);p+=28;records.append((name,values))
            assert p==len(col)
        at=(at+n+3)&~3
    assert at==len(data) and len(records)==7
    return records,digest

families={};assets={}
for path in sorted((ROOT/'assets/hero').glob('*.gz')):
    rec,digest=capsule_records(path);assets[path.name]=digest
    if path.stem in ('jacket','moseley','nara'):families[{'jacket':'hero','moseley':'benm','nara':'nara'}[path.stem]]=rec
assert len(set(assets.values()))==3
records_cpp=[]
for family,records in families.items():
    rows=[]
    for name,values in records:
        literals=','.join(f'{v:.9e}f' for v in values)
        rows.append('{'+json.dumps(name)+',{'+literals+'}}')
    records_cpp.append('const std::vector<Record> '+family+'_family={'+','.join(rows)+'};')

addresses=[0x155ce0,0x1556c0,0x155660,0x155b60,0x180b90,0x180bf0,0x1552f0,0x155c10,
           0x35be0,0x35c20,0x1d730,0xb01f0,0x4f450,0x17fee0,0x180bd0,0xae820,0x27190,0x16f80]
sources={}
for file in (ROOT/'generated/game').glob('x86_recomp.*.cpp'):
    text=file.read_text()
    for a in addresses:
        marker=f'X86_FUNC(__imp__sub_{a:08X}) {{'
        if marker in text:
            start=text.index(marker)
            sources[a]=text[start:text.index('\n}\n',start)+3].replace('__imp__sub_','sub_')
assert len(sources)==len(addresses)
allcode='\n'.join(sources.values())
calls={int(x,16) for x in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',allcode)}
constants={int(x,16) for x in re.findall(r'// [0-9A-F]{8} [^\n]*\[(0x[0-9A-F]+)\]',allcode)}
fixture=(ROOT/'tests/physics_compound_test.cpp').read_text()
fixture=fixture.replace('// AUTHORED_RECORDS','\n'.join(records_cpp))
fixture=fixture.replace('// GENERATED_DECLARATIONS','\n'.join(f'X86_FUNC(sub_{a:08X});' for a in sorted(calls|set(addresses))))
constant_init='\n'.join(f'W(0x{a:x},uint32_t(0x{int.from_bytes(read(a,4),"little"):x}));' for a in sorted(constants) if a<0x2d0000)
fixture=fixture.replace('// ORIGINAL_CONSTANTS',constant_init)
assert read(0x155cfd,6)==bytes.fromhex('c706a0d72800')
assert read(0x155d2a,3)==bytes.fromhex('894f08')
assert read(0x15537e,2)==bytes.fromhex('8bcd')
assert read(0x180cf5,7)==bytes.fromhex('c7450068df2800')
assert struct.unpack('<I',read(0x28df68+0x34,4))[0]==0x180bf0
with tempfile.TemporaryDirectory(prefix='physics-compound-',dir=ROOT/'analysis') as temp:
    cpp,exe=Path(temp)/'compound.cpp',Path(temp)/'compound.exe'
    for omitted in (False,True):
        code=fixture+'\n'+allcode
        if omitted:code=code.replace('goto loc_00155220;','ctx.esp += 8; return; /* omitted native invalidation */')
        cpp.write_text(code)
        result=subprocess.run([shutil.which('clang++'),'-std=c++20','-O2','-DNDEBUG','-fuse-ld=lld','-I',str(ROOT/'sdk/runtime'),str(cpp),'-o',str(exe)],capture_output=True,text=True,timeout=90)
        assert result.returncode==0,result.stdout+result.stderr
        result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        if omitted:
            assert result.returncode==90 and 'guest[R(hero+0xb4)+8]==0' in result.stderr,result.stdout+result.stderr
            print('PASS: omitted native invalidation negative control fails stale-cache case')
        else:
            print(result.stdout,end='');assert result.returncode==0,result.stderr
print('LIMIT: allocation/string/registry/name-resolution leaves are controlled; actual model resolution, adapter exclusions and live floor/push remain separate checks.')
(ROOT/'analysis/physics-compound-witness.json').write_text(json.dumps({'assets_col_sha256':assets,'original_functions':[hex(a) for a in addresses],
 'original_ranges':{hex(a):hashlib.sha256(read(a,b-a)).hexdigest() for a,b in [(0x155ce0,0x155d40),(0x155a30,0x155aeb),(0x1556c0,0x1557f2),(0x1552f0,0x1553c3),(0x24281,0x24291),(0x155220,0x15522b)]},
 'controlled_leaves':['allocation','string reference copy/release','asset registry lookup','name resolution returning fixture limbs'],
 'production_changed':False,'live_test':False},indent=2)+'\n')
