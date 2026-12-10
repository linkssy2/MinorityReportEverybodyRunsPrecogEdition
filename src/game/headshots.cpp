#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace headshots {
template<class T> bool Read(uint8_t* base, uint32_t address, T& value) {
    if (!address || address > UINT32_MAX-(sizeof(T)-1)) return false;
    const uint32_t end=address+sizeof(T)-1;
    for (uint32_t page=address&~(mem::kPage-1);;) {
        if (!mem::IsCommitted(page)) return false;
        if (page==(end&~(mem::kPage-1))) break;
        page+=mem::kPage;
    }
    std::memcpy(&value,base+address,sizeof(value));return true;
}
template<class T> bool Field(uint8_t* base,uint32_t object,uint32_t offset,T& value) {
    return object&&object<=UINT32_MAX-offset&&Read(base,object+offset,value);
}
bool Registered(uint8_t* base,uint32_t entity,uint32_t& handle) {
    uint32_t manager=0,actual=0,generation=0;
    if (!Field(base,entity,0x134,handle)||!handle||!Read(base,0x2db9f8,manager)) return false;
    const uint32_t slot=((handle>>3)&0x3ff)*8;
    return Field(base,manager,0xa0+slot,actual)&&actual==entity&&
        Field(base,manager,0xa4+slot,generation)&&generation==(handle>>13);
}
bool Head(uint8_t* base,uint32_t limb,uint32_t target) {
    uint32_t tag=0,flags=0;
    if (limb==target||!Field(base,limb,0x5c,tag)||tag!=1||
        !Field(base,limb,0x144,flags)||(flags&0x100)) return false;
    // Retail 29480 names tag 1 BIP01 HEAD; follow the same parent links as native compounds.
    for (unsigned depth=0;depth<32;++depth) {
        uint32_t link=0,parent=0;
        if (!Field(base,limb,0xc,link)||!Field(base,link,8,parent)||!parent||parent==limb) return false;
        if (parent==target) return true;
        limb=parent;
    }
    return false;
}
struct Scope { uint8_t* base=nullptr;uint32_t stack=0,pairs=0,count=0,hero=0,target=0; };
thread_local Scope scope;
}

void MinorityHeadshotBegin(X86Context& ctx,uint8_t* base) {
    using namespace headshots;
    scope={};uint32_t event=0,limb=0,world=0,hero=0,handle=0,body=0,count=0,target=0;
    float health=0;
    if (!pc::ShoulderCameraEnabled()||ctx.esp<0x18||
        !Read(base,ctx.esp,target)||target!=ctx.edi||!Field(base,ctx.esp,4,count)||!count||count>32||
        !Field(base,ctx.esp,0x160,event)||!Field(base,event,0x24,limb)||!Head(base,limb,target)||
        !Field(base,target,0x130,body)||!body||!Registered(base,target,handle)||
        !Field(base,target,0x154,health)||!std::isfinite(health)||health<=0||
        !Read(base,0x2dafe8,world)||!Field(base,world,0x110,hero)||hero==target||!Registered(base,hero,handle)) return;
    scope={base,ctx.esp,ctx.ebx,count,handle,target};
}

void MinorityHeadshotDamage(X86Context& ctx,uint8_t* base) {
    using namespace headshots;
    uint32_t packet=0,vtable=0,source=0;uint8_t type=0;float damage=0;
    if (scope.base!=base||ctx.esp!=scope.stack-0x18||ctx.ebx!=scope.pairs||ctx.ebp>=scope.count||
        !Field(base,scope.pairs,ctx.ebp*8,packet)||packet!=ctx.edi||
        !Read(base,packet,vtable)||vtable!=0x288098||!Field(base,packet,0x1e,type)||type!=2||
        !Field(base,packet,0x14,source)||source!=scope.hero||
        !Field(base,ctx.esp,0xc,damage)||!std::isfinite(damage)||damage<=0||!std::isfinite(damage*2)) return;
    damage*=2;
    std::memcpy(base+ctx.esp+0xc,&damage,sizeof(damage));
    static const bool trace=[] { const char* s=diag::Environment("MR_CAMERA_TRACE");return s&&!std::strcmp(s,"1"); }();
    static unsigned rows=0;
    if (trace&&rows++<32) LOGR("CAMERA event=headshot target=%08X source=%08X damage=%.4f multiplier=2",scope.target,source,damage);
}

void MinorityHeadshotEnd(X86Context&,uint8_t*) { headshots::scope={}; }
