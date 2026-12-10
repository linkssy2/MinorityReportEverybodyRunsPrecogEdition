// Manual firearm targeting shares the same explicit lock as melee. Native weapons
// still own firing, ammunition, reloads, goal storage and final aiming commands.
#include "shoulder_lock.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <limits>

bool MinorityShoulderLockVisibleFrom(X86Context&,uint8_t*,uint32_t,uint32_t,uint32_t);

namespace shoulder_lock_aim {
struct Vector { float x,y,z; };
template<class T> bool Read(uint8_t* base,uint32_t a,T& value) {
    if(!a||a>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t end=a+sizeof(T)-1;
    for(uint32_t page=a&~(mem::kPage-1);;page+=mem::kPage){
        if(!mem::IsCommitted(page))return false;
        if(page==(end&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+a,sizeof(value));return true;
}
template<class T> bool Field(uint8_t* base,uint32_t a,uint32_t offset,T& value) {
    return a&&a<=UINT32_MAX-offset&&Read(base,a+offset,value);
}
template<class T> void Write(uint8_t* base,uint32_t a,const T& value){std::memcpy(base+a,&value,sizeof(value));}
bool Position(uint8_t* base,uint32_t entity,Vector& p) {
    uint32_t matrix=0;return Field(base,entity,0x54,matrix)&&Field(base,matrix,0x30,p)&&
        std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);
}
bool Target(uint8_t* base,uint32_t hero,uint32_t handle,uint32_t& entity) {
    uint32_t registry=0,generation=0,current=0,flags=0,body=0,index=0;float hp=0;Vector p{};
    const uint32_t slot=((handle>>3)&0x3ff)*8;
    return handle&&Read(base,0x2db9f8,registry)&&Field(base,registry,0xa0+slot,entity)&&entity!=hero&&
        Field(base,registry,0xa4+slot,generation)&&generation==(handle>>13)&&
        Field(base,entity,0x134,current)&&current==handle&&Field(base,entity,0x130,body)&&body&&
        Field(base,body,0x30,index)&&index<0x2e&&Field(base,entity,0x144,flags)&&(flags&0x800000)&&
        !(flags&0x8000000)&&Field(base,entity,0x154,hp)&&std::isfinite(hp)&&hp>0&&Position(base,entity,p);
}
struct Scope {
    uint8_t* base=nullptr;uint32_t low=0,high=0;MinorityLockView view{};
    uint32_t list=0;double nearest=std::numeric_limits<double>::infinity();
};
thread_local Scope scope;
bool Scoped(const X86Context& c,uint8_t* base){return scope.base==base&&c.esp>=scope.low&&c.esp<scope.high;}
bool InRange(uint8_t* base,uint32_t hero,uint32_t target,double& distance) {
    Vector a{},b{};uint32_t tuning=0;float range=0;
    if(!Position(base,hero,a)||!Position(base,target,b)||!Field(base,hero,0x140,tuning)||
       !Field(base,tuning,0x110,range)||!std::isfinite(range)||range<0)return false;
    distance=std::hypot(double(b.x)-a.x,double(b.y)-a.y,double(b.z)-a.z);
    return std::isfinite(distance)&&distance<double(range)+1.0;
}
uint32_t RegistryList(uint8_t* base,uint32_t top,const MinorityLockView& view) {
    const uint32_t list=top-0x17f0,nodes=top-0x4800,sentinel=list+4;uint32_t registry=0,count=0;
    if(!Read(base,0x2db9f8,registry))return 0;
    for(uint32_t slot=0;slot<1024;++slot){
        uint32_t entity=0,handle=0,resolved=0;
        if(!Field(base,registry,0xa0+slot*8,entity)||!Field(base,entity,0x134,handle)||
           ((handle>>3)&0x3ff)!=slot||!Target(base,view.hero,handle,resolved)||resolved!=entity||
           (view.mode==MinorityLockMode::Locked&&handle!=view.target))continue;
        const uint32_t node=nodes+count*12;
        Write(base,node,sentinel);Write(base,node+4,count?node-12:list);Write(base,node+8,handle);
        if(count)Write(base,node-12,node);++count;
    }
    Write(base,list,count?nodes:sentinel);Write(base,sentinel,0u);Write(base,list+8,count?nodes+(count-1)*12:list);
    return list;
}
uint32_t Call(const X86Context& original,uint8_t* base,uint32_t top,uint32_t address,uint32_t ecx,
              std::initializer_list<uint32_t> args) {
    auto call=original;call.ecx=ecx;call.esp=top-uint32_t((args.size()+1)*4);
    Write(base,call.esp,0xfffffff0u);uint32_t offset=4;
    for(uint32_t value:args){Write(base,call.esp+offset,value);offset+=4;}
    x86_icall(call,base,address);return call.eax;
}
uint32_t Goal(const X86Context& c,uint8_t* base,uint32_t top,uint32_t controller,uint32_t type) {
    return Call(c,base,top,0xf7ba0,controller+4,{type});
}
void Clear(const X86Context& c,uint8_t* base,uint32_t top,uint32_t controller,uint32_t type) {
    Call(c,base,top,0x11270,controller+4,{type});
}
bool GoalTarget(uint8_t* base,uint32_t goal,uint32_t hero,uint32_t& handle,uint32_t& entity) {
    uint32_t type=~0u,table=0;
    return Read(base,goal,table)&&table==0x287780&&Field(base,goal,12,type)&&type==0&&
        Field(base,goal,0x10,handle)&&Target(base,hero,handle,entity);
}
void Trace(uint32_t hero,MinorityLockMode mode,uint32_t target) {
    static const bool enabled=[] {const char* s=diag::Environment("MR_CAMERA_TRACE");return s&&!std::strcmp(s,"1");}();
    static unsigned rows=0;if(!enabled)return;const unsigned n=rows++;
    if(n<3||(n<7200&&n%120==0))LOGR("CAMERA event=manual_firearm hero=%08X mode=%u target=%08X",hero,unsigned(mode),target);
}
}

bool MinorityShoulderLockFirearm(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock_aim;
    uint32_t hero=0,controller=0;MinorityLockView view{};
    if(scope.base||!Field(base,ctx.esp,0x30,hero)||!Field(base,ctx.esp,0x14,controller)||
        !MinorityShoulderLockView(base,hero,controller,view)||view.mode==MinorityLockMode::Native)return false;
    std::array<uint8_t,0x6000> scratch{};
    if(ctx.esp<scratch.size()||!Read(base,ctx.esp-uint32_t(scratch.size()),scratch))return false;
    const uint32_t top=ctx.esp-0x80,vector=ctx.esp-0x40;
    scope={base,ctx.esp-uint32_t(scratch.size()),top,view};
    uint32_t goal=Goal(ctx,base,top,controller,0),handle=0,target=0;
    const bool retained=view.mode==MinorityLockMode::Locked&&
        GoalTarget(base,goal,hero,handle,target)&&handle==view.target;
    if(retained){
        uint32_t matrix=0;Field(base,target,0x54,matrix);
        Call(ctx,base,top,0xf6ca0,goal,{matrix+0x30,0,0xbf800000u});
    }else{
        target=0;
        // Do not allow a stale or automatic type-0 record to survive this frame.
        Clear(ctx,base,top,controller,0);
        if(view.mode==MinorityLockMode::Acquire||view.mode==MinorityLockMode::Locked){
            scope.list=RegistryList(base,ctx.esp,view);
            Write(base,vector,Vector{view.x,0,view.z});
            if(scope.list)Call(ctx,base,top,0x599a0,controller,{hero,vector,1});
            goal=Goal(ctx,base,top,controller,0);handle=0;
            if(!GoalTarget(base,goal,hero,handle,target)||
               (view.mode==MinorityLockMode::Locked&&handle!=view.target)){target=0;Clear(ctx,base,top,controller,0);}
            if(view.mode==MinorityLockMode::Acquire)MinorityShoulderLockCommit(base,hero,target?handle:0);
        }
        if(!target){
            uint32_t free_goal=Goal(ctx,base,top,controller,0x21),type=0,table=0;
            if(!Read(base,free_goal,table)||table!=0x287738||!Field(base,free_goal,12,type)||type!=0x21){
                Clear(ctx,base,top,controller,0x21);
                Call(ctx,base,top,0x56310,0,{hero}); // cdecl; the temporary call context owns its stack.
                free_goal=Goal(ctx,base,top,controller,0x21);
                if(!Read(base,free_goal,table)||table!=0x287738||!Field(base,free_goal,12,type)||type!=0x21)
                    Clear(ctx,base,top,controller,0x21);
            }
        }
    }
    scope={};Write(base,ctx.esp-uint32_t(scratch.size()),scratch);
    ctx.edi=target;ctx.esi=controller;
    Trace(hero,view.mode,target);
    return true; // Native573E0/57730 emission and the complete5B060 epilogue remain intact.
}

bool MinorityShoulderLockGunReady(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock_aim;
    uint32_t hero=0,controller=0;
    return Scoped(ctx,base)&&scope.list&&ctx.ebx==scope.view.controller&&
        Field(base,ctx.esp,0x34,controller)&&controller==scope.view.controller&&
        Field(base,ctx.esp,0x3a8,hero)&&hero==scope.view.hero;
}
void MinorityShoulderLockGunList(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock_aim;
    if(Scoped(ctx,base)&&scope.list&&ctx.edi==scope.view.hero&&ctx.ebx==scope.view.controller&&
       ctx.esi==scope.view.controller+0x1b8)ctx.esi=scope.list;
}

bool MinorityShoulderLockGunCandidate(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock_aim;
    if(!Scoped(ctx,base)||ctx.edi!=scope.view.hero)return false;
    uint32_t controller=0,handle=0,entity=0;
    if(!Field(base,ctx.esp,0x34,controller)||controller!=scope.view.controller)return false;
    if(!Field(base,ctx.esi,0x134,handle)||!Target(base,scope.view.hero,handle,entity)||entity!=ctx.esi)return true;
    if(scope.view.mode==MinorityLockMode::Locked&&handle!=scope.view.target)return true;
    if(scope.view.mode!=MinorityLockMode::Acquire&&scope.view.mode!=MinorityLockMode::Locked)return true;
    Call(ctx,base,ctx.esp-0x20,0x35c20,entity,{});
    double distance=0;
    if(!InRange(base,scope.view.hero,entity,distance)||distance>=scope.nearest||
       !MinorityShoulderLockVisibleFrom(ctx,base,scope.view.hero,entity,ctx.esp+0xbc))return true;
    // Later native branches only score; the existing manual score replaces them.
    // Keep one visible winner so the native 96-pointer array cannot overflow.
    scope.nearest=distance;Write(base,ctx.esp+0x28,0u);return false;
}

void MinorityShoulderLockGunDistance(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock_aim;
    uint32_t controller=0,tuning=0,handle=0,entity=0;float previous=0,range=0,score=0;Vector from{},to{};
    if(!Scoped(ctx,base)||ctx.edi!=scope.view.hero||!Field(base,ctx.esp,0x34,controller)||controller!=scope.view.controller||
        !Field(base,ctx.esp,0x14,previous))return;
    if(Field(base,ctx.esi,0x134,handle)&&Target(base,scope.view.hero,handle,entity)&&entity==ctx.esi&&
        (scope.view.mode==MinorityLockMode::Acquire||(scope.view.mode==MinorityLockMode::Locked&&handle==scope.view.target))&&
        Position(base,scope.view.hero,from)&&Position(base,entity,to)&&Field(base,scope.view.hero,0x140,tuning)&&
        Field(base,tuning,0x110,range)&&std::isfinite(range)&&range>=0){
        const double distance=std::hypot(double(to.x)-from.x,double(to.y)-from.y,double(to.z)-from.z);
        // Original599A0's distance score is positive below tuning+110 plus one.
        // Keep that range, replace angle/health weighting, then let original LOS
        // and its strict-greater comparison accept the closest visible candidate.
        if(std::isfinite(distance)&&distance<double(range)+1.0)score=float(1.0/(1.0+distance));
    }
    Write(base,ctx.esp+0x14,score);
}

bool MinorityShoulderLockFreeAllocation(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock_aim;
    return Scoped(ctx,base)&&ctx.esi==scope.view.controller+4&&!ctx.edi;
}
