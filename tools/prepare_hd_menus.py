"""Derive private HD menu replacements from the hash-verified original shell."""
import gzip,hashlib,struct,subprocess,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
source=(root/'assets/shelle3.gz').read_bytes()
assert hashlib.sha256(source).hexdigest()=='2c866308bf564b7221c85a2b293a79e8ba8c9ebf1ebcca985e9246ca16918610'
data=gzip.decompress(source)
u=lambda p:struct.unpack_from('<I',data,p)[0]
assert data[:4]==b'KAPF' and u(28)==33
at=32;entries=[]
for _ in range(33):
    n=u(at);at+=4
    assert 0<n<=128
    name=data[at:at+n].rstrip(b'\0').decode('ascii');at+=n
    size=u(at);at+=4;entries.append((name,size))
selected={'eurostib.xpr','minority_report.xpr','topstrip.xpr','scrollinggraphic.xpr','scrollinggraphic2.xpr','logocoin.xpr','bm_popup_box.xpr','saveslot.xpr','saveslotempty.xpr','arrow.xpr','sliderbars.xpr','movieframe.xpr'}
private=root/'generated/private/hd_menu';private.mkdir(parents=True,exist_ok=True)
files=[]
for name,size in entries:
    assert at+size<=len(data)
    if name in selected:
        p=private/name;p.write_bytes(data[at:at+size]);files.append(p)
    at=(at+size+3)&~3
assert at==len(data) and len(files)==len(selected)
s=(root/'sdk/runtime/gpu/shaders.cpp').read_text();a=s.index('uint64_t Hash(');b=s.index('\nnamespace {',a)
t=(root/'sdk/runtime/gpu/texture.cpp').read_text();lo=t.index('void SwizzleMasks(');hi=t.index('uint8_t Expand5(',lo)
(root/'generated/private/menu_hash.h').write_text('#include <cstdint>\n#include <cstring>\n#include <bit>\nuint32_t Log2(uint32_t x){return std::bit_width(x)-1;}\n'+s[a:b]+t[lo:hi])
compiler=sys.argv[1];out=Path(sys.argv[2]).resolve();out.mkdir(parents=True,exist_ok=True)
exe=private/'prepare.exe'
subprocess.run([compiler,'-std=c++20','-O2',str(root/'tools/prepare_hd_menus.cpp'),'-o',str(exe)],check=True)
startup = {'20thFox.xpr': '65ce7a600121d29a7420c0752444ea49249f19d1192ae5a27c5c216d41c8fe3d', 'DWorks.xpr': 'de26b2a9eed91d6d9693a7325c0f741d98c07cbc3416f76258f9c14047029ad6', 'mrtitle.xpr': '9dc03faeb5ad19039ce9b747194f277f575d1265434d594a4edf28b02b9fc927'}
for name, expected in startup.items():
    p=root/'assets/textures/xbox'/name
    assert hashlib.sha256(p.read_bytes()).hexdigest()==expected,name
    files.append(p)
for p in files:
    mode='font' if p.name=='eurostib.xpr' else 'art4' if p.name in {'logocoin.xpr','20thFox.xpr','DWorks.xpr','mrtitle.xpr','minority_report.xpr','arrow.xpr','bm_popup_box.xpr','topstrip.xpr','saveslot.xpr','saveslotempty.xpr','sliderbars.xpr'} else 'art'
    subprocess.run([str(exe),str(p),str(out),mode],check=True)
from prepare_restored_textures import restore_menus
restore_menus(out,compiler)
