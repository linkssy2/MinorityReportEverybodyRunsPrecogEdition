"""Private retail acquisition/goal fixture; no generated game code is distributed."""
from pathlib import Path
import hashlib
import re
from check_initializer_seeds import read, cfg

hooks = {0x5b0fa: ('MinorityShoulderLockFirearm',0x5b3f4),
         0x599b4: ('MinorityShoulderLockGunReady',0x599ba),
         0x59b27: ('MinorityShoulderLockGunList',None),
         0x59c00: ('MinorityShoulderLockGunCandidate',0x59c10),
         0x5a193: ('MinorityShoulderLockGunDistance',None),
         0x56385: ('MinorityShoulderLockFreeAllocation',0x56398)}
configured={h['at']:h for h in cfg['hook']}
for a,(name,jump) in hooks.items():
    assert configured[a]['call']==name,hex(a)
    if jump:assert configured[a]['on_true']==jump,hex(a)
for a,expected in {
    0x5b0fa:'6a0b8bcbe81d4effff',0x59c00:'8b44242889b484140200004089442428',
    0x599b4:'0f841e0a0000',0x59b27:'5657898424cc000000',
    0x56385:'6a026a218bcee870180a00578bcee898150a00',
    0x56398:'5f5e83c40cc3',0x56c38:'81c900000400',
    0x5a193:'d9442414',
    # Body state storage is a 46-slot enum array; 38 is the command-priority count.
    0x10dcdb:'b92e0000008bfbf3ab',
    0x10dd20:'0fbff08b0cb5c81c2e008b1157ff52088d4c240c8904b3',
    0x107162:'8b48308b4c88348b11',0x107178:'c74130ffffffff',
}.items():assert read(a,len(bytes.fromhex(expected))).hex()==expected,hex(a)
for a,size,digest in [
    (0x5b060,0x410,'4e02db246246538beadb24f0779c135179877453c3addd22dd843ae91991b98b'),
    (0x599a0,0xa45,'6c4d134c89e7ba7255b0d594344db9e6710ef3a98cf688f4d52edb9512a0315a'),
    (0x56310,0x8e,'2427cbac89231275b979078e1a52899b9fbbde17fa3d2a16fe59291981d3d61b'),
    (0xf7930,0x1e,'da0274b281fb63334b22cc9755db2cf74db047e60f997c32524c9264ce5c33ce'),
    (0xf7ba0,0x4a,'01f465988e434c6e027115b8d8daf1c539c0aca11a875722b62966e47dc6e3f8'),
    (0x11270,0x24,'4b2b2c74c85ff9c8abff6fc5bf0e2f8cd46c7c4550074de6f52025326e37287f'),
]:assert hashlib.sha256(read(a,size)).hexdigest()==digest,hex(a)
sources='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
all_parts={int(m[1],16):m[0] for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',sources,re.S)}
selected={0x5b060,0x599a0,0x585d0,0x56310,0x11270,0xf7930,0xf7ba0,0xf7c00,0xf78b0,
          0xf6ca0,0xf6ce0,0x5b6d0,0x35e00,0x1d380,0xb49a0,0x293b0,
          0x4ff20,0x4fe90,0x5b800,0x55810,0x29310,0xe7260}
parts=[];witness=[]
for a in sorted(selected):
    body=all_parts[a].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = |if \()?MinorityShoulderLock(?:Firearm|GunCandidate|GunView|GunAngle|GunDistance|GunReady|GunList|FreeAllocation)\(ctx, base\);?[^\n]*\n','',body)
    assert not re.search(r'MinorityShoulderLock(?:Firearm|GunCandidate|GunView|GunAngle|GunDistance|GunReady|GunList|FreeAllocation)\(',body),hex(a)
    for site,(name,jump) in hooks.items():
        marker=f'\t// {site:08X} '
        if marker in body:
            invocation=f'if ({name}(ctx, base)) goto loc_{jump:08X};' if jump else f'{name}(ctx, base);'
            body=body.replace(marker,f'\tif(native_hooks){{X86_SAVE_FLAGS(); {invocation} cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;}}\n'+marker)
            if jump and f'loc_{jump:08X}:' not in body:body=body.replace(f'\t// {jump:08X} ',f'loc_{jump:08X}:\n\t// {jump:08X} ')
    parts.append(body)
    end=max(int(m,16) for m in re.findall(r'// ([0-9A-F]{8}) ',body))
    witness.append((a,end))
joined='\n'.join(parts);calls=set(re.findall(r'\bsub_([0-9A-F]{8})\b',joined))
output=['// Private original-XBE fixture. Do not distribute.\n']
output += [f'X86_FUNC(sub_{a});\n' for a in sorted(calls)]
output += [joined,'\nvoid LoadNativeConstants(){\n']
constants={0x287628,0x28762c,0x287630}
for line in joined.splitlines():
    m=re.search(r'uint32_t ea = \(uint32_t\)\(0x([0-9A-Fa-f]+)u\)',line)
    if m:
        a=int(m[1],16);constants.add(a)
        if 'X86_MEMF64' in line:constants.add(a+4)
for a in sorted(constants):
    try:v=int.from_bytes(read(a,4),'little')
    except ValueError:continue
    output.append(f'W(0x{a:x},uint32_t(0x{v:08x}));\n')
output.append('}\n')
Path('analysis/shoulder_lock_aim_native_fixture.inc').write_text(''.join(output))
print('PASS: retail firearm manual/free aim hook bytes and configuration')
print('Native fixture boundaries:',[a for a in sorted(calls) if int(a,16) not in selected])
