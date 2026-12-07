"""Private original actor submission, queue ownership and renderer dispatch fixture."""
from pathlib import Path
import hashlib,re,struct
from check_initializer_seeds import read,cfg
hooks={0x1eb9f0:'MinorityShoulderHighlightReset',0x1ed2da:'MinorityShoulderHighlightTag',
0x1e58b9:'MinorityShoulderHighlightBegin',0x1e58d8:'MinorityShoulderHighlightBegin',
0x1e58bc:'MinorityShoulderHighlightEnd',0x1e58db:'MinorityShoulderHighlightEnd',
0x1e58e4:'MinorityShoulderHighlightFinish',
0x1e7261:'MinorityShoulderHighlightPrimaryEnd'}
configured={h['at']:h['call'] for h in cfg['hook']}
assert configured.get(0x4ed40)=='MinorityShoulderFadeBegin'
assert configured.get(0x4f144)=='MinorityShoulderFadeEnd'
for a,name in hooks.items():assert configured.get(a)==name,hex(a)
for a in [0x4ef90,0x4f130]:assert a not in configured,hex(a)
for a,expected in {
0x28726c:'40ed0400',0x4ef90:'8d4c2430515257e874df1900',0x4f130:'8d442430505157e8d4dd1900',
0x4e7c7:'8b56548d8c2498010000515257e837e71900',
0x1ecf10:'558bec83e4f081ec44010000538b5d0885db5657',
0x1ed2bc:'8b751033d23bf2740f8dbbc4000000b911000000f3a5',
0x1ed2da:'8b45088b705433c93bf2894c24140f8631010000',
0x1ed33a:'89078977048b0b05c4000000894f08',
0x1eb9f0:'a1d46e2f00a3785c2f00e851cfffff',
0x1e58b5:'8b4e1451ff56108b36',0x1e58d4:'8b561452ff56108b36',
0x1e58e4:'5f5e5d5b83c43cc3',
0x1e5827:'8b15ac982d008b82100100008b48288b50245152e860360200',
0x1e7261:'8b470c83c40485c00f8475020000',
}.items():assert read(a,len(bytes.fromhex(expected)))==bytes.fromhex(expected),hex(a)
for a,n,digest in [
(0x4ed40,0x407,'7e771e4941fde2b2809d76ab201331b2f19d53931d0fd7f5a58bb57bdde2d0f5'),
(0x1ecf10,0x516,'695019b37da58e385ca9ff0481333272dc111fe9c970e1b83e63b374c314958b'),
(0x1b9f0,0x69,'317b432c2b834f1ea561d919ba066c179ad75873320552cd680f27829348bcb2'),
(0x30d30,0x69,'dc3d84f02f6763321daeab9b004813f51cf74529aa081bfc876987b1498691db'),
(0x30da0,0x2c,'0e88e3a18a850767e71594e9776db29eb2a028f063f9a7ecd05caf267bf7f8c6'),
(0x1d4d0,0x36,'def1046fc75d14a1bdb0c76779231b6445439a3cf289242674f8e781dbcb8e54'),
(0x1e1190,0x85,'f20769647956a6103e95a4011bf535a96a37fa27c69c65a3484b8b38cdc5d2cd'),
(0x1eb9f0,0x2b,'f0325fd2baa28aed64addbc0afaf797477ca3feb515cb53206357ead6eaa9240'),
(0x1e7110,0x3ec,'7522e1faaae291cd60cf554a6f1cde19a876abd7a2279f6537e7c0677d0e902b'),
(0x1e7020,0xf0,'e004e424c88a664c6bf8cf3ba2f97b90b0e470158395d7fda8d7c593d785b1d1'),
(0x1e58ab,0x41,'d293e7e967412c760a78096ce2ce490fdbfae82da13476144639ff29cb365034'),
(0x1eeed0,0x2b,'5df0cc93d485b634c97b7f47c958b2abe8621955682799821af7343eecf1dc45'),
(0x37be8,0x86,'8960d28cdc241cd58592c35ef9370e2c7b4b624ba746019199df196b522352a1'),
]:
 assert hashlib.sha256(read(a,n)).hexdigest()==digest,hex(a)
sources='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
parts={int(m[1],16):m[0] for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',sources,re.S)}
selected={0x4ed40,0x1b9f0,0x30d30,0x30da0,0x1d4d0,0x1ecf10,0x1f2b58,0x1e1190,0x1eb9f0,0x1e7110,0x1e7020}
bodies=[]
def inject(body):
 body=re.sub(r'^\t.*MinorityShoulder(?:LockHighlight|Highlight\w+)\(ctx, base\).*\n','',body,flags=re.M)
 for a,name in hooks.items():
  marker=f'\t// {a:08X} '
  if marker in body:
   assert body.count(marker)==1
   body=body.replace(marker,f'\tif(native_hooks) {{ X86_SAVE_FLAGS(); {name}(ctx,base); cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf; }}\n'+marker)
 return body
for a in sorted(selected):bodies.append(inject(parts[a].replace('__imp__sub_','sub_')))
# Exact native tail of 1EEED0, entered after viewport/render-target setup. It
# iterates the original opaque and transparent lists and calls their callbacks.
s=sources.index('loc_001E58AB:');e=sources.index('\nloc_001EEED0:',s)
tail=sources[s:e]
assert '// 001E58EB ret' in tail and len(read(0x1e58ab,0x41))==0x41
preamble='uint32_t ca=0,cb=0,cf=ctx.cf,zf=ctx.zf,sf=ctx.sf,of=ctx.of,pf=ctx.pf;\n'
bodies.append('X86_FUNC(sub_001E58AB) {\n'+preamble+inject(tail)+'\n}')
selected.add(0x1e58ab)
# Original child-context traversal, with the viewport/material-preparation body
# controlled by Dispatch (which executes the original two-queue native tail).
s=sources.index('loc_001EEED0:');e=sources.index('\t// 001EEEFB ',s)
visit=sources[s:e]
bodies.append('X86_FUNC(sub_001EEED0) {\n'+preamble+visit+
 '\nDispatch(); ctx.esp+=4; ctx.edi=X86_MEM32(ctx.esp);ctx.esp+=4; ctx.esi=X86_MEM32(ctx.esp);ctx.esp+=4; ctx.ecx=X86_MEM32(ctx.esp);ctx.esp+=8;return;\n}')
selected.add(0x1eeed0)
code='\n'.join(bodies)
calls={int(a,16) for a in re.findall(r'\bsub_([0-9A-F]{8})\b',code)}
out=['// Private original title code; do not distribute.\n']+[f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls)]+[code,'\nvoid LoadHighlightConstants(){\n']
constants=set()
for line in code.splitlines():
 m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
 if m and 'X86_MEM' in line:
  a=int(m[1],16);constants.add(a)
  if 'X86_MEMF64' in line:constants.add(a+4)
for a in sorted(constants):
 try:v=struct.unpack('<I',read(a,4))[0]
 except ValueError:continue
 out.append(f'W(0x{a:x},uint32_t(0x{v:x}));\n')
out.append('}\n')
Path('analysis/lock_highlight_native_fixture.inc').write_text(''.join(out))
print('PASS: original actor callers, aligned frame/saved actor, copied per-model packet, native queue dispatch and primary/light pass seams')
print('Controlled leaves:',','.join(hex(a) for a in sorted(calls-selected)))
