#include "../common/pc_controls.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"
#include <array>
#include <cmath>
#include <cstring>

bool MinorityShoulderHeading(uint8_t*,uint32_t,float&,float&);

namespace shoulder_fire {
template<class T> bool Read(uint8_t* base,uint32_t a,T& value) {
    if(!a||a>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t end=a+sizeof(T)-1;
    for(uint32_t page=a&~(mem::kPage-1);;page+=mem::kPage){
        if(!mem::IsCommitted(page))return false;
        if(page==(end&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+a,sizeof(value));return true;
}
template<class T> bool Field(uint8_t* b,uint32_t o,uint32_t n,T& v){return o&&o<=UINT32_MAX-n&&Read(b,o+n,v);}
template<class T> void Write(uint8_t* b,uint32_t a,const T& v){std::memcpy(b+a,&v,sizeof(v));}
struct State {uint8_t* base=nullptr;uint32_t world=0,hero=0,controller=0,handle=0;uint64_t epoch=0,serial=0;bool held=false,pressed=false,released=false,blocked=false;};
thread_local State state;
thread_local bool native_call=false;

void CancelUnavailable(uint8_t* base,uint32_t hero,uint32_t controller) {
    uint32_t world=0,local=0,actual=0,handle=0,registry=0,generation=0,flags=0,body=0,proc=0,ready=0,action=0,index=0;
    float now=0;
    if(!pc::ShoulderCameraEnabled()||!Read(base,0x2dafe8,world)||!Field(base,world,0x110,local)||local!=hero||
       !Field(base,hero,0x13c,actual)||actual!=controller||!Field(base,controller,4,flags)||!(flags&0x40000)||
       !Field(base,hero,0x134,handle)||!handle||!Read(base,0x2db9f8,registry)||
       !Field(base,registry,0xa0+((handle>>3)&0x3ff)*8,actual)||actual!=hero||
       !Field(base,registry,0xa4+((handle>>3)&0x3ff)*8,generation)||generation!=(handle>>13)||
       !Field(base,hero,0x130,body)||!Field(base,body,0x140,proc)||!Field(base,proc,4,actual)||actual!=hero||
       !Field(base,proc,0x88,ready)||!Field(base,body,0x30,index)||!Field(base,body,0xf8,action)||
       (action&&!Field(base,action,12,flags))||!Field(base,controller,0xd8,actual)||
       !Field(base,controller,0xe8,now)||!std::isfinite(now))return;
    // Native580CF requires ready1. Death, knockdown and grabbed states cannot retain a shot.
    if(ready==1&&!(action&&(flags&8))&&index!=1&&index!=8&&index!=0x13&&index!=0x16)return;
    bool held=false;uint64_t serial=0,epoch=0;uint32_t age=0;
    if(!pc::FireSnapshot(held,serial,epoch,age))return;
    state={base,world,hero,controller,handle,epoch,serial,false,false,false,held};
    actual&=~0x30u;Write(base,controller+0xd8,actual);Write(base,controller+0x100,now);
}

bool Snapshot(uint8_t* base,uint32_t controller) {
    uint32_t world=0,hero=0,actual=0,handle=0,manager=0,generation=0,flags=0,body=0,action=0,link=0,parent=0,matrix=0;
    float x=0,z=0;bool held=false;uint64_t serial=0,epoch=0;uint32_t age=UINT32_MAX;
    if(native_call)return false;
    if(!pc::ShoulderCameraEnabled()||!Read(base,0x2dafe8,world)||!Field(base,world,0x110,hero)){state={};return false;}
    if(!Field(base,hero,0x13c,actual)||actual!=controller)return false;
    if(!Field(base,hero,0x134,handle)||!handle||!Read(base,0x2db9f8,manager)||
       !Field(base,manager,0xa0+((handle>>3)&0x3ff)*8,actual)||actual!=hero||
       !Field(base,manager,0xa4+((handle>>3)&0x3ff)*8,generation)||generation!=(handle>>13)||
       !Field(base,controller,4,flags)||!(flags&0x40000)||
       !Field(base,hero,0x130,body)||!Field(base,body,0xf8,action)||
       (action&&(!Field(base,action,12,flags)||(flags&8)))||
       !Field(base,hero,12,link)||(link&&(!Field(base,link,8,parent)||parent))||
       !Field(base,hero,0x54,matrix)||matrix!=hero+0x14||
       !MinorityShoulderHeading(base,hero,x,z)||!std::isfinite(x)||!std::isfinite(z)||
       !pc::FireSnapshot(held,serial,epoch,age)){state={};return false;}
    const bool same=state.base==base&&state.world==world&&state.hero==hero&&state.controller==controller&&state.handle==handle&&state.epoch==epoch;
    if(!same){state={base,world,hero,controller,handle,epoch,serial,false,false,false,held};return true;}
    if(state.blocked){
        if(held&&serial==state.serial)return true;
        state.blocked=false;
    }
    if(state.pressed&&age>250){state.pressed=false;if(!state.held&&!held)state.released=false;}
    // A key tap may begin and end between native updates. Its serial remains a
    // single pending press even after the published held pulse has passed.
    if(serial!=state.serial){state.serial=serial;state.pressed=age<=250;state.released=state.pressed&&!held;}
    if(state.held&&!held)state.released=true;
    state.held=held;
    return true;
}

bool Native(X86Context& ctx,uint8_t* base,uint32_t address,uint32_t argument,bool& result) {
    std::array<uint8_t,0x800> scratch{};
    if(ctx.esp<scratch.size()||!Read(base,ctx.esp-uint32_t(scratch.size()),scratch))return false;
    auto call=ctx;const uint32_t top=ctx.esp-0x40;call.esp=top-(address==0x57150?8:4);
    Write(base,call.esp,0xfffffff0u);if(address==0x57150)Write(base,call.esp+4,argument);
    native_call=true;x86_icall(call,base,address);native_call=false;
    Write(base,ctx.esp-uint32_t(scratch.size()),scratch);
    if(call.esp!=top)return false;
    result=(call.eax&255)!=0;return true;
}
}

void MinorityShoulderFireFrame(X86Context& ctx,uint8_t* base) {
    shoulder_fire::CancelUnavailable(base,ctx.esi,ctx.ebp);
}
void MinorityShoulderFireRequest(X86Context& ctx,uint8_t* base) {
    uint32_t hero=0,controller=0;
    if(shoulder_fire::Field(base,ctx.esp,0x1c,hero)&&shoulder_fire::Field(base,ctx.esp,0x14,controller))
        shoulder_fire::CancelUnavailable(base,hero,controller);
}

// Entry-to-ret hooks: no guest frame exists yet; only AL changes on interception.
bool MinorityShoulderFireHeld(X86Context& ctx,uint8_t* base) {
    if(!shoulder_fire::Snapshot(base,ctx.ecx)||(!shoulder_fire::state.held&&!shoulder_fire::state.pressed))return false;
    ctx.eax=(ctx.eax&0xffffff00u)|1;return true;
}
bool MinorityShoulderFireEdge(X86Context& ctx,uint8_t* base) {
    uint32_t release=0;
    if(!shoulder_fire::Read(base,ctx.esp+4,release)||release>1||!shoulder_fire::Snapshot(base,ctx.ecx))return false;
    bool physical_held=false,physical_edge=false;
    if(!shoulder_fire::Native(ctx,base,0x57100,0,physical_held)||!shoulder_fire::Native(ctx,base,0x57150,release,physical_edge))return false;
    auto& state=shoulder_fire::state;
    const bool held=physical_held||state.held||state.pressed;
    const bool edge=release?(!held&&(physical_edge||state.released)):(held&&(physical_edge||state.pressed));
    if(release){if(!held)state.released=false;}else state.pressed=false;
    ctx.eax=(ctx.eax&0xffffff00u)|unsigned(edge);return true;
}
