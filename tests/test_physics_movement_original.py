"""Actual native segment/sphere and actor-pair movement contracts; no modeled collision math."""
from pathlib import Path
import hashlib,re,shutil,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from check_initializer_seeds import read
for address,length,digest in [
 (0x1dca0,0x35d,'d543ea0834d81c1d4b01efe647ff2742f86fb10ed7aa73a7af02191e1275ff97'),
 (0x29cf0,0x40,'b2a2c537098135b00f21a8f7544bbcb9f490041af0f5ea7f87cc4e665671f3d5')
]:
 assert hashlib.sha256(read(address,length)).hexdigest()==digest
addresses=[0x1dca0,0x143840,0x143550,0x143660,0x1d470,0x1d3e0,0x29cf0,0x35be0,0x35c20,0x4f450,0x29d60,0x29db0,0x12c00,0x16f80,
 0x1ea40,0x28ef0,0x2ad40,0x1552f0,0x155c10,0x27190,0x17fee0,0x180bd0,0xae820,0x1d860,0x12c90]
sources={}
for file in (ROOT/'generated/game').glob('x86_recomp.*.cpp'):
 text=file.read_text()
 for addr in addresses:
  marker=f'X86_FUNC(__imp__sub_{addr:08X}) {{'
  if marker in text:
   start=text.index(marker);body=text[start:text.index('\n}\n',start)+3].replace('__imp__sub_','sub_')
   if addr==0x1dca0:
    for site,name in [(0x1dcc3,'MinorityRagdollHeroShape'),(0x1dce1,'MinorityRagdollBodyShape'),(0x1de36,'MinorityRagdollImmovable')]:
     if name+'(ctx, base)' not in body:
      body=body.replace(f'\t// {site:08X} ',f'\t{name}(ctx, base);\n\t// {site:08X} ')
    if 'MinorityRagdollCollisionEvent(ctx, base)' not in body:
     body=body.replace('\t// 0001DF63 ','\tif (MinorityRagdollCollisionEvent(ctx, base)) goto loc_0001DFD1;\n\t// 0001DF63 ')
     if 'loc_0001DFD1:' not in body:body=body.replace('\t// 0001DFD1 ','loc_0001DFD1:\n\t// 0001DFD1 ')
   sources[addr]=body
assert len(sources)==len(addresses)
code='\n'.join(sources.values())
calls=set(int(x,16) for x in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',code))
constants=set(int(x,16) for x in re.findall(r'// [0-9A-F]{8} [^\n]*\[(0x[0-9A-F]+)\]',code))
fixture=(ROOT/'tests/physics_movement_test.cpp').read_text()
fixture=fixture.replace('// GENERATED_DECLARATIONS','\n'.join(f'X86_FUNC(sub_{a:08X});' for a in sorted(calls|set(addresses))))
fixture=fixture.replace('// ORIGINAL_CONSTANTS','\n'.join(f'W(0x{a:x},uint32_t(0x{int.from_bytes(read(a,4),"little"):x}));' for a in sorted(constants) if a<0x2d0000))
with tempfile.TemporaryDirectory(prefix='physics-movement-',dir=ROOT/'analysis') as temp:
 cpp,exe=Path(temp)/'movement.cpp',Path(temp)/'movement.exe'
 for omitted in (None,'MinorityRagdollHeroShape','MinorityRagdollBodyShape','MinorityRagdollImmovable','MinorityRagdollCollisionEvent'):
  variant=code
  if omitted:
   call=omitted+'(ctx, base)'
   assert call in variant
   variant=variant.replace(call,('false /* omitted event hook */' if omitted.endswith('CollisionEvent') else '((void)0) /* omitted adapter */'))
  cpp.write_text(fixture+'\n'+variant)
  result=subprocess.run([shutil.which('clang++'),'-std=c++20','-O2','-DNDEBUG','-fuse-ld=lld','-I',str(ROOT/'sdk/runtime'),'-I',str(ROOT/'src'),'-I',str(ROOT/'tests'),str(cpp),'-o',str(exe)],capture_output=True,text=True,timeout=90)
  assert result.returncode==0,result.stdout+result.stderr
  result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
  if omitted:
   assert result.returncode==90 and ('MoveHeroAgainstSphere' in result.stderr or 'events==0' in result.stderr),result.stdout+result.stderr
   print('PASS: omitted '+omitted+' fails its actual-native scoped witness')
  else:
   print(result.stdout,end='');assert result.returncode==0,result.stderr
for path in ('src/game/physics.cpp','config/game.toml','tests/physics_movement_test.cpp','tests/test_physics_movement_original.py'):
 print('SHA256',path,hashlib.sha256((ROOT/path).read_bytes()).hexdigest())
