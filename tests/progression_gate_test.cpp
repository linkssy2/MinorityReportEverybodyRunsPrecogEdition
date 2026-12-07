#include "../src/game/progression_gate.cpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <thread>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
using restaurant_gate::Action;
std::vector<uint8_t> guest(0x400000),original;
bool hooks=true;uint32_t denied_page=0;
constexpr uint32_t manager=0x10000,registry=0x14000,stack=0x380000,region=0x180000,entities=0x181000;
uint32_t trigger=0,door_a=0,door_b=0,team=0,actor=0,enemy=0;bool first=true;
std::vector<std::pair<uint32_t,uint32_t>> scripts;
namespace mem{bool IsCommitted(uint32_t page){return page>=0x1000&&page<0x400000&&page!=denied_page;}}
namespace logx{void Write(Level,const char*,...){}}
template<class T>void W(uint32_t a,const T& v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;CHECK(a+sizeof(v)<=guest.size());std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
#include "../analysis/progression_gate_native_fixture.inc"
X86_FUNC(sub_0001D510){auto a=R<std::array<float,3>>(R<uint32_t>(ctx.esp+4));auto b=R<std::array<float,3>>(R<uint32_t>(ctx.esp+8));x87_push(ctx,a[0]*b[0]+a[1]*b[1]+a[2]*b[2]);ctx.esp+=4;}
X86_FUNC(sub_00035C20){ctx.esp+=4;}
X86_FUNC(sub_0008A6B0){W(ctx.ecx,R<std::array<uint32_t,3>>(R<uint32_t>(ctx.esp+4)));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000FFE00){ctx.esp+=4;}
X86_FUNC(sub_000933E0){CHECK(R<uint32_t>(ctx.esp+4)==44);ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_00061C00){scripts.emplace_back(ctx.ecx,R<uint32_t>(ctx.esp+4));ctx.esp+=8;}
X86_FUNC(sub_00102390){ctx.esp+=4;}
X86_FUNC(sub_00102550){ctx.esp+=4;}
X86_FUNC(sub_00102590){ctx.esp+=12;}
X86_FUNC(sub_000D9E20){ctx.esp+=8;}
#define UNREACHED(name) X86_FUNC(name){CHECK(false);}
UNREACHED(sub_00020EB0) UNREACHED(sub_0002D810) UNREACHED(sub_0002D900)
UNREACHED(sub_0004F450) UNREACHED(sub_000604D0) UNREACHED(sub_00062470)
UNREACHED(sub_00063E00) UNREACHED(sub_0007B660) UNREACHED(sub_000AE670) UNREACHED(sub_001855A0)
UNREACHED(sub_000D8970) UNREACHED(sub_000D8BE0) UNREACHED(sub_001871F0)
void x86_icall(X86Context& c,uint8_t* b,uint32_t address){
 switch(address){
  case 0x62380:sub_00062380(c,b);return;case 0x647b0:sub_000647B0(c,b);return;
  case 0x65ff0:sub_00065FF0(c,b);return;case 0x663b0:sub_000663B0(c,b);return;
  case 0x60670:sub_00060670(c,b);return;
  case 0xfff004:c.eax=1;c.esp+=4;return;
  default:std::fprintf(stderr,"unexpected call %X\n",address);CHECK(false);
 }
}
uint32_t Object(unsigned slot,uint32_t vt=0,uint32_t type=0){
 const uint32_t p=0x20000+slot*0x200,h=0x2004+slot*8;
 std::fill(guest.begin()+p,guest.begin()+p+0x200,0);
 W(p,vt);W(p+0x10,h);W(p+0x14,1u);W(p+0x18,type);
 W(manager+0x40+slot*8,p);W(manager+0x44+slot*8,1u);return p;
}
uint32_t Handle(unsigned slot){return R<uint32_t>(0x20000+slot*0x200+0x10);}
void Graph(uint32_t object,std::initializer_list<std::array<uint32_t,3>> events,std::initializer_list<Action> actions){
 W(object+0x1c,uint32_t(events.size()));W(object+0x20,object+0x140);W(object+0x24,uint32_t(actions.size()));W(object+0x28,object+0x180);W<uint8_t>(object+0x2c,1);
 uint32_t a=object+0x140;for(auto e:events){W(a,e);a+=12;}a=object+0x180;for(auto e:actions){W(a,e);a+=8;}
}
uint32_t Entity(unsigned slot,uint32_t owner){
 uint32_t e=0x100000+slot*0x1000,h=0x2000+slot*8;
 std::fill(guest.begin()+e,guest.begin()+e+0x1000,0);
 W(e,0x190000u);W(0x1900a4,0xfff004u);W(e+0x134,h);W(e+0x138,owner);W(e+0x54,e+0x14);
 W(e+0x140,e+0x800);W(e+0x828,1u);W(e+0x808,0x48544733u);W(e+0x13c,e+0x900);W(e+0x154,100.f);
 W(registry+0xa0+slot*8,e);W(registry+0xa4+slot*8,1u);return e;
}
void Setup(bool initial=true,unsigned actor_choice=0){
 guest=original;scripts.clear();denied_page=0;hooks=true;first=initial;X86Context reset{};MinorityRestaurantGateReset(reset,guest.data());
 std::fill(guest.begin()+manager,guest.begin()+registry+0x2100,0);
 W(0x2dc80c,manager);W(0x2db9f8,registry);W(0x2df818,0u);
 W(0x2dafe8,0x1e0000u);W(0x1e017c,1.f/60);
 trigger=Object(initial?93:94,0x287d2c,2);door_a=Object(initial?5:41,0x287d90,23);door_b=Object(initial?4:42,0x287d90,23);team=Object(initial?20:43,0x287a18,20);
 Object(17,0,31);
 for(auto d:{door_a,door_b}){W(d+0x38,0u);W(d+0x3c,4u);W(d+0x34,d+0x100);uint32_t e=Entity(d==door_a?1:2,0);W(d+0x54,R<uint32_t>(e+0x134));}
 const uint32_t da=R<uint32_t>(door_a+0x10),db=R<uint32_t>(door_b+0x10),th=R<uint32_t>(trigger+0x10),tm=R<uint32_t>(team+0x10);
 Graph(team,{{0xff0f,0,3}},{{0xff01,da},{0xff01,db},{0x11,th}});
 if(initial)Graph(trigger,{{0x101,0,2}},{{0xff02,da},{0xff02,db}});
 else Graph(trigger,{{0x100,0,2},{0x101,2,2}},{{0xff01,da},{0xff01,db},{0xff02,da},{0xff02,db}});
 if(!initial)Graph(door_a,{{0x300,0,1},{0xff00,1,1},{0xff02,2,1},{0xff03,3,1}},{{0xff01,da},{0xff0d,0x288cu},{0xff0d,0x2884u},{0x10,th}});
 const std::array<uint32_t,2> spawn=initial?std::array<uint32_t,2>{15,16}:std::array<uint32_t,2>{0,8};
 for(unsigned i=0;i<2;++i){const uint32_t slot=spawn[i],wp=initial?slot-2:(i?9:10);Object(wp);auto s=Object(slot,0,16);
  auto a=Object(350+i,0x2880b8,17);Object(17,0,31);
  Graph(s,{{0x200,0,4}},{{0x600,Handle(wp)},{0x302,Handle(slot)},{0x701,!initial&&!i?tm:Handle(17)},{0x701,!initial&&!i?Handle(17):tm}});
  // Actual native dynamic PSR clone: copied targets are full handles, marker0.
  W(0x192004,44u);W(0x192008,1u);W(0x19200c,4u);W(0x192010,R<std::array<uint8_t,12>>(s+0x140));W(0x19201c,R<std::array<uint8_t,32>>(s+0x180));
  X86Context clone{};clone.ecx=a+0x1c;clone.esp=stack;W(stack+4,0x192000u);W(stack+8,a+0x140);sub_000619D0(clone,guest.data());CHECK(clone.esp==stack+12&&R<uint8_t>(a+0x2c)==0);
  auto e=Entity(10+i,R<uint32_t>(a+0x10));W(a+0x38,R<uint32_t>(e+0x134));
  if(i==actor_choice){actor=a;enemy=e;}
 }
 W(team+0x58,0x1f000u);W<uint16_t>(0x1f00e,2);W<uint8_t>(team+0x5c,1);
 const std::array<float,3> center=initial?std::array<float,3>{-15.0592518f,-2.19171953f,-14.7514706f}:std::array<float,3>{-44.5315628f,-2.19171953f,-14.5851135f};
 W(trigger+0x3c,center);W(trigger+0xf8,std::array<float,3>{10.f,initial?8.f:10.f,4.f});W(trigger+0x118,0x191000u);W(trigger+0x120,4u);
 W(0x191000,std::array<uint32_t,4>{0x48544732,0x48544733,0x48544734,0x48544847});W(trigger+0x128,enemy);
 W(enemy+0x44,center);W(trigger+0x10c,region);W(trigger+0x110,region+4);W(region,region+0x100);W(region+0x104,region+0x200);
 W(region+0x284,std::array<uint32_t,3>{entities,entities+4,entities+4});W(entities,enemy);
 for(unsigned i=0;i<6;++i){std::array<float,4> plane{};unsigned axis=i/2;float sign=i%2?-1.f:1.f;plane[1+axis]=sign;plane[0]=center[axis]*sign+(axis==0?5.f:axis==1?(initial?4.f:5.f):2.f);W(trigger+0x98+i*16,plane);}
}
X86Context Context(uint32_t object){X86Context c{};c.ecx=object;c.esp=stack;c.esi=0x12345678;c.edi=0x24681357;c.ebp=0x31415926;c.ebx=0x27182818;c.fcw=0x27f;W(stack,0xfefefefeu);return c;}
void Notify(uint32_t object,uint32_t event){auto c=Context(object);W(stack+4,event);sub_00061A80(c,guest.data());CHECK(c.esp==stack+8&&c.esi==0x12345678&&c.edi==0x24681357&&c.top==0);}
void Request(uint32_t object,uint32_t event){auto c=Context(0);W(stack+4,R<uint32_t>(object+0x10));W(stack+8,event);W(stack+12,trigger);sub_00062380(c,guest.data());CHECK(c.esp==stack+4&&c.top==0);}
void Update(bool occupied){if(!(R<uint32_t>(trigger+0x14)&1))return;W(region+0x284,std::array<uint32_t,3>{entities,entities+(occupied?4u:0u),entities+4});auto c=Context(trigger);sub_00064EB0(c,guest.data());CHECK(c.esp==stack+4&&c.top==0);}
void Complete(){for(auto d:{door_a,door_b}){unsigned n=0;while(R<uint32_t>(d+0x38)>=2&&n++<8)Notify(d,R<uint32_t>(d+0x38)==3?0xff03:0xff01);CHECK(n<8);}}
void State(uint32_t state){if(R<uint32_t>(door_a+0x38)!=state||R<uint32_t>(door_b+0x38)!=state)std::fprintf(stderr,"states wanted%u actual%u/%u first%d hooks%d occupancy%u scripts%zu\n",state,R<uint32_t>(door_a+0x38),R<uint32_t>(door_b+0x38),first,hooks,R<uint32_t>(trigger+0x38),scripts.size());CHECK(R<uint32_t>(door_a+0x38)==state&&R<uint32_t>(door_b+0x38)==state);}
void NativeScenarios(){
 for(bool initial:{true,false})for(unsigned choice:{0u,1u})for(bool inject:{false,true}){
  Setup(initial,choice);hooks=inject;Update(true);Update(false);State(3);
  Update(true); // New actor arrives while the first close coroutine is active.
  State(3);Complete();State(initial&&!inject?1:0);
  CHECK(R<uint32_t>(trigger+0x38)&1);
  if(inject){Update(false);Complete();State(1);Update(true);Complete();State(0);}
 }
 // Both hallways: pending close must not survive the latest occupied intent.
 for(bool initial:{true,false})for(bool inject:{false,true}){
  Setup(initial);hooks=inject;Update(true);Update(false);Update(true);Update(false);Update(true);Complete();
  State(inject?0:1);CHECK(R<uint32_t>(trigger+0x38)&1);
 }
 for(bool initial:{true,false})for(uint32_t state:{0u,1u,2u,3u})for(uint32_t pending:{0u,1u,2u,3u}){
  Setup(initial);for(auto d:{door_a,door_b}){W(d+0x38,state);W(d+0x3c,pending|4);}
  Notify(trigger,0x100);Complete();State(0);CHECK((R<uint32_t>(door_a+0x3c)&6)==4);
 }
 // Team completion still opens both and disables the occupancy trigger.
 Setup();Update(true);Update(false);auto c=Context(team);W(stack+4,0xff0fu);sub_00062410(c,guest.data());Complete();State(0);CHECK(!(R<uint32_t>(trigger+0x14)&1));
 std::puts("PASS actual native aggregate occupancy, PSR graph, request routing and door FSM: late spawn, both ranged profiles, repeated crossing, every state/pending pair and team completion");
}
void GuardScenarios(){
 for(unsigned bad=0;bad<17;++bad){Setup();for(auto d:{door_a,door_b})W(d+0x38,3u);
  switch(bad){
  case 0:W(manager+0x44+93*8,2u);break;case 1:W(trigger+0x18,3u);break;case 2:W(trigger+0x14,0u);break;
  case 3:W(trigger+0x3c,0.f);break;case 4:W(trigger+0xf8,11.f);break;case 5:W(trigger+0x180,0xff01u);break;
  case 6:W(team+0x180,0xff02u);break;case 7:W<uint8_t>(team+0x5c,0);break;case 8:W<uint16_t>(0x1f00e,0);break;
  case 9:W(enemy+0x138,Handle(93));break;case 10:W(actor+0x38,0u);break;case 11:W<uint8_t>(actor+0x2c,2);break;
  case 12:W(registry+0xa4+10*8,2u);break;case 13:W(enemy+0x154,0.f);break;case 14:W(0x191000,0u);break;
  case 15:W(trigger+0x12c,1u);break;case 16:denied_page=stack-0x2000;break;
  }
  auto c=Context(trigger);c.esp-=4;W(c.esp,trigger);W(c.esp+8,0x100u);auto cpu=c;auto before=guest;
  MinorityRestaurantGateReentry(c,guest.data());CHECK(!std::memcmp(&c,&cpu,sizeof(c))&&guest==before&&scripts.empty());
 }
 Setup();for(auto d:{door_a,door_b})W(d+0x38,3u);auto c=Context(trigger);c.esp-=4;W(c.esp,trigger);W(c.esp+8,0x100u);
 auto cpu=c;auto scratch=R<std::array<uint8_t,0x2000>>(c.esp-0x2000);MinorityRestaurantGateReentry(c,guest.data());
 CHECK(!std::memcmp(&cpu,&c,sizeof(c)));CHECK((scratch==R<std::array<uint8_t,0x2000>>(c.esp-0x2000)));State(3);CHECK((R<uint32_t>(door_a+0x3c)&1)&&scripts.empty());
 std::puts("PASS complete CPU/scratch preservation and strict generation, graph, geometry, owned actor, active team and malformed-input no-op guards");
}
void FinishTeam(){W<uint16_t>(0x1f00e,0);auto c=Context(team);sub_00060060(c,guest.data());CHECK(c.esp==stack+4&&c.top==0);CHECK(!R<uint8_t>(team+0x5c));}
void CompletionScenarios(){
 for(bool inject:{false,true}){
  Setup(false);hooks=inject;Update(true);Update(false);FinishTeam();CHECK(!(R<uint32_t>(trigger+0x14)&1));
  Complete();State(0);CHECK(bool(R<uint32_t>(trigger+0x14)&1)==!inject);
  Update(true);Update(false);Complete();State(inject?0:1);
 }
 for(bool initial:{true,false})for(uint32_t state:{0u,1u,2u,3u})for(uint32_t pending:{0u,1u,2u,3u}){
  Setup(initial);for(auto d:{door_a,door_b}){W(d+0x38,state);W(d+0x3c,pending|4);}
  FinishTeam();Complete();State(0);CHECK(!(R<uint32_t>(trigger+0x14)&1));CHECK((R<uint32_t>(door_a+0x3c)&6)==4);
 }
 for(unsigned variant=0;variant<9;++variant){
  Setup(false);auto c=Context(0);c.esi=0x10;c.edi=door_a;W(stack+0xc,R<uint32_t>(trigger+0x10));
  // Initially empty is not a completion witness.
  W<uint8_t>(team+0x5c,0);W<uint16_t>(0x1f00e,0);CHECK(!MinorityRestaurantGateLateEnable(c,guest.data()));
  W<uint8_t>(team+0x5c,1);FinishTeam();W(stack+0xc,R<uint32_t>(trigger+0x10));
  switch(variant){
   case 0:break;case 1:c.esi=0x11;break;case 2:c.edi=door_b;break;
   case 3:W(stack+0xc,Handle(93));break;case 4:W(0x2dafe8,0x1e1000u);break;
   case 5:W(manager+0x44+43*8,2u);break;case 6:W<uint8_t>(team+0x5c,1);break;
   case 7:{auto cpu=c;auto memory=guest;MinorityRestaurantGateReset(c,guest.data());CHECK(!std::memcmp(&cpu,&c,sizeof(c))&&memory==guest);break;}
   case 8:{auto memory=guest;std::thread other([]{X86Context reset{};MinorityRestaurantGateReset(reset,guest.data());});other.join();CHECK(memory==guest);break;}
  }
  auto cpu=c;auto memory=guest;CHECK(MinorityRestaurantGateLateEnable(c,guest.data())==(variant==0));CHECK(!std::memcmp(&cpu,&c,sizeof(c))&&memory==guest);
 }
 std::puts("PASS actual team completion/late OnClosed enable race, no empty-team inference, every pending-close completion, unrelated event/source/target, world/generation/rearm/reset and cross-thread reset epoch");
}
int main(){
 std::ifstream f("assets/default.xbe",std::ios::binary);std::vector<uint8_t> xbe((std::istreambuf_iterator<char>(f)),{});CHECK(xbe.size()>0x1000);
 auto word=[&](size_t p){uint32_t v;std::memcpy(&v,xbe.data()+p,4);return v;};uint32_t base=word(0x104),n=word(0x11c),sections=word(0x120)-base;
 for(unsigned i=0;i<n;++i){uint32_t p=sections+i*56,va=word(p+4),raw=word(p+12),size=word(p+16);CHECK(va+size<=guest.size()&&raw+size<=xbe.size());std::memcpy(guest.data()+va,xbe.data()+raw,size);}
 original=guest;NativeScenarios();GuardScenarios();CompletionScenarios();
}
