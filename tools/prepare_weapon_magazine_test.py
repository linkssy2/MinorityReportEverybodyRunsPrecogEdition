"""Private native ammo, action scheduler and reload lifecycle fixture."""
from pathlib import Path
import hashlib,json,re,struct,sys,tomllib
from check_initializer_seeds import read,d
root=Path(__file__).resolve().parents[1]
assert read(0x10ba7d,3).hex()=='5f5ec3'
for at,expected in {0x57e4b:'8b481c85c97f3f6a2f',0x56f98:'8b481c85c97f4b6a00',
                    0x38364:'8bc8e86510ffff8b401c85c07e148b0d',0xe7adb:'578bcde80df90000'}.items():
    assert read(at,len(expected)//2).hex()==expected
for at,expected in {0x110d3b:'e8f0acffff',0x10b3e5:'e846060000',0x11963e:'e8ed23ffff',0x128c18:'e8132efeff'}.items():
    assert read(at,5).hex()==expected
hooks=tomllib.loads((root/'config/game.toml').read_text(encoding='utf-8-sig'))['hook']
assert [h for h in hooks if h['call']=='MinorityWeaponReloadAccepted']==[{'at':0x10ba7f,'call':'MinorityWeaponReloadAccepted'}]
for at,name,target in [(0x57e52,'MinorityWeaponKeepSelectedEmpty',0x57e91),(0x56f9f,'MinorityWeaponKeepStowedEmpty',0x56fea),(0x38370,'MinorityWeaponSaveEmpty',0x38372)]:
    assert [h for h in hooks if h['call']==name]==[{'at':at,'call':name,'on_true':target}]
if '--baseline-input' in sys.argv:
    baseline=Path((root/'analysis/installed-live-activation-baseline.txt').read_text().strip())/'src/game/pc_crouch.cpp'
    source=baseline.read_bytes()
    assert hashlib.sha256(source).hexdigest()=='30bc814ca1a9fc476a2d20c3b992472032dcbf3c112f96cdfe0b635755530ea4'
    text=source.decode().replace('"../common/pc_controls.h"','"common/pc_controls.h"').replace('"shoulder_lock.h"','"game/shoulder_lock.h"').replace('"weapon_magazine.h"','"game/weapon_magazine.h"')
    (root/'analysis/reload_input_baseline_bridge.inc').write_text(text)
    print('Negative input baseline SHA256:',hashlib.sha256(source).hexdigest())
sources='\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
selected=[0x50060,0x50340,0x50860,0x2b9c0,0xe7630,0xe7590,0xe7a30,0x372b0,0xea220,0xe8800,0x293d0,0x293e0,0x5b650,0x10b8e0,
          0x110b70,0x10b2e0,0x1194e0,0x12de80,0xe5600,0xf7ba0,0xf7bf0,0x1295a0,
          0x5b630,0x106e50,0x12d9d0,0x10ba30,0x128aa0,0x10b970,0x12d650,0x12c3a0,
          0x107560,0x12d7c0,0x12d760,0x12d460,0x129490,0x2bda0,0x2be90,0x10f790,0x35e00,0x12d410,
          0x57e30,0x56ef0,0xf6a10,0xf7450,0xf7250,0xf73f0]
void={0x2b9c1:'MinorityWeaponReloadPlayback',0xe7630:'MinorityWeaponAmmoChanged',0x10ba7f:'MinorityWeaponReloadAccepted',
      0x12d69a:'MinorityWeaponReloadVariant',0x12d6a9:'MinorityWeaponReloadStarted',0x12d7d3:'MinorityWeaponReloadCompleted',0x129490:'MinorityWeaponReloadEnded'}
conditional={0xea25d:('MinorityWeaponMagazineEmpty',0xea283),0x12d79d:('MinorityWeaponReloadPose',0x12d7ae),
             0x57e52:('MinorityWeaponKeepSelectedEmpty',0x57e91),0x56f9f:('MinorityWeaponKeepStowedEmpty',0x56fea)}
parts=[]
for address in selected:
    body=re.search(r'X86_FUNC\(__imp__sub_'+f'{address:08X}'+r'\) \{.*?\n\}',sources,re.S)
    assert body,hex(address)
    body=body[0].replace('__imp__sub_','sub_')
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityWeapon[^\n]*\n','',body)
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityShoulderUnarmed[^\n]*\n','',body)
    body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityPcActions[^\n]*\n','',body)
    for at in (0x50102,0x501ac,0x50255,0x50300):
        marker=f'\t// {at:08X} '
        if marker in body:body=body.replace(marker,'\tif(native_hooks){X86_SAVE_FLAGS();MinorityPcActions(ctx,base);X86_LOAD_FLAGS();}\n'+marker)
    assert 'MinorityWeapon' not in body
    for at,name in void.items():
        marker=f'\t// {at:08X} '
        call=f'if(reload_query_hook){name}(ctx,base);' if at==0x10ba7f else f'{name}(ctx,base);'
        if marker in body:body=body.replace(marker,f'\tif(native_hooks){{X86_SAVE_FLAGS();{call}X86_LOAD_FLAGS();}}\n'+marker)
    for at,(name,target) in conditional.items():
        marker=f'\t// {at:08X} '
        if marker in body:body=body.replace(marker,f'\tX86_SAVE_FLAGS();if(native_hooks&&{name}(ctx,base))goto loc_{target:08X};\n'+marker)
    parts.append(body)
# Original2CBA0 caller argument setup, stopping after2B9C0 returns. Loaded resource
# lookup/string allocation precedes this slice and is a controlled fixture boundary.
assert read(0x2b9c0,5).hex()=='51894c2400'
caller=re.search(r'X86_FUNC\(__imp__sub_0002CBA0\) \{.*?\n\}',sources,re.S)[0]
caller=caller[caller.index('\t// 0002CCCF '):caller.index('\t// 0002CCF2 ')]
parts.append('X86_FUNC(NativeReloadPlaybackArgs) {\nX86_LOAD_FLAGS();uint32_t ca=0,cb=0;\n'+caller+'\n}\n')
# Existing-tag pickup starts after the native inventory lookup. New weapon
# construction is not part of retaining an already-owned, empty gun.
pickup=re.search(r'X86_FUNC\(__imp__sub_000E7A80\) \{.*?\n\}',sources,re.S)[0]
pickup=pickup[pickup.index('\t// 000E7ADB '):pickup.index('loc_000E7B0E:')]
parts.append('X86_FUNC(NativeExistingGunPickup) {\nX86_LOAD_FLAGS();uint32_t ca=0,cb=0;\n'+pickup+
             '\nloc_000E7B0E:loc_000E7BEB:CHECK(false);\n}\n')
save=re.search(r'X86_FUNC\(__imp__sub_000382B0\) \{.*?\n\}',sources,re.S)[0]
save=save[save.index('\t// 00038360 '):save.index('loc_00038386:')]
save=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityWeapon[^\n]*\n','',save)
save=save.replace('\t// 00038370 ','\tX86_SAVE_FLAGS();if(native_hooks&&MinorityWeaponSaveEmpty(ctx,base))goto loc_00038372;\n\t// 00038370 ')
if 'loc_00038372:' not in save:save=save.replace('\t// 00038372 ','loc_00038372:\n\t// 00038372 ')
parts.append('X86_FUNC(NativeSaveGun) {\nX86_LOAD_FLAGS();uint32_t ca=0,cb=0;\n'+save+'\nloc_00038386:return;\n}\n')
code='\n'.join(parts)
calls={int(s,16) for s in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code)}
out='// PRIVATE original code; do not distribute.\n'+''.join(f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls|set(selected)))+code
out+='\nvoid LoadAmmoConstants(){\n'
for a,n in [(0x2afb48,4),(0x285a54,4),(0x2b44e4,20),(0x2b44c4,12)]:
    for k in range(0,n,4):out+=f'W(0x{a+k:x},uint32_t(0x{struct.unpack("<I",read(a+k,4))[0]:x}));\n'
out+='}\n'
pad=(root/'assets/pad_xbox.cfg').read_bytes()
assert hashlib.sha256(pad).hexdigest()=='4eb4155ce54c1d05c593e2b9fb2cfe5a321f9074ad49482cb092d1f66dd34355'
assert struct.unpack_from('<III',pad)==(0x50434647,0x3f800000,4)
offset=12;presets=[]
for _ in range(4):
    size=struct.unpack_from('<I',pad,offset)[0];offset+=4+size
    rows=struct.unpack_from('<I',pad,offset)[0];offset+=4;mapping=[0xffffffff]*16
    for _ in range(rows):
        action,button=struct.unpack_from('<II',pad,offset);offset+=8
        assert action<16 and button<=16;mapping[action]=button
    presets.append(mapping)
assert offset==len(pad)
out+='constexpr uint32_t reload_input_presets[4][16]={\n'+''.join('{'+','.join(f'{v}u' for v in row)+'},\n' for row in presets)+'};\n'
(root/'analysis/weapon_magazine_native_fixture.inc').write_text(out)
(root/'analysis/weapon-magazine-native-witness.json').write_text(json.dumps({'xbe_sha256':hashlib.sha256(d).hexdigest(),
    'functions':[hex(a) for a in selected],'controlled_leaves':[hex(a) for a in sorted(calls-set(selected))],
    'seam_bytes':{hex(a):read(a,16).hex() for a in [0x580af,0x580ed,0xea25d,0xe7630,0x10ba7f,0x110d3b,0x10b3e5,0x11963e,0x128c18,0x12d69a,0x12d6a9,0x12d7d3,0x129490,0xea2c0,0xeaa90,
        0x2b9c1,0x2cccf,0x12d79d,0x129bc1,0x12c3de,0x57e52,0x56f9f,0x38370,0xe7adb]}},indent=2)+'\n')
print('PASS original XBE ammo/scheduler/reload extraction:',len(selected),'native functions; controlled leaves',','.join(hex(a) for a in sorted(calls-set(selected))))
