#include "../src/game/headshots.cpp"
#include "cpu/x86_ops.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} } while(0)
std::vector<uint8_t> guest(0x400000);
bool enabled=true,native_hooks=true;uint32_t denied=UINT32_MAX;unsigned deaths=0,reevaluations=0,logs=0;
constexpr uint32_t hero=0x5000,target=0x6000,head=0x7000,packet=0x8000,event=0x9000,frame=0x18000;
constexpr uint32_t registry=0x30000,pas=0x32000,reaction=0x33000,world=0x40000;
template<class T>void W(uint32_t a,T value){std::memcpy(guest.data()+a,&value,sizeof(value));}
template<class T>T R(uint32_t a){T value;std::memcpy(&value,guest.data()+a,sizeof(value));return value;}
namespace mem{bool IsCommitted(uint32_t a){return a>=0x1000&&a<0x400000&&a!=denied;}}
namespace pc{bool ShoulderCameraEnabled(){return enabled;}}
namespace logx{void Write(Level,const char*,...){++logs;}}
#include "../analysis/headshots_native_fixture.inc"
X86_FUNC(sub_0002D900){CHECK(ctx.ecx==target);++deaths;ctx.esp+=4;}
X86_FUNC(sub_000BE6B0){++reevaluations;ctx.eax=1;ctx.esp+=24;}
X86_FUNC(sub_00017A50){x87_push(ctx,1.0);ctx.esp+=4;}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t address){CHECK(address==0x17020);sub_00017020(ctx,base);}
X86Context Context(){X86Context c{};c.esp=frame;c.fcw=0x27f;return c;}
void Register(uint32_t entity,unsigned slot){W(entity+0x134,0x2000u+slot*8);W(registry+0xa0+slot*8,entity);W(registry+0xa4+slot*8,1u);}
void Setup(){
 std::fill(guest.begin(),guest.end(),0);enabled=native_hooks=true;denied=UINT32_MAX;deaths=reevaluations=0;headshots::scope={};LoadNativeConstants();
 W(0x2dafe8,world);W(world+0x110,hero);W(0x2db9f8,registry);Register(hero,1);Register(target,2);
 W(target+0x130,0xa000u);W(target+0x154,100.f);W(target+0x140,0xa400u);W(0xa428,2u);
 W(head+0xc,0xb000u);W(0xb008,target);W(event+0x24,head);
 auto c=Context();c.ecx=head;W(c.esp+4,0x29c354u);sub_00029480(c,guest.data());CHECK(R<uint32_t>(head+0x5c)==1);
 c=Context();c.ecx=packet;W(c.esp+4,2u);W(c.esp+8,10.f);W(c.esp+12,R<uint32_t>(hero+0x134));W(c.esp+16,0u);sub_000C5250(c,guest.data());W(packet,0x288098u);W(0x2880a0,0x17020u);
 W(reaction,pas);W(reaction+8,0x34000u);W(pas+0xc,2u);W(pas+0x10,0x35000u);W(pas+0x1c,0x36000u);
 W(0x35004,0x29u);W(0x35014,0x33u);W(0x34000,uint16_t(0));W(0x34002,uint16_t(0));
 W(0x36000,0x37000u);W(0x36004,0x37100u);W(0x3700c,0x37200u);W(0x3710c,0x37300u);W(0x37200,1.f);W(0x37300,0.f);
 W(frame+0x10,1u);W(frame+0x28,packet);W(frame+0x2c,reaction);W(frame+0x158,event);W(frame+0x24,0xc000u);
}
float Hit(){auto c=Context();c.edi=target;sub_000C39DE(c,guest.data());CHECK(c.esp==frame);CHECK(!headshots::scope.base);return 100-R<float>(target+0x154);}
bool Near(float a,float b){return std::abs(a-b)<.0001f;}
void Damage(){
 Setup();CHECK(Near(Hit(),20));
 Setup();native_hooks=false;CHECK(Near(Hit(),10));
 Setup();W(head+0x5c,4u);CHECK(Near(Hit(),10));
 Setup();W(0x37200,.5f);CHECK(Near(Hit(),10));
 Setup();W(0x37300,25.f);CHECK(Near(Hit(),0));
 Setup();W(target+0x144,0x400u);CHECK(Near(Hit(),0));
 for(uint32_t shield:{15u,25u}){
  Setup();W(target+0x13c,0xa800u);W(0xa810,0x2000000u);W(0xa814,0xc804u);W(0xc804,0xa818u);
  W(0xc80c,0x79u);W(0xc810,shield);W(0xc818,target);
  CHECK(Near(Hit(),shield==15?5.f:0.f));CHECK(R<uint32_t>(0xc810)==(shield==15?0u:5u));
 }
 Setup();W(target+0x154,15.f);Hit();CHECK(Near(R<float>(target+0x154),-5));CHECK(deaths==1&&reevaluations==1);
 Setup();W(frame+0x10,2u);W(frame+0x30,packet);W(frame+0x34,reaction);CHECK(Near(Hit(),40));
 CHECK(Near(R<float>(packet+0x18),10));
}
void Exclusions(){
 for(unsigned i=0;i<14;++i){Setup();switch(i){
  case 0:enabled=false;break;
  case 1:W(head+0x144,0x100u);break;
  case 2:W(0xb008,head);break;
  case 3:W(0xb008,hero);break;
  case 4:W(event+0x24,0u);break;
  case 5:W(packet+0x14,0x2018u);break;
  case 6:W(packet+0x1e,uint8_t(0));break;
  case 7:W(packet,0x2880b0u);W(0x2880b8,0x17020u);break;
  case 8:W(registry+0xa4+16,2u);break;
  case 9:W(target+0x130,0u);break;
  case 10:W(event+0x24,target);W(target+0x5c,1u);break;
  case 11:denied=head;break;
  case 12:W(world+0x110,target);break;
  case 13:W(head+0x5c,43u);break;
 }CHECK(Near(Hit(),10));}
 Setup();W(target+0x154,0.f);Hit();CHECK(Near(R<float>(target+0x154),0));
}
void ScopeSafety(){
 Setup();auto c=Context();c.esp=frame-8;c.edi=target;c.ebx=frame+0x28;W(c.esp,target);W(c.esp+4,1u);
 const auto before=c;const auto memory=guest;MinorityHeadshotBegin(c,guest.data());CHECK(!std::memcmp(&before,&c,sizeof(c)));CHECK(guest==memory);CHECK(headshots::scope.base);
 c.esp-=0x18;c.edi=packet;c.ebp=0;W(c.esp+0xc,10.f);const auto saved=c;
 MinorityHeadshotDamage(c,guest.data());CHECK(!std::memcmp(&saved,&c,sizeof(c)));CHECK(Near(R<float>(c.esp+0xc),20));
 MinorityHeadshotEnd(c,guest.data());W(c.esp+0xc,10.f);MinorityHeadshotDamage(c,guest.data());CHECK(Near(R<float>(c.esp+0xc),10));
 c.esp=frame-8;c.edi=target;MinorityHeadshotBegin(c,guest.data());c.esp-=0x14;c.edi=packet;W(c.esp+0xc,10.f);MinorityHeadshotDamage(c,guest.data());CHECK(Near(R<float>(c.esp+0xc),10));
}
int main(){Damage();Exclusions();ScopeSafety();std::puts("PASS: native head semantic, projectile damage/resistance/health/death pipeline, body/native/foreign-source exclusions and scoped CPU preservation");}
