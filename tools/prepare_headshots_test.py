"""Private original hit-limb and projectile damage fixture; no original assets exported."""
from pathlib import Path
import hashlib,re,struct
from check_initializer_seeds import read,cfg

hooks={0xc39e8:'MinorityHeadshotBegin',0xbe0da:'MinorityHeadshotDamage',0xc39ed:'MinorityHeadshotEnd'}
configured={h['at']:h['call'] for h in cfg['hook']}
for address,name in hooks.items():assert configured[address]==name
for a,n,digest in [
 (0xc39de,0x91,'85ee4af3c75c6d1d00b847ec4bfd3794722430b4860ef77638651faba7294e75'),
 (0xbe0a0,0x1fb,'5f839eeb7f9403125d8e7bf7944f0838b29db9a00d6e913ec8fa7eb2a0f8fddb'),
 (0x29480,0x64,'64eb14ccf321d6d2b887897b0f175806afec8f25cf53b7c0bf975ddc4695a3d7')]:
 assert hashlib.sha256(read(a,n)).hexdigest()==digest,hex(a)
assert read(0x29c4a4,4)==struct.pack('<I',0x29c354)
assert read(0x29c354,11)==b'BIP01 HEAD\0'
assert read(0x2880a0,4)==struct.pack('<I',0x17020)
# Original compound hit -> named child -> collision_info+18 -> event+24.
# The paired reverse event shares that pointer, so production must check ancestry.
for address,expected in {
 0x160fe:'8b8e4401000083c9108bc1898e4401000083c820898644010000',
 0x161d4:'89aed0000000',
 0xe8428:'8b5e208b0d08af2d0050555389442438e843dbf2ff',
 0x154b52:'8b8eb400000085c974128b8f44010000c1e905f6c1017404b101eb0232c9',
 0x154697:'8b4f088b9144010000c1ea0884d00f85',
 0x154953:'8b4d088b9144010000c1ea0884d00f854b010000',
 0x15477e:'8b57088b4424485d5f5e8910b0015b83c42c',
 0x154b04:'8b4f045b5f890ab0015e83c430',
 0x154e20:'8d442424508d4c244c518d54241c525655e8eafcffff',
 0x154f3b:'8b5c2414',
 0x154f6b:'538d442464508d94248c00000052e85221edff56558bcfe889adf0ff',
 0x270f8:'8b54240c8948148b4c24108950188b54241489481c8b4c24188950208b',
 0x5fd60:'8b542428894824',
 0xbe82f:'8b8c24e00000008b51188b4a5cc7400422000000897808c70014b628008948108b',
}.items():assert read(address,len(bytes.fromhex(expected)))==bytes.fromhex(expected),hex(address)
for address in [0xe8438,0xe8596,0xe86e9,0xe88da,0xe8ae9,0xe8c99,0xe8e3e]:
 assert read(address,1)==b'\xe8' and address+5+struct.unpack('<i',read(address+1,4))[0]==0x15f80,hex(address)
sources='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
parts={int(m[1],16):m[0] for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',sources,re.S)}
body=parts[0xc36d0]
body=body[body.index('\t// 000C39DE '):body.index('loc_000C3A6F:')]
parts[0xc39de]='X86_FUNC(__imp__sub_000C39DE) {\n X86_LOAD_FLAGS();uint32_t ca=0,cb=0;\n'+body+'loc_000C3A6F:\n return;\n}'
selected={0xc39de,0xbe0a0,0x17020,0xc5170,0x35e00,0x29310,0x29390,0x2ae60,0x2ae70,0x12e370,0x29480,0xc5250,0xf7ba0,0xf6da0,0x1f2b58}
output=[]
for a in sorted(selected):
 body=parts[a].replace('__imp__sub_','sub_')
 body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityHeadshot\w+\(ctx, base\);[^\n]*\n','',body)
 for address,name in hooks.items():
  marker=f'\t// {address:08X} '
  if marker in body:body=body.replace(marker,f'\tif(native_hooks) {{ X86_SAVE_FLAGS(); {name}(ctx,base); cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf; }}\n'+marker)
 output.append(body)
joined='\n'.join(output)
calls=set(re.findall(r'\bsub_([0-9A-F]{8})\b',joined))
result=['// Private original-code fixture. Do not distribute.\n']+[f'X86_FUNC(sub_{a});\n' for a in sorted(calls)]+[joined,'\nvoid LoadNativeConstants() {\n']
constants=set()
for line in joined.splitlines():
 m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
 if m:constants.add(int(m[1],16))
for a in sorted(constants):
 try:v=int.from_bytes(read(a,4),'little')
 except ValueError:continue
 result.append(f'W(0x{a:x},uint32_t(0x{v:08x}));\n')
for i in range(44):
 address=int.from_bytes(read(0x29c4a0+i*4,4),'little')
 result.append(f'W(0x{0x29c4a0+i*4:x},uint32_t(0x{address:x}));\n')
 data=read(address,64).split(b'\0',1)[0]+b'\0'
 for j,v in enumerate(data):result.append(f'W(0x{address+j:x},uint8_t({v}));\n')
result.append('}\n')
Path('analysis/headshots_native_fixture.inc').write_text(''.join(result))
print('PASS: retail head-name tag, compound hit-child/event producer, damage getter, exact native damage/health instructions and configured hooks')
print('Controlled boundaries:',[a for a in sorted(calls) if int(a,16) not in selected])
