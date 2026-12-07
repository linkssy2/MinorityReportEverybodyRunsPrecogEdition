#include "../src/game/ammo_drops.cpp"
#include "cpu/x86_ops.h"
#include <vector>
#include <algorithm>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t hero=0x5000,victim=0x6000,gun=0x7000,registry=0x10000,world=0x20000,manager=0x21000,stack=0x380000;
constexpr uint32_t props=0x30000,controller=0x31000,inventory=0x32000,items=0x33000,weaponprops=0x34000,templates=0x40000,ammo=0x41000,otherammo=0x42000,pickup=0x50000,component=0x51000;
unsigned spawns=0,drops=0;uint32_t selected=0,denied=UINT32_MAX;bool drop_hook=true,creation_fails=false;
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
namespace mem{bool IsCommitted(uint32_t p){return p>=0x1000&&p<0x400000&&p!=denied;}}
namespace logx{void Write(Level,const char*,...){}}
X86_FUNC(sub_00035E00){uint32_t e=0;ammo_drops::Resolve(base,R<uint32_t>(ctx.esp+4),e);ctx.eax=e;ctx.esp+=8;}
X86_FUNC(sub_000B49A0){ctx.eax=0x60000;ctx.esp+=12;}
X86_FUNC(sub_000114C0){W(victim+0x144,R<uint32_t>(victim+0x144)|0x4000000u);ctx.eax=ctx.ecx;ctx.esp+=12;}
X86_FUNC(sub_0002D900){ctx.esp+=4;}
#include "../analysis/ammo_drop_native_fixture.inc"
void x86_icall(X86Context& c,uint8_t*,uint32_t address){
 if(address==0x7c680){
  ++spawns;selected=R<uint32_t>(c.esp+12);CHECK(selected==ammo||selected==otherammo);CHECK(!R<uint32_t>(c.esp+16));
  const uint32_t header=R<uint32_t>(c.esp+4),name=R<uint32_t>(c.esp+8);
  CHECK(R<float>(header+8)==1&&R<float>(header+12)==2&&R<float>(header+16)==3&&R<float>(header+20)==1);
  CHECK(!std::strncmp((char*)guest.data()+name,"PC_AMMO_",8));
  c.eax=creation_fails?0:pickup;W(pickup+0x13c,component);W(component,0x2878e4u);c.esp+=20;
 }else if(address==0x5ef30){
  ++drops;CHECK(c.ecx==component&&R<uint32_t>(c.esp+4)==pickup);
  const auto p=R<uint32_t>(c.esp+8);CHECK(p==R<uint32_t>(c.esp+12));CHECK(R<float>(p)==1&&R<float>(p+4)==2.5f&&R<float>(p+8)==3);
  c.esp+=16;
 }else CHECK(false);
}
void Register(uint32_t e,unsigned slot){W(e+0x134,0x2000u+slot*8);W(registry+0xa0+slot*8,e);W(registry+0xa4+slot*8,1u);}
void Setup(){
 std::fill(guest.begin(),guest.end(),0);spawns=drops=0;selected=0;denied=UINT32_MAX;drop_hook=true;creation_fails=false;
 W(0x2db9f8,registry);W(0x2dafe8,world);W(world+0x110,hero);W(0x2dae7c,manager);W(manager+12,manager+4);Register(hero,1);Register(victim,2);Register(gun,3);
 W(victim+0x130,0x9000u);W(victim+0x140,props);W(props+0x28,2u);W(props+8,0x5043464du);W(victim+0x54,victim+0x14);
 W(victim+0x44,std::array<float,3>{1,2,3});W(victim+0x154,0.f);W(victim+0x13c,controller);
 W(controller+0x14,inventory+4);W(inventory+4,controller+0x18);W(inventory+12,0x2fu);W(inventory+16,items);W(inventory+20,1u);W(items+4,R<uint32_t>(gun+0x134));W(gun+0x140,weaponprops);W(weaponprops+8,0x5347554eu);
 W(0x2daf80,templates);W(templates+4,otherammo+4);W(otherammo+4,ammo+4);
 for(uint32_t p:{ammo,otherammo}){W(p+0x14,11u);W(p+0x28,8u);W(p+0xd4,12);}
 W(ammo+0xdc,0x5347554eu);W(otherammo+0xdc,0x50435246u);
}
void Add(){X86Context c{};c.fcw=0x27f;c.ecx=manager;c.esp=stack;W(stack+4,R<uint32_t>(victim+0x134));W(stack+8,0.f);sub_00011910(c,guest.data());CHECK(c.esp==stack+12);}
int main(){
 Setup();Add();CHECK(spawns==1&&drops==1&&selected==ammo);Add();CHECK(spawns==1&&drops==1);
 Setup();drop_hook=false;Add();CHECK(!spawns);
 Setup();W(props+8,0x424f5431u);W(controller+0x14,controller+0x18);Add();CHECK(drops==1&&selected==otherammo);
 Setup();W(props+8,0x424f5431u);W(victim+0x13c,0u);W(hero+0x13c,controller);Add();CHECK(drops==1&&selected==ammo);
 Setup();creation_fails=true;Add();CHECK(spawns==1&&!drops);Add();CHECK(spawns==1);
 for(unsigned why=0;why<11;++why){Setup();switch(why){
 case 0:W(world+0x110,victim);break;case 1:W(victim+0x154,1.f);break;case 2:W(props+0x28,6u);break;
 case 3:W(controller+0x14,controller+0x18);break;case 4:W(weaponprops+8,0x42424154u);break;
 case 5:W(registry+0xa4+24,2u);break;case 6:W(ammo+0xd4,0);break;case 7:W(ammo+0x14,7u);break;
 case 8:W(ammo+0x28,7u);break;case 9:W(victim+0x44,std::array<float,3>{NAN,0,0});break;
 case 10:W(inventory+20,31u);break;}
 Add();CHECK(!spawns&&!drops);
 }
 Setup();W(victim+0x144,0x4000000u);X86Context c{};c.esi=victim;c.esp=stack;W(stack+4,manager);
 auto cpu=c;auto scratch=R<std::array<uint8_t,0x400>>(stack-0x400);MinorityEnemyAmmoDrop(c,guest.data());
 CHECK((drops==1&&!std::memcmp(&c,&cpu,sizeof(c))&&scratch==R<std::array<uint8_t,0x400>>(stack-0x400)));
 std::puts("PASS native corpse first/repeated registration, matching firearm ammo, robot fallback/owned preference, creation failure,11 exclusions, CPU and scratch preservation");
 std::puts("LIMIT resource allocation, world placement/collision and collection are controlled native-call boundaries; live pickups not verified.");
}
