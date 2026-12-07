#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);uint32_t allocated=0x30000;unsigned random_calls=0;
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
#include "../analysis/reload_pas_native_fixture.inc"
X86_FUNC(sub_000B5F70){++random_calls;ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_001D62A0){CHECK(false);}
X86_FUNC(sub_001F425E){const double divisor=X87_ST(0);x87_pop(ctx);X87_ST(0)=std::fmod(X87_ST(0),divisor);ctx.esp+=4;}
X86_FUNC(sub_001F2F37){CHECK(R<uint32_t>(ctx.esp+4)==0x14);ctx.eax=allocated;allocated+=0x40;ctx.esp+=4;}
X86_FUNC(sub_000C3CF0){CHECK(R<uint32_t>(ctx.ecx)==5);ctx.esp+=4;}
void x86_icall(X86Context&,uint8_t*,uint32_t a){std::fprintf(stderr,"unexpected native dispatch %08X\n",a);CHECK(false);}
void x86_trap(X86Context&,uint32_t pc,const char* why){std::fprintf(stderr,"native trap %08X: %s\n",pc,why);CHECK(false);}
std::string Query(uint32_t tag,bool crouch=false,bool moving=false,bool special=false){
    std::fill(guest.begin(),guest.end(),0);LoadReloadPas();ReloadConstants();allocated=0x30000;random_calls=0;
    constexpr uint32_t hero=0x20000,body=0x22000,database=0x24000,stack=0x40000;
    W(hero+0x130,body);W(body+0xf4,database);W(database+0x10,1u);W(database+0x14,0x100000u);
    X86Context c{};c.esp=stack;c.fcw=0x27f;c.ebx=0x1234;c.esi=0x2345;c.edi=0x3456;c.ebp=0x4567;
    W(stack,0xfffffff0u);W(stack+4,uint32_t(crouch));W(stack+8,uint32_t(moving));W(stack+12,uint32_t(special));
    W(stack+16,0u);W(stack+20,0.f);W(stack+24,hero);W(stack+28,5u);W(stack+32,tag);W(stack+36,0u);
    sub_0012BCD0(c,guest.data());CHECK(c.esp==stack+4&&c.top==0&&c.fcw==0x27f&&c.ebx==0x1234&&c.esi==0x2345&&c.edi==0x3456&&c.ebp==0x4567);
    if(!c.eax)return "<none>";
    const auto index=R<uint16_t>(c.eax);CHECK(index<std::size(ReloadNames));return ReloadNames[index];
}
int main(){
    const char* names[]={"JB_ARMED_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE","JB_ARMED_QUICK_STRAFE_B_RELOAD",
        "JB_ARMED_CRH_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE","JB_ARMED_CRH_STRAFE_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE"};
    for(unsigned flags=0;flags<4;++flags){
        CHECK(Query(0x50435246,flags&2,flags&1)==names[flags]);
        CHECK(Query(0x5347554e,flags&2,flags&1)=="JB_armed_reload_shotgun");
    }
    for(uint32_t tag:{0x4d414348u,0x534d464cu,0x474c4348u,0x534b474cu}){
        const auto original=Query(tag);std::printf("original %08X reload=%s\n",tag,original.c_str());
        CHECK(original=="<none>");
        for(unsigned flags=0;flags<4;++flags)CHECK(Query(0x50435246,flags&2,flags&1)==names[flags]);
    }
    CHECK(Query(0x50435246,false,false,true)=="<none>");
    std::puts("PASS actual12BCD0 native query construction/scoring against138 authored Precrime rows: PCRF four stance combinations, SGUN, unsupported-tag negative controls and manual PCRF substitution; native CPU/callee/x87 contract preserved.");
    std::puts("LIMIT: allocation/query destruction and random source controlled. No animation playback, attachment, rendering or live acceptance in this focused selector test.");
}
