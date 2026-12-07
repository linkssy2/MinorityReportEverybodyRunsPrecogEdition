// Execute original title state transitions and original later-hallway PSRs.
#include "cpu/x86_ops.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t door_a=0x5000,door_b=0x6000,team=0x7000,trigger=0x8000,team_data=0x9000;
bool occupied=false;
std::array<unsigned,2> starts_open{},starts_close{};
std::array<int,2> motion{};
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T=uint32_t>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
uint32_t H(uint32_t index){return 0x2004+index*8;}
uint32_t Object(uint32_t h){if(h==H(41))return door_a;if(h==H(42))return door_b;if(h==H(43))return team;if(h==H(94))return trigger;return 0;}
#include "../analysis/door_fsm_data_fixture.inc"
#include "../analysis/door_fsm_native_fixture.inc"
X86_FUNC(sub_00031070){ctx.eax=Object(R(ctx.esp+4));ctx.esp+=8;}
X86_FUNC(sub_00035E00){ctx.eax=0x22000;ctx.esp+=8;}
X86_FUNC(sub_000D9E20){ctx.esp+=8;}
X86_FUNC(sub_000933E0){CHECK(R(ctx.esp+4)<256);ctx.eax=0x32000;ctx.esp+=8;}
X86_FUNC(sub_000650A0){ctx.eax=occupied;ctx.esp+=4;}
X86_FUNC(sub_00061C00){
 const uint32_t event=R(ctx.esp+4);const unsigned i=ctx.ecx==door_a?0:1;
 CHECK(ctx.ecx==door_a||ctx.ecx==door_b);
 if(event==0xff00||event==0xff02){CHECK(motion[i]==0);motion[i]=event==0xff00?1:-1;if(motion[i]>0)++starts_open[i];else++starts_close[i];}
 ctx.esp+=8;
}
void x86_icall(X86Context& c,uint8_t* b,uint32_t a){
 if(a==0x647b0)sub_000647B0(c,b);else if(a==0x65ff0)sub_00065FF0(c,b);
 else if(a==0x663b0)sub_000663B0(c,b);else if(a==0x60670)sub_00060670(c,b);
 else{std::fprintf(stderr,"unexpected icall %08X\n",a);CHECK(false);}
}
X86Context Context(uint32_t object){X86Context c{};c.esp=0x18000;c.ecx=object;c.fcw=0x27f;W(c.esp,0xfffffff0u);return c;}
void Request(uint32_t object,uint32_t event,uint32_t source){auto c=Context(0);W(c.esp+4,object);W(c.esp+8,event);W(c.esp+12,source);sub_00062350(c,guest.data());CHECK(c.esp==0x18004);}
void Notify(uint32_t object,uint32_t event){auto c=Context(object);W(c.esp+4,event);sub_00061A80(c,guest.data());CHECK(c.esp==0x18008);}
void Update(bool value){occupied=value;if(!(R(trigger+0x14)&1))return;auto c=Context(trigger);sub_00064EB0(c,guest.data());CHECK(c.esp==0x18004);}
void Finish(unsigned i){CHECK(motion[i]!=0);const int previous=motion[i];motion[i]=0;Notify(i?door_b:door_a,previous>0?0xff01:0xff03);}
template<size_t N>void Graph(uint32_t object,const uint8_t(&bytes)[N],unsigned events,unsigned actions,uint32_t storage){
 CHECK(N==events*12+actions*8);std::memcpy(guest.data()+storage,bytes,N);
 for(unsigned i=0;i<actions;++i){const uint32_t a=storage+events*12+i*8+4;W(a,H(R(a)));}
 W(object+0x1c,events);W(object+0x20,storage);W(object+0x24,actions);W(object+0x28,storage+events*12);W<uint8_t>(object+0x2c,1);
}
void Setup(){
 std::fill(guest.begin(),guest.end(),0);NativeData();occupied=true;starts_open={};starts_close={};motion={};
 for(auto d:{door_a,door_b}){W(d,0x287d90u);W(d+0x14,1u);W(d+0x18,23u);W(d+0x38,0u);W(d+0x34,1u);W(d+0x54,0x2008u);}
 W(door_a+0x10,H(41));W(door_b+0x10,H(42));W(team,0x287a18u);W(team+0x10,H(43));W(team+0x14,1u);W(team+0x18,20u);W(team+0x58,team_data);W<uint8_t>(team+0x5c,1);W<uint16_t>(team_data+0xe,2);
 W(trigger,0x287d2cu);W(trigger+0x10,H(94));W(trigger+0x14,1u);W(trigger+0x18,2u);W(trigger+0x38,1u);
 W(0x2dafe8,0x25000u);W(0x2517c,1.f/60);
 Graph(door_a,psr_41,events_41,actions_41,0xa000);Graph(door_b,psr_42,events_42,actions_42,0xa100);Graph(team,psr_43,events_43,actions_43,0xa200);Graph(trigger,psr_94,events_94,actions_94,0xa300);
}
void State(unsigned s,unsigned pending){for(auto d:{door_a,door_b}){CHECK(R(d+0x38)==s);CHECK((R(d+0x3c)&3)==pending);}}
void RepeatedEntries(){
 Setup();Update(false);State(3,0);CHECK(starts_close[0]==1&&starts_open[0]==0);
 Update(true);State(3,1);Update(false);State(3,3);Update(true);State(3,3);CHECK(R(trigger+0x38)&1);
 Finish(0);Finish(1);State(2,2);CHECK(R(trigger+0x14)&1);CHECK(R(trigger+0x38)&1);
 Finish(0);Finish(1);State(3,0);Finish(0);Finish(1);State(1,0);
 CHECK(starts_open[0]==1&&starts_close[0]==2);const auto starts=starts_open;Update(true);CHECK(starts_open==starts);State(1,0);
 std::puts("REPRODUCED original later gate: Exit/Enter/Exit/Enter ends closed while occupied; no overlapping motion starts");
}
void TeamCompletion(){
 Setup();Update(false);State(3,0);W<uint16_t>(team_data+0xe,0);
 auto c=Context(team);sub_00060060(c,guest.data());CHECK(c.esp==0x18004);CHECK(!R<uint8_t>(team+0x5c));CHECK(!(R(trigger+0x14)&1));State(3,1);
 Finish(0);CHECK(R(trigger+0x14)&1);Finish(1);State(2,0);Finish(0);Finish(1);State(0,0);
 // Eligibility/region occupancy changes are controlled; this does not assert corpse eligibility.
 Update(true);CHECK(R(trigger+0x38)&1);Update(false);State(3,0);Finish(0);Finish(1);State(1,0);
 c=Context(team);sub_00060060(c,guest.data());CHECK(!R<uint8_t>(team+0x5c));State(1,0);
 std::puts("REPRODUCED original later gate: team completion disables trigger; late FF03 re-enables it; later occupancy exit recloses with no new completion");
}
void DynamicPsrMarker(){
 Setup();constexpr uint32_t raw=0x30000,temp=0x31000,actor=0x33000;
 W(raw,0x5f525350u);W(raw+4,unsigned(sizeof(psr_15)));W(raw+8,events_15);W(raw+12,actions_15);
 std::memcpy(guest.data()+raw+16,psr_15,sizeof(psr_15));
 // Seed the resolved handles observed in live OnSpawn dispatch; this tests clone preservation, not full spawner relocation.
 for(unsigned i=0;i<actions_15;++i){uint32_t a=raw+16+events_15*12+i*8+4;W(a,H(R(a)));}
 auto c=Context(temp);W(c.esp+4,raw);W(c.esp+8,0x34000u);sub_000619D0(c,guest.data());CHECK(c.esp==0x1800c&&c.eax==temp);
 CHECK(R<uint8_t>(temp+0x10)==0);c.ebx=actor;native_actor_psr_copy(c,guest.data());
 CHECK(R<uint8_t>(actor+0x2c)==0);CHECK(R(actor+0x1c)==1);CHECK(R(actor+0x24)==4);
 CHECK(std::memcmp(guest.data()+R(actor+0x20),guest.data()+raw+16,sizeof(psr_15))==0);
 std::puts("REPRODUCED original late actor PSR clone/copy: exact resolved action contents survive while actor+2C marker remains0");
}
int main(){RepeatedEntries();TeamCompletion();DynamicPsrMarker();std::puts("PASS original door/trigger/team FSM witnesses; no live-cause or corpse eligibility claim");}
