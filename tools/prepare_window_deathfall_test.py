"""Private native deathfall request and authored deferred-cleanup witness."""
from pathlib import Path
import hashlib, json, re, struct, tomllib

root=Path(__file__).resolve().parents[1]
image=(root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(image).hexdigest()=='0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
base=struct.unpack_from('<I',image,0x104)[0]
count,table=struct.unpack_from('<II',image,0x11c)
sections=[struct.unpack_from('<6I',image,table-base+i*56)for i in range(count)]
def read(a,n):
    for _,va,_,raw,size,_ in sections:
        if va<=a and a+n<=va+size:return image[raw+a-va:raw+a-va+n]
    raise ValueError(hex(a))
cfg=tomllib.loads((root/'config/game.toml').read_text())
assert [h for h in cfg['hook']if h['at']==0x6df6f]==[dict(at=0x6df6f,call='MinorityWindowDeathfall',on_true=0x6dff0)]
assert read(0x6df6f,6)==bytes.fromhex('8b15e8af2d00')
assert struct.unpack('<I',read(0x6e6d8,4))[0]==0x6df6f
assert struct.unpack('<I',read(0x6e6d8+5*4,4))[0]==0x6dff0
source='\n'.join(p.read_text()for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts={int(m[1],16):m[0].replace('__imp__sub_','sub_')for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',source,re.S)}
selected={0x6de90,0x11360,0xf7c60,0x35e00,0x6d2b0,0x2d810,0x2d900,0x6d320,0x61a80,0x6d720,0x725c0,0x62350,0x112940,0xbbb10}
assert struct.unpack('<I',read(0x28cd4c,4))[0]==0x112e20
assert read(0x112862,7)==bytes.fromhex('c7400408000000')
out=[]
for a in sorted(selected):
    body=parts[a]
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?Minority\w+\(ctx, base\);[^\n]*\n','',body)
    assert 'Minority'not in body,hex(a)
    if a==0x6de90:
        body=body.replace('\t// 0006DF6F ','\tif(native_hook) { X86_SAVE_FLAGS(); bool keep=MinorityWindowDeathfall(ctx,base); cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf; if(keep) goto loc_0006DFF0; }\n\t// 0006DF6F ')
    out.append(body)
# Run the original cleanup branch with its real x87 timer, visibility, distance,
# allocator, constructor and enqueue. Unrelated later actor-AI update is outside.
body=parts[0x6d460]
slice=body[body.index('\t// 0006D4CF '):body.index('loc_0006D611:')]
out.append('X86_FUNC(NativeCleanup){X86_LOAD_FLAGS();uint32_t ca=0,cb=0;\n'+slice+'\nloc_0006D611:return;\n}')
# The exact successful native box branch kills before queuing its actor request.
body=parts[0x650a0]
slice=body[body.index('\t// 000652D7 '):body.index('loc_00065301:')]
out.append('X86_FUNC(NativeDeathfall){X86_LOAD_FLAGS();uint32_t ca=0,cb=0;\n'+slice+'\n}\n')
joined='\n'.join(out)
calls={int(x,16)for x in re.findall(r'\bsub_([0-9A-F]{8})\b',joined)}
controlled={0x35c20,0xb49a0,0xbb600,0xbb630,0x62410,0xbc740,0x2a540,0x3e1d0,0x19beb0,0x19b800,0x621e0,0x7b660}
output=['// PRIVATE original native code; do not distribute.\n']+[f'X86_FUNC(sub_{a:08X});\n'for a in sorted(calls)]+[joined]
for a in sorted(calls-selected-controlled):output.append(f'X86_FUNC(sub_{a:08X}){{std::fprintf(stderr,"unexpected native boundary {a:08X}\\n");CHECK(false);}}')
output.append('void LoadNativeConstants(){')
constants=set(range(0x2880b8,0x2880d0,4))|set(range(0x6e6d8,0x6e728,4))|{0x288088,0x28808c,0x2859e0,0x285a54}
for a in sorted(constants):output.append(f'W({a:#x},{struct.unpack("<I",read(a,4))[0]:#x}u);')
output.append('}')
(root/'analysis/window_deathfall_native_fixture.inc').write_text('\n'.join(output)+'\n')
(root/'analysis/window-deathfall-native-witness.json').write_text(json.dumps(dict(
    original_xbe_sha256=hashlib.sha256(image).hexdigest(),hook='6DF6F -> 6DFF0',
    original_request='6DE90 full native actor dispatch through native request305',
    native_slices={'box':'652D7..65301','cleanup':'6D4CF..6D611'},
    original_functions=sorted(hex(a)for a in selected),
    boundaries=['Native box geometry/filter has already passed at slice entry; authored MRT/source identity independently established',
                'MRT request queue delivery, allocator and task enqueue are controlled',
                'Actual725C0 runs; active camera frustum19B800 result is controlled',
                'Later unrelated actor update and actual entity destruction are outside; exact native type16 enqueue is asserted',
                'Actual state8 transition112940 proves negative health cannot take the positive-health recovery branch',
                'Corpse re-registration/AI shutdown are covered by the existing original corpse lifecycle fixture']),indent=2)+'\n')
print('PASS prepared original deathfall/death/request305/deferred-cleanup paths and exact hook')
