"""Extract private native quaternion/matrix operations and original EBF hierarchy."""
from pathlib import Path
import gzip, hashlib, json, re, struct

root = Path(__file__).resolve().parents[1]
xbe = (root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(xbe).hexdigest() == '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
def u(data, at): return struct.unpack_from('<I', data, at)[0]
sections = [struct.unpack_from('<6I', xbe, u(xbe,0x120)-u(xbe,0x104)+i*56) for i in range(u(xbe,0x11c))]
def read(at, size):
    for _, va, _, raw, length, _ in sections:
        if va <= at and at+size <= va+length: return xbe[raw+at-va:raw+at-va+size]
    raise ValueError(hex(at))

packed = (root/'assets/hero/precrime.gz').read_bytes()
assert hashlib.sha256(packed).hexdigest() == '106b8e1786770f0ae9154e453688dedb03023da5f0deea63bbf0251ab034d712'
package = gzip.decompress(packed); assert package[:4] == b'KAPF'
at=32; entries=[]
for _ in range(u(package,28)):
    size=u(package,at);at+=4;name=package[at:at+size].rstrip(b'\0').decode();at+=size
    size=u(package,at);at+=4;entries.append((name,size))
for name,size in entries:
    if name == 'hero.ebf': ebf=package[at:at+size]
    at=(at+size+3)&~3
assert at==len(package) and len(ebf)==8780
at=0
def take(fmt):
    global at
    value=struct.unpack_from('<'+fmt,ebf,at);at+=struct.calcsize('<'+fmt)
    return value[0] if len(value)==1 else value
def string():
    global at
    size=take('I');value=ebf[at:at+size];at+=size;return value.rstrip(b'\0').decode()
nodes=[]
def node(kind,parent):
    assert kind in (1,8)
    names=[string() for _ in range(3)];matrix=take('16f');children=take('I')
    index=len(nodes);nodes.append(dict(parent=parent,matrix=matrix,names=names))
    for _ in range(children):node(take('I'),index)
    animation=string();kind=take('I')
    if kind==2:string()
    string();take('I');count=take('I')
    for _ in range(count):take('10f')
    nodes[index]['animation']=animation
assert take('I')==0x454e5459
assert abs(take('f')-1.04)<1e-6 and take('I')==1
string();node(take('I'),-1)
assert at==len(ebf) and len(nodes)==59

source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts=[];witness={}
for address in (0x4f450,0x132190,0x1d4f80,0xb01f0):
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{address:08X}'+r'\) \{.*?\n\}',source,re.S)
    assert body is not None
    body=body[0].replace('__imp__sub_','sub_');assert 'Minority' not in body
    parts.append(body)
    addresses=[int(a,16) for a in re.findall(r'// ([0-9A-F]{8}) ',body)]
    end=max(addresses)+3
    witness[f'{address:08X}']=dict(end_exclusive=f'{end:08X}',sha256=hashlib.sha256(read(address,end-address)).hexdigest())
code='\n'.join(parts)
constants={int(a,16) for a in re.findall(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',code)}
out=code+'\nvoid NativeConstants(){\n'
for address in sorted(constants):out+=f'W(0x{address:x},uint32_t(0x{int.from_bytes(read(address,4),"little"):x}));\n'
out+='}\nconstexpr int parents[]={'+','.join(str(n['parent']) for n in nodes)+'};\nconstexpr float rest[][16]={\n'
def literal(x):return f'{x:.17e}f'
for n in nodes:out+='{'+','.join(literal(v) for v in n['matrix'])+'},\n'
out+='};\n'
(root/'analysis/gait_native_math_fixture.inc').write_text(out)
(root/'analysis/gait-native-math-witness.json').write_text(json.dumps(dict(original_xbe_sha256=hashlib.sha256(xbe).hexdigest(),ebf_sha256=hashlib.sha256(ebf).hexdigest(),native=witness,nodes=59),indent=2)+'\n')
print('PASS original EBF59-node hierarchy and4native math/copy functions extracted; original assets unchanged')
