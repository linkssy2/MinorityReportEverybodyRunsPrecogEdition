#include "../src/game/physics.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include <cstdarg>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t entity=0x10000,hero=0x12000,actor=0x14000,box=0x16000,body=0x18000,component=0x1a000,ragdoll=0x1c000;
constexpr uint32_t handle=0x201au,actor_handle=0x2024u,box_handle=0x202cu,stack=0x30000,command=0x34000;
bool enabled=true,native_hook=true,visible=true,allocation=true;
unsigned deaths=0,queued=0,box_requests=0,visibility_calls=0;
uint32_t denied_page=UINT32_MAX;
std::vector<std::string> logs;
template<class T>void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){CHECK(a+sizeof(T)<=guest.size());T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
namespace pc{bool PersistentPhysicsEnabled(){return enabled;}}
namespace mem{bool IsCommitted(uint32_t a){return a>=0x1000&&a<guest.size()&&a!=denied_page;}}
namespace logx{void Write(Level,const char* f,...){char b[2048];va_list a;va_start(a,f);std::vsnprintf(b,sizeof(b),f,a);va_end(a);logs.emplace_back(b);}}
#include "../analysis/window_deathfall_native_fixture.inc"
void x86_icall(X86Context& c,uint8_t* b,uint32_t target){
    if(target==0x6de90)sub_0006DE90(c,b);
    else if(target==0x6d720)sub_0006D720(c,b);
    else {std::fprintf(stderr,"unexpected virtual %08X\n",target);CHECK(false);}
}
X86_FUNC(sub_00035C20){CHECK(ctx.ecx==entity||ctx.ecx==hero||ctx.ecx==0x35000);ctx.esp+=4;}
X86_FUNC(sub_000B49A0){CHECK(R<uint32_t>(ctx.esp+4)==0x18||R<uint32_t>(ctx.esp+4)==0x50);ctx.eax=allocation?command:0;ctx.esp+=12;}
X86_FUNC(sub_000BB630){CHECK(R<uint32_t>(ctx.esp+4)==command||(!allocation&&!R<uint32_t>(ctx.esp+4)));++queued;ctx.esp+=8;}
X86_FUNC(sub_000BB600){CHECK(R<uint32_t>(ctx.esp+4)==command);++queued;ctx.esp+=8;}
X86_FUNC(sub_00062410){CHECK(ctx.ecx==actor&&R<uint32_t>(ctx.esp+4)==0x302);++deaths;ctx.esp+=8;}
X86_FUNC(sub_000BC740){ctx.esp+=4;}
X86_FUNC(sub_0002A540){ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_0003E1D0){ctx.esp+=8;}
X86_FUNC(sub_0019BEB0){ctx.esp+=4;}
X86_FUNC(sub_0019B800){CHECK(R<uint32_t>(R<uint32_t>(ctx.esp+4)+12)==0x40400000);++visibility_calls;ctx.eax=visible;ctx.esp+=8;}
X86_FUNC(sub_000621E0){ctx.eax=0;ctx.esp+=8;}
X86_FUNC(sub_0007B660){CHECK(R<uint32_t>(ctx.esp+4)==actor_handle&&R<uint32_t>(ctx.esp+8)==0x300&&R<uint32_t>(ctx.esp+12)==box_handle);++box_requests;ctx.esp+=16;}
void Setup(){
    std::fill(guest.begin(),guest.end(),0);enabled=native_hook=visible=allocation=true;deaths=queued=box_requests=visibility_calls=0;denied_page=UINT32_MAX;logs.clear();LoadNativeConstants();
    W(0x2df858,0x1000u);W(0x1000,3u);W(0x1010,0x2000u);W(0x2000,0x2896e4u);W(0x200c,3u);
    W(0x2dafe8,0x3000u);W(0x3110,hero);W(0x2dbc08,0x4000u);W(0x4040,0x3000u);
    W(0x2db9f8,0x5000u);W(0x5000+0xa0+3*8,entity);W(0x5000+0xa4+3*8,1u);W(entity+0x134,handle);
    W(0x2dc80c,0x6000u);W(0x6000+0x40+4*8,actor);W(0x6000+0x44+4*8,1u);W(actor,0x2880b8u);W(actor+0x10,actor_handle);
    W(actor+0x14,1u);W(actor+0x18,17u);W(actor+0x38,handle);W(entity+0x138,actor_handle);
    W(0x6000+0x40+5*8,box);W(0x6000+0x44+5*8,1u);W(box,0x287d2cu);W(box+0x10,box_handle);W(box+0x18,2u);W(box+0x38,0x40u);
    W(entity+0x154,30.f);W(entity+0x130,body);W(body+0x30,8u);W(entity+0x144,0x40000000u);
    W(entity+0xb8,component);W(component+4,entity);W(component+0x534,ragdoll);W(ragdoll+0x20,entity);
    W(entity+0x54,entity+0x14);W(hero+0x54,hero+0x14);W(entity+0x44,20.f);
    W(0x2dbd1c,0x35000u);W(0x35054,0x35014u);W(0x2ef36c,0x36000u);W(0x2df818,1u);
}
X86Context C(){X86Context c{};c.esp=stack;c.fcw=0x27f;return c;}
void Kill(){auto c=C();c.ebx=box;c.esi=entity;W(stack+0x20,0xfeedu);NativeDeathfall(c,guest.data());CHECK(c.esp==stack&&c.top==0);CHECK(deaths==1&&box_requests==1);CHECK(R<float>(entity+0x154)==-666.f&&(R<uint32_t>(actor+0x3c)&1));}
void Request(){auto c=C();W(stack,0xf00du);W(stack+4,actor);W(stack+8,0x300u);W(stack+12,box);sub_00062350(c,guest.data());CHECK(c.esp==stack+4&&c.top==0);}
void DeleteCommand(){CHECK(queued==1&&R<uint32_t>(command)==0x2859d8u&&R<uint16_t>(command+0x10)==0x16&&R<uint32_t>(command+0xc)==handle);}
void Cleanup(float dt){auto c=C();c.eax=actor;c.esi=entity;W(stack+8,actor);W(0x317c,dt);NativeCleanup(c,guest.data());CHECK(c.esp==stack&&c.top==0);}
X86Context GuardContext(){auto c=C();c.esi=entity;W(stack+0x10,actor);W(stack+0x80,0x62379u);W(stack+0x84,0x300u);W(stack+0x88,box);return c;}
void Guard(bool wanted){auto c=GuardContext();const auto before=guest;const auto saved=c;CHECK(MinorityWindowDeathfall(c,guest.data())==wanted);CHECK(guest==before&&std::memcmp(&c,&saved,sizeof(c))==0);}
int main(int argc,char**){
    Setup();Kill();if(argc>1)native_hook=false;Request();CHECK(!queued&&(R<uint32_t>(actor+0x3c)&8));
    Cleanup(3.f);CHECK(!queued&&!visibility_calls);Cleanup(.01f);CHECK(!queued&&visibility_calls==1); // visible far body stays
    visible=false;W(entity+0x44,15.f);Cleanup(3.01f);CHECK(!queued); // native distance equality stays
    W(entity+0x44,15.01f);Cleanup(3.01f);DeleteCommand();CHECK(!(R<uint32_t>(actor+0x3c)&8));
    for(unsigned life=0;life<4;++life){Setup();Kill();W(entity+0x144,life==0?0x04000000u:life==1?0x40000000u:0u);W(body+0x30,life==2?0x13u:8u);Guard(true);Request();CHECK(!queued&&(R<uint32_t>(actor+0x3c)&8));}
    Setup();Kill();enabled=false;Request();DeleteCommand();CHECK(!(R<uint32_t>(actor+0x3c)&8));
    Setup();Kill();W(box+0x38,0u);Request();DeleteCommand(); // ordinary/script box deletion remains
    Setup();Kill();W(box,0x287000u);Request();DeleteCommand();
    Setup();Kill();W(0x6000+0x44+5*8,2u);Request();DeleteCommand();
    Setup();Kill();W(0x3110,entity);Request();CHECK(queued==1&&R<uint16_t>(command+0x10)==0x1b&&!(R<uint32_t>(actor+0x3c)&8)); // native hero death remains
    Setup();Kill();allocation=false;enabled=false;Request();CHECK(queued==1); // original failed-allocation path
    for(unsigned i=0;i<14;++i){Setup();Kill();switch(i){
        case 0:W(0x1000,2u);break;case 1:W(0x3110,entity);break;case 2:W(0x5000+0xa4+3*8,2u);break;
        case 3:W(0x6000+0x44+4*8,2u);break;case 4:W(actor,0u);break;case 5:W(actor+0x18,18u);break;
        case 6:W(actor+0x38,0u);break;case 7:W(actor+0x3c,0u);break;case 8:W(entity+0x154,1.f);break;
        case 9:W(entity+0x154,NAN);break;case 10:W(entity+0x144,0u);W(body+0x30,0u);break;case 11:W(component+4,hero);break;
        case 12:W(ragdoll+0x20,hero);break;case 13:denied_page=box;break;}Guard(false);}
    Setup();Kill();const float dead_health=R<float>(entity+0x154);auto c=C();c.ecx=entity;W(stack,0xf00du);sub_0002D900(c,guest.data());CHECK(deaths==1&&R<float>(entity+0x154)==dead_health);
    Setup();Kill();W(entity+0x144,0u);Guard(true); // newly killed native airborne state8 has no task/corpse bit yet
    W(0x37008,3u);W(body+0xc,0x1000u);c=C();c.ecx=0x37000;W(stack,0xf00du);W(stack+4,entity);W(stack+8,body);
    sub_00112940(c,guest.data());CHECK(c.eax==0xffffffffu&&c.esp==stack+12&&R<float>(entity+0x154)==-666.f);
    W(entity+0x154,1.f);c=C();c.ecx=0x37000;sub_00112940(c,guest.data());CHECK(c.eax==0xcu); // original alive recovery remains distinct
    Setup();Kill();W(entity+0x144,0u);W(body+0x30,0xdu);Guard(false); // decimal13 is not native held0x13
    Setup();Kill();for(unsigned i=0;i<160;++i)Guard(true);CHECK(!Tracing()||logs.size()<=128); // bounded diagnostic, no guest/CPU writes
    std::puts("PASS native deathfall death/once-only0302 -> request305; visible/near retention, original3s/offscreen/>15 deletion, immediate fallback, lifecycle and ownership guards; CPU/memory preserved");
}
