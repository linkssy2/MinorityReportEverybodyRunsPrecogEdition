"""Original group recount/unlink/event code with retained dead entity handles."""
from pathlib import Path
import runpy, shutil, subprocess, tempfile, tomllib

ROOT=Path(__file__).resolve().parents[1]
def original(unit,address):
    s=(ROOT/f'generated/game/x86_recomp.{unit}.cpp').read_text()
    a=s.index(f'X86_FUNC(__imp__sub_{address:08X}) {{')
    return s[a:s.index('\n}\n',a)+3].replace('__imp__sub_','sub_')

audit=runpy.run_path(str(ROOT/'tools/verify_ambient_occlusion.py'))
assert audit['read'](0xd8da4,9)==bytes.fromhex('e857d0f5ff85c0740a')
assert b'OnAllMembersDead' in audit['read'](0x29f14c,20)
config=tomllib.loads((ROOT/'config/game.toml').read_text(encoding='utf-8-sig'))
assert {'at':0xd8da9,'call':'MinorityPersistentCorpseGroupMember'} in config['hook']
count=original(20,0xd8d60)
if 'MinorityPersistentCorpseGroupMember(ctx, base)' not in count:
    count=count.replace('\t// 000D8DA9 ', '\tMinorityPersistentCorpseGroupMember(ctx, base);\n\t// 000D8DA9 ')
event=original(8,0x60060)
source=r'''
#define main existing_physics_checks
#include "tests/physics_test.cpp"
#undef main
static bool hooks=true;
static unsigned freed=0,emitted=0;
X86_FUNC(sub_000D8D60);
X86_FUNC(sub_001C9F70);
void sub_00035E00(X86Context& c,uint8_t* base){
 uint32_t h=X86_MEM32(c.esp+4),m=X86_MEM32(0x2db9f8),s=((h>>3)&0x3ff)*8;
 c.eax=X86_MEM32(m+0xa4+s)==(h>>13)?X86_MEM32(m+0xa0+s):0;c.esp+=8;
}
void sub_000B4920(X86Context& c,uint8_t*){++freed;c.esp+=8;}
void sub_000D9E20(X86Context& c,uint8_t* b){
 // Group AI/formation updates are outside this fixture; execute actual recount.
 sub_000D8D60(c,b);c.esp+=4;
}
void MinorityRestaurantGateCompleted(X86Context&,uint8_t*){}
void sub_00061A80(X86Context& c,uint8_t* base){CHECK(X86_MEM32(c.esp+4)==0xff0f);++emitted;c.esp+=8;}
'''+original(46,0x1c9f70)+count.replace('MinorityPersistentCorpseGroupMember(ctx, base);','if(hooks) MinorityPersistentCorpseGroupMember(ctx, base);')+event+r'''
constexpr uint32_t group=0x20000,node=0x21000,second=0x22000,actor_group=0x23000;
void Arrange(bool dead){
 Setup();freed=emitted=0;hooks=true;ctx.eax=entity;
 W(group+0x48,node);W(group+0x4c,0u);W(group+0x50,second);
 W(node,second);W(node+4,group+0x48);W(node+8,handle);
 W(second,group+0x4c);W(second+4,node);W(second+8,handle+8);
 W(0x5000+0xa0+8*8,0x18000u);W(0x5000+0xa4+8*8,23u);
 W(0x18000+0x134,handle+8);W(0x18000+0x144,dead?0x04000000u:0u);
 W(0x18000+0x130,0x19000u);W(0x19000+0x130,0x20u);
 W(actor_group+0x58,group);W(actor_group+0x5c,uint8_t(1));
}
void Update(){ctx.ecx=actor_group;ctx.esp=0x30000;W(ctx.esp,0xfffffff0u);sub_00060060(ctx,guest.data());CHECK(ctx.esp==0x30004);}
int main(){
 // Direct guards: this hook changes only the lookup result, never corpse data.
 for(unsigned bad=0;bad<9;++bad){Arrange(false);ctx.edi=node;
  if(bad==1)enabled=false;if(bad==2)W(entity+0x144,0u);
  if(bad==3)W(body+0x130,0u);if(bad==4)W(node+8,handle+8);
  if(bad==5)W(0x3110,entity);if(bad==6)W(0x5000+0xa4+7*8,24u);
  if(bad==7)denied_page=entity;if(bad==8)W(0x200c,2u);
  auto memory=guest;auto cpu=ctx;MinorityPersistentCorpseGroupMember(ctx,guest.data());
  CHECK(ctx.eax==(bad?entity:0));cpu.eax=ctx.eax;CHECK(!memcmp(&cpu,&ctx,sizeof(ctx)));CHECK(memory==guest);
 }
 Arrange(true);hooks=false;Update();CHECK(*reinterpret_cast<uint16_t*>(guest.data()+group+0xe)==2&&emitted==0&&freed==0);
 Arrange(true);enabled=false;Update();CHECK(*reinterpret_cast<uint16_t*>(guest.data()+group+0xe)==2&&emitted==0);
 Arrange(false);Update();CHECK(*reinterpret_cast<uint16_t*>(guest.data()+group+0xe)==1&&emitted==0&&freed==1);
 W(0x18000+0x144,0x04000000u);Update();CHECK(*reinterpret_cast<uint16_t*>(guest.data()+group+0xe)==0&&emitted==1&&freed==2);
 Update();CHECK(emitted==1&&freed==2); // no repeated completion or double free
 CHECK(*reinterpret_cast<uint32_t*>(guest.data()+0x5000+0xa0+7*8)==entity);
 CHECK(*reinterpret_cast<uint32_t*>(guest.data()+entity+0x130)==body); // ragdoll survives
 puts("PASS original group recount/unlink/completion: retained corpses excluded, living member blocks, event once, bodies preserved, disabled parity and guards");
}
'''
with tempfile.TemporaryDirectory(dir=ROOT/'out',prefix='corpse-groups-') as tmp:
    cpp=Path(tmp)/'test.cpp';exe=cpp.with_suffix('.exe');cpp.write_text(source)
    r=subprocess.run([shutil.which('clang++'),'-std=c++20','-O1','-fuse-ld=lld','-I'+str(ROOT),'-I'+str(ROOT/'sdk/runtime'),'-I'+str(ROOT/'src'),str(cpp),'-o',str(exe)],capture_output=True,text=True)
    assert r.returncode==0,r.stdout+r.stderr
    r=subprocess.run([str(exe)],capture_output=True,text=True)
    assert r.returncode==0,r.stdout+r.stderr
    print(r.stdout)
