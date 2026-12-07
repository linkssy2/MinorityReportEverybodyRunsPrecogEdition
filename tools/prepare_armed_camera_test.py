"""Private original armed camera selector and real dispatch branch fixture."""
from pathlib import Path
import hashlib, json, re, struct
import prepare_camera_test  # Existing exact look-at/transform contract and fixture.

root=Path(__file__).resolve().parents[1]
xbe=(root/'assets/default.xbe').read_bytes()
assert hashlib.sha256(xbe).hexdigest()=='0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8'
u=lambda at:struct.unpack_from('<I',xbe,at)[0]
def read(at,size):
    for i in range(u(0x11c)):
        p=u(0x120)-u(0x104)+56*i;va,raw,length=u(p+4),u(p+12),u(p+16)
        if va<=at and at+size<=va+length:return xbe[raw+at-va:raw+at-va+size]
    raise ValueError(hex(at))
assert read(0x43fd3,18).hex()=='8b4424108b883c030000898838030000eb20'
assert read(0x43fe5,10).hex()=='8b542410c78238030000'
source='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
addresses=(0x43c50,0x35e00,0x29390,0x36bc0,0x2a540,0xf7ba0,0x3e6a0)
parts=[]
for address in addresses:
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{address:08X}'+r'\) \{.*?\n\}',source,re.S)
    assert body,hex(address)
    body=body[0].replace('__imp__sub_','sub_')
    if address==0x43c50:
        body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t\{ bool hook = MinorityShoulderArmedCamera[^\n]*\n','',body)
        assert 'Minority' not in body
        body=body.replace('\t// 00043FD7 ', '\tX86_SAVE_FLAGS();\n\t{ bool hook=mode_hook&&MinorityShoulderArmedCamera(ctx,base);cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;if(hook)goto loc_00043FE5;}\n\t// 00043FD7 ')
    parts.append(body)
code='\n'.join(parts)
calls={int(a,16) for a in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
out='// PRIVATE original title code. Do not distribute.\n'+''.join(f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(addresses)|{0x424d0}))+code+'\n'
start=source.index('\t// 00044316 ');end=source.index('loc_00044330:',start)
dispatch=source[start:end]
out+='X86_FUNC(NativeModeDispatch) {\nuint32_t ca=0,cb=0;uint8_t cf=0,zf=0,sf=0,of=0,pf=0;\n'+dispatch
for target in struct.unpack('<10I',read(0x47868,40)):
    if target==0x47772:
        a=source.index('\t// 00047772 ');b=source.index('\t// 00047781 ',a)
        out+='loc_00047772:\n'+source[a:b].replace('__imp__sub_','sub_')+'return;\n'
    else:out+=f'loc_{target:08X}: dispatched=0x{target:X};return;\n'
out+='}\nvoid LoadModeConstants(){\n'
for i,value in enumerate(struct.unpack('<10I',read(0x47868,40))):out+=f'W(0x{0x47868+i*4:x},uint32_t(0x{value:x}));\n'
out+='}\n'
(root/'analysis/armed_camera_native_fixture.inc').write_text(out)
(root/'analysis/armed-camera-native-witness.json').write_text(json.dumps({
    'original_xbe_sha256':hashlib.sha256(xbe).hexdigest(),
    'functions':[hex(a) for a in addresses],
    'selector_sha256':hashlib.sha256(read(0x43c50,0x3ca)).hexdigest(),
    'hook_original':read(0x43fd3,0x32).hex(),
    'dispatcher_original':read(0x44316,0x1a).hex(),
    'jump_table':list(struct.unpack('<10I',read(0x47868,40))),
    'boundaries':['Normal424D0 body is represented by existing production camera hooks and actual native3DE00 look-at; collision result remains controlled',
        'Other mode bodies stop at their exact native dispatch address',
        'Native416B0 prior-mode2 reset and43AE0 alternate enable predicate are counters/controlled leaves',
        'Transition2 creation executes actual3E6A0; native interpolation completion is separately controlled'],
},indent=2)+'\n')
print('PASS original43C50 selector,7 native functions and exact44316 dispatch table/single-chase call')
