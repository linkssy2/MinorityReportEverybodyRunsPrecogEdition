"""Execute original capsule generation and positional response, not an append model."""
from pathlib import Path
import re, shutil, subprocess, tempfile, sys
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from check_initializer_seeds import read
import check_physics_contract  # Exact original bytes, hook boundaries and native ABI before extracting code.

addresses = [0x156910,0x143660,0x27210,0x151f60,0x14a620,0x14fc30,
             0x152ce0,0x14cb80,0x1292b0,0x12d220,0x2a540,0x16f90,0x1816a0,0x4f450,0x35c20,
             0x156e00,0x28ef0,0x2ad40,0x29d60,0x29db0,0x29ce0,0x16f80,0x12c90,
             0x1d860,0x2d7d0,0x13b850,0x2a8e0,0x1552f0,0x27190]
sources = {}
for file in (ROOT/'generated/game').glob('x86_recomp.*.cpp'):
    text=file.read_text()
    for addr in addresses:
        marker=f'X86_FUNC(__imp__sub_{addr:08X}) {{'
        if marker in text:
            start=text.index(marker)
            code=text[start:text.index('\n}\n',start)+3].replace('__imp__sub_','sub_')
            if addr==0x156e00 and 'MinorityHeroRagdoll(ctx, base)' not in code:
                code=code.replace('\t// 00156FD1 ', '\tMinorityHeroRagdoll(ctx, base);\n\t// 00156FD1 ')
            if addr==0x156910 and 'MinorityPhysicsGeometry(ctx, base)' not in code:
                code=code.replace('\t// 00156DF1 ', '\tMinorityPhysicsGeometry(ctx, base);\n\t// 00156DF1 ')
            if addr==0x156910 and 'MinorityHeroLowerCap(ctx, base)' not in code:
                code=code.replace('\t// 00156C22 ', '\tif (MinorityHeroLowerCap(ctx, base)) goto loc_00156C2A;\n\t// 00156C22 ')
                code=code.replace('\t// 00156C2A ', 'loc_00156C2A:\n\t// 00156C2A ')
            if addr==0x156910 and 'MinorityAuthoredCapsule(ctx, base)' not in code:
                code=code.replace('\t// 00156AB7 ', '\tMinorityAuthoredCapsule(ctx, base);\n\t// 00156AB7 ')
            sources[addr]=code
assert len(sources)==len(addresses)
allcode='\n'.join(sources.values())
calls=set(int(x,16) for x in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',allcode))
constants=set(int(x,16) for x in re.findall(r'// [0-9A-F]{8} [^\n]*\[(0x[0-9A-F]+)\]',allcode))
fixture=(ROOT/'tests/physics_contact_test.cpp').read_text()
prefix='\n'.join(f'X86_FUNC(sub_{a:08X});' for a in sorted(calls|set(addresses)))
constant_init='\n'.join(f'W(0x{a:x}, uint32_t(0x{int.from_bytes(read(a,4),"little"):x}));' for a in sorted(constants) if a<0x2d0000)
fixture=fixture.replace('// GENERATED_DECLARATIONS',prefix).replace('// ORIGINAL_CONSTANTS',constant_init)
with tempfile.TemporaryDirectory(prefix='physics-contact-',dir=ROOT/'analysis') as temp:
    cpp,exe=Path(temp)/'contact.cpp',Path(temp)/'contact.exe'
    for negative in (None,'missing-cache','lower-cap','authored','armed'):
        code=fixture+'\n'+allcode
        if negative=='missing-cache':
            code=code.replace('MinorityHeroRagdoll(ctx, base);','/* omitted production fallback */')
        elif negative=='lower-cap':
            code=code.replace('MinorityHeroLowerCap(ctx, base)','false /* omitted lower-cap acceptance */')
        elif negative=='authored':
            code=code.replace('MinorityAuthoredCapsule(ctx, base);','/* omitted authored geometry */')
        elif negative=='armed':
            old=(ROOT/'src/game/physics.cpp').read_text()
            marker='if (!(flags&0x40000)) return true;'
            assert old.count(marker)==1
            old=old.replace(marker,'return (flags&0x40000)==0; // original broad exclusion')
            old=old.replace('#include "../common/pc_controls.h"',f'#include "{(ROOT/"src/common/pc_controls.h").as_posix()}"')
            (Path(temp)/'old_physics.cpp').write_text(old)
            code=code.replace('#include "game/physics.cpp"','#include "old_physics.cpp"')
        cpp.write_text(code)
        result=subprocess.run([shutil.which('clang++'),'-std=c++20','-O2','-DNDEBUG','-fuse-ld=lld','-I',str(ROOT/'sdk/runtime'),'-I',str(ROOT/'src'),'-I',str(ROOT/'tests'),str(cpp),'-o',str(exe)],capture_output=True,text=True,timeout=90)
        assert result.returncode==0,result.stdout+result.stderr
        result=subprocess.run([str(exe)]+(['live-resting'] if negative=='lower-cap' else ['authored'] if negative=='authored' else ['armed'] if negative=='armed' else []),capture_output=True,text=True,timeout=30)
        if negative:
            assert result.returncode==90 and ('R(array+0xc)==1' in result.stderr or 'displacement>' in result.stderr),result.stdout+result.stderr
            print('PASS: original armed exclusion negative control rejects its movement case' if negative=='armed'
                  else f'PASS: omitted {negative} hook negative control rejects its movement case')
        else:
            print(result.stdout,end='')
            assert result.returncode==0,result.stderr
            for scenario in ('start-cap','synthetic-limb','live-resting','authored','armed'):
                result=subprocess.run([str(exe),scenario],capture_output=True,text=True,timeout=30)
                print(result.stdout,end='')
                assert result.returncode==0,result.stderr
