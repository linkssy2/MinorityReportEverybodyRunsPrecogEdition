from pathlib import Path
import re,sys,json,hashlib,struct
sys.path.insert(0,str(Path(__file__).parent))
from check_initializer_seeds import read
pins={0x119b3:'8bcee846bf0100',0x11972:'7546',0x14c23:'e8d8ab0400',0x5f81e:'8b8fdc000000',0x5f827:'8b97d4000000',0x5ebd5:'e8a68e0800'}
for a,h in pins.items():assert read(a,len(bytes.fromhex(h))).hex()==h,(hex(a),read(a,len(bytes.fromhex(h))).hex())
assert struct.unpack('<I',read(0x285b74,4))[0]==0x14b30
assert struct.unpack('<I',read(0x14cb0+8,4))[0]==0x14c11
source='\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
s=re.search(r'X86_FUNC\(__imp__sub_00011910\) \{.*?\n\}',source,re.S)[0].replace('__imp__sub_','sub_')
s=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityRobotCorpsePhysics[^\n]*\n','',s)
s=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityEnemyAmmoDrop[^\n]*\n','',s)
s=s.replace('\t// 000119B3 ','\tif(drop_hook)MinorityEnemyAmmoDrop(ctx,base);\n\t// 000119B3 ')
Path('analysis/ammo_drop_native_fixture.inc').write_text('// PRIVATE original game code.\n'+s)
Path('analysis/ammo-drops-contract.json').write_text(json.dumps(dict(pins={hex(a):h for a,h in pins.items()},corpse_sha256=hashlib.sha256(read(0x11910,0xb5)).hexdigest(),spawn='7C680: native resource/factory creation, four arguments header/name/definition/optional definition',drop='5EF30: powerup dispersion at position, three arguments entity/start/end',ammo='props factory11/kind8 -> 14C11 -> 5F800 -> 2878E4; DC weapon tag and D4 amount; pickup5EBC0 -> E7A80'),indent=2))
print('PASS original first-registration branch, ammo factory/tag/quantity and pickup consumer pins')
