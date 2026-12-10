// Repair the restaurant hallway reentry intent for each gate's own spawned
// enemies. Preserve native door movement, encounter completion and later exits.
#include "core/log.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace restaurant_gate {
template<class T> bool Read(uint8_t* base,uint32_t address,T& value) {
    if(!address||address>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t end=address+sizeof(T)-1;
    for(uint32_t page=address&~(mem::kPage-1);;page+=mem::kPage){
        if(!mem::IsCommitted(page))return false;
        if(page==(end&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+address,sizeof(value));return true;
}
template<class T> bool Field(uint8_t* base,uint32_t object,uint32_t offset,T& value) {
    return object&&object<=UINT32_MAX-offset&&Read(base,object+offset,value);
}
template<class T> void Write(uint8_t* base,uint32_t address,const T& value){std::memcpy(base+address,&value,sizeof(value));}
struct Object { uint32_t pointer=0,handle=0; };
bool Resolve(uint8_t* base,uint32_t manager,uint32_t handle,Object& object) {
    const uint32_t slot=(handle>>3)&0x3ff;uint32_t generation=0,current=0;
    return handle&&slot<512&&Field(base,manager,0x40+slot*8,object.pointer)&&
        Field(base,manager,0x44+slot*8,generation)&&generation==(handle>>13)&&
        Field(base,object.pointer,0x10,current)&&current==handle&&(object.handle=handle,true);
}
bool Slot(uint8_t* base,uint32_t manager,uint32_t slot,uint32_t table,uint32_t type,Object& object,bool enabled=true) {
    uint32_t pointer=0,handle=0,vtable=0,actual=0,flags=0;
    return slot<512&&Field(base,manager,0x40+slot*8,pointer)&&Field(base,pointer,0x10,handle)&&
        ((handle>>3)&0x3ff)==slot&&Resolve(base,manager,handle,object)&&object.pointer==pointer&&
        Read(base,pointer,vtable)&&vtable==table&&Field(base,pointer,0x18,actual)&&actual==type&&
        Field(base,pointer,0x14,flags)&&(!enabled||(flags&1));
}
struct Action { uint32_t event,target; };
template<size_t E,size_t N> bool GraphEvents(uint8_t* base,uint32_t object,const std::array<std::array<uint32_t,3>,E>& events,const std::array<Action,N>& expected,bool clone=false) {
    uint32_t count=0,descriptors=0,actions=0,total=0;uint8_t relocated=0;std::array<std::array<uint32_t,3>,E> actual_events{};
    if(!Field(base,object,0x1c,count)||count!=E||!Field(base,object,0x20,descriptors)||
       !Field(base,object,0x24,total)||total!=N||!Field(base,object,0x28,actions)||
       !Field(base,object,0x2c,relocated)||(clone?relocated>1:relocated!=1)||!Read(base,descriptors,actual_events)||actual_events!=events)return false;
    std::array<Action,N> actual{};
    if(!Read(base,actions,actual))return false;
    for(size_t i=0;i<N;++i)if(actual[i].event!=expected[i].event||actual[i].target!=expected[i].target)return false;
    return true;
}
template<size_t N> bool Graph(uint8_t* base,uint32_t object,uint32_t event,const std::array<Action,N>& expected,bool clone=false) {
    return GraphEvents(base,object,std::array<std::array<uint32_t,3>,1>{{{event,0,uint32_t(N)}}},expected,clone);
}
bool Near(uint8_t* base,uint32_t object,uint32_t offset,const std::array<float,3>& expected) {
    std::array<float,3> actual{};if(!Field(base,object,offset,actual))return false;
    for(size_t i=0;i<3;++i)if(!std::isfinite(actual[i])||std::abs(actual[i]-expected[i])>.0001f)return false;
    return true;
}
bool Occupant(uint8_t* base,uint32_t manager,uint32_t trigger,const Object& team,bool first) {
    uint32_t entity=0,entity_handle=0,registry=0,registered=0,generation=0,actor_handle=0;
    uint32_t vtable=0,type=0,owned=0,flags=0;float health=0;Object actor{},group{},spawner{},waypoint{};
    if(!Field(base,trigger,0x128,entity)||!Field(base,entity,0x134,entity_handle)||!entity_handle||
       !Read(base,0x2db9f8,registry)||!Field(base,registry,0xa0+((entity_handle>>3)&0x3ff)*8,registered)||
       registered!=entity||!Field(base,registry,0xa4+((entity_handle>>3)&0x3ff)*8,generation)||generation!=(entity_handle>>13)||
       !Field(base,entity,0x138,actor_handle)||!Resolve(base,manager,actor_handle,actor)||
       !Read(base,actor.pointer,vtable)||vtable!=0x2880b8||!Field(base,actor.pointer,0x18,type)||type!=17||
       !Field(base,actor.pointer,0x14,flags)||!(flags&1)||!Field(base,actor.pointer,0x38,owned)||owned!=entity_handle||
       !Field(base,entity,0x154,health)||!std::isfinite(health)||health<=0||
       !Field(base,entity,0x144,flags)||(flags&0x08000000))return false;
    // Dynamic actor PSRs are cloned from the original spawner. Verify its exact
    // waypoint/controller/team linkage instead of assuming its runtime slot.
    uint32_t group_pointer=0,group_handle=0;
    if(!Field(base,manager,0x40+17*8,group_pointer)||!Field(base,group_pointer,0x10,group_handle)||
       !Resolve(base,manager,group_handle,group)||((group_handle>>3)&0x3ff)!=17)return false;
    const std::array<uint32_t,2> slots=first?std::array<uint32_t,2>{15,16}:std::array<uint32_t,2>{0,8};
    for(uint32_t slot:slots){
        const uint32_t waypoint_slot=first?slot-2:(slot==0?10u:9u);
        uint32_t pointer=0,handle=0,way_pointer=0,way_handle=0;
        if(!Field(base,manager,0x40+slot*8,pointer)||!Field(base,pointer,0x10,handle)||
           !Resolve(base,manager,handle,spawner)||((handle>>3)&0x3ff)!=slot||
           !Field(base,spawner.pointer,0x18,type)||type!=16||
           !Field(base,manager,0x40+waypoint_slot*8,way_pointer)||!Field(base,way_pointer,0x10,way_handle)||
           !Resolve(base,manager,way_handle,waypoint)||((way_handle>>3)&0x3ff)!=waypoint_slot)continue;
        const std::array<Action,4> expected{{{0x600,waypoint.handle},{0x302,spawner.handle},
            {0x701,!first&&slot==0?team.handle:group.handle},{0x701,!first&&slot==0?group.handle:team.handle}}};
        // 619D0 initializes a late clone's relocation marker to zero even when
        // its copied targets already contain the spawner's relocated handles.
        if(Graph(base,actor.pointer,0x200,expected,true)&&Graph(base,spawner.pointer,0x200,expected))return true;
    }
    return false;
}
void Open(const X86Context& outer,uint8_t* base,uint32_t top,uint32_t handle,uint32_t source) {
    auto c=outer;c.esp=top-16;
    Write(base,c.esp,0xfffffff0u);Write(base,c.esp+4,handle);Write(base,c.esp+8,0xff01u);Write(base,c.esp+12,source);
    // Original cdecl handle resolution -> request dispatch -> native door FSM.
    x86_icall(c,base,0x62380);
}
struct Trace {
    uint32_t handle,pointer;const char* phase="profile";
    ~Trace(){
        static const bool enabled=[] {const char* s=diag::Environment("MR_PROGRESSION_TRACE");return s&&!std::strcmp(s,"1");}();
        static std::atomic<unsigned> rows=0;
        if(enabled&&rows.fetch_add(1,std::memory_order_relaxed)<32)
            LOGR("PROGRESSION phase=gate_reentry trigger=%08X object=%08X result=%s",handle,pointer,phase);
    }
};
struct Gate { Object trigger,a,b,team; };
bool GateIdentity(uint8_t* base,uint32_t manager,bool first,Gate& gate) {
    uint32_t flags=0,attached=0,filter=0,count=0;std::array<uint32_t,4> classes{};
    if(!Slot(base,manager,first?93:94,0x287d2c,2,gate.trigger,false)||
       !Slot(base,manager,first?5:41,0x287d90,23,gate.a)||!Slot(base,manager,first?4:42,0x287d90,23,gate.b)||
       !Slot(base,manager,first?20:43,0x287a18,20,gate.team)||
       !Graph(base,gate.team.pointer,0xff0f,std::array<Action,3>{{{0xff01,gate.a.handle},{0xff01,gate.b.handle},{0x11,gate.trigger.handle}}})||
       !Near(base,gate.trigger.pointer,0x3c,first?std::array<float,3>{-15.0592518f,-2.19171953f,-14.7514706f}:std::array<float,3>{-44.5315628f,-2.19171953f,-14.5851135f})||
       !Near(base,gate.trigger.pointer,0xf8,{10.f,first?8.f:10.f,4.f})||
       !Field(base,gate.trigger.pointer,0x12c,attached)||attached||!Field(base,gate.trigger.pointer,0x38,flags)||(flags&0x7e)||
       !Field(base,gate.trigger.pointer,0x118,filter)||!Field(base,gate.trigger.pointer,0x120,count)||count!=4||
       !Read(base,filter,classes)||classes!=std::array<uint32_t,4>{0x48544732,0x48544733,0x48544734,0x48544847})return false;
    return first?Graph(base,gate.trigger.pointer,0x101,std::array<Action,2>{{{0xff02,gate.a.handle},{0xff02,gate.b.handle}}}):
        GraphEvents(base,gate.trigger.pointer,std::array<std::array<uint32_t,3>,2>{{{0x100,0,2},{0x101,2,2}}},
            std::array<Action,4>{{{0xff01,gate.a.handle},{0xff01,gate.b.handle},{0xff02,gate.a.handle},{0xff02,gate.b.handle}}});
}
std::atomic<uint64_t> reset_epoch=0;
struct Completion { uint8_t* base=nullptr;uint32_t world=0,manager=0;Gate gate{};uint64_t epoch=0; };
thread_local Completion completion;
bool Finished(uint8_t* base,uint32_t team) {
    uint32_t data=0;uint16_t members=1;uint8_t armed=1;
    return Field(base,team,0x58,data)&&Field(base,data,0xe,members)&&!members&&Field(base,team,0x5c,armed)&&!armed;
}
}

void MinorityRestaurantGateReentry(X86Context& ctx,uint8_t* base) {
    using namespace restaurant_gate;
    uint32_t event=0,pointer=0,manager=0,linked=0,flags=0,filter=0,count=0,team_ptr=0,handle=0;uint16_t members=0;uint8_t armed=0;
    Object trigger{},door_a{},door_b{},team{};
    if(!Field(base,ctx.esp,8,event)||event!=0x100||!Read(base,ctx.esp,pointer)||
       !Field(base,pointer,0x10,handle))return;
    const uint32_t slot=(handle>>3)&0x3ff;const bool first=slot==93;
    if(slot!=93&&slot!=94)return;
    Trace trace{handle,pointer};
    if(!Read(base,0x2dc80c,manager)||!Slot(base,manager,slot,0x287d2c,2,trigger)||trigger.pointer!=pointer||
       !Slot(base,manager,first?5:41,0x287d90,23,door_a)||!Slot(base,manager,first?4:42,0x287d90,23,door_b)||
       !Slot(base,manager,first?20:43,0x287a18,20,team)||
       !Graph(base,team.pointer,0xff0f,std::array<Action,3>{{{0xff01,door_a.handle},{0xff01,door_b.handle},{0x11,trigger.handle}}})||
       !Near(base,trigger.pointer,0x3c,first?std::array<float,3>{-15.0592518f,-2.19171953f,-14.7514706f}:std::array<float,3>{-44.5315628f,-2.19171953f,-14.5851135f})||
       !Near(base,trigger.pointer,0xf8,{10.f,first?8.f:10.f,4.f})||
       !Field(base,trigger.pointer,0x12c,linked)||linked||!Field(base,trigger.pointer,0x38,flags)||(flags&0x7e)||
       !Field(base,trigger.pointer,0x118,filter)||!Field(base,trigger.pointer,0x120,count)||count!=4||
       !Field(base,team.pointer,0x58,team_ptr)||!Field(base,team_ptr,0xe,members)||!members||
       !Field(base,team.pointer,0x5c,armed)||!armed)return;
    trace.phase="owned_actor";
    if(!Occupant(base,manager,trigger.pointer,team,first))return;
    trace.phase="trigger_graph";
    if(first){
        if(!Graph(base,trigger.pointer,0x101,std::array<Action,2>{{{0xff02,door_a.handle},{0xff02,door_b.handle}}}))return;
    }else if(!GraphEvents(base,trigger.pointer,std::array<std::array<uint32_t,3>,2>{{{0x100,0,2},{0x101,2,2}}},
        std::array<Action,4>{{{0xff01,door_a.handle},{0xff01,door_b.handle},{0xff02,door_a.handle},{0xff02,door_b.handle}}}))return;
    std::array<uint32_t,4> classes{};
    trace.phase="filter";
    if(!Read(base,filter,classes)||classes!=std::array<uint32_t,4>{0x48544732,0x48544733,0x48544734,0x48544847})return;
    const std::array<Object,2> doors{door_a,door_b};std::array<uint32_t,2> states{},pending{};bool work=false;
    trace.phase="door_state";
    for(size_t i=0;i<2;++i){
        if(!Field(base,doors[i].pointer,0x38,states[i])||states[i]>3||!Field(base,doors[i].pointer,0x3c,pending[i]))return;
        work|=(first&&(states[i]==1||states[i]==3))||(pending[i]&2);
    }
    trace.phase="already_open";if(!work)return;
    std::array<uint8_t,0x2000> scratch{};
    trace.phase="scratch_unavailable";
    if(ctx.esp<scratch.size()||!Read(base,ctx.esp-uint32_t(scratch.size()),scratch))return;
    for(size_t i=0;i<2;++i){
        // Reentry means the latest desired state is open. Native FF01 alone
        // leaves a queued close bit which otherwise recloses after reopening.
        Write(base,doors[i].pointer+0x3c,pending[i]&~2u);
        if(first&&(states[i]==1||states[i]==3))Open(ctx,base,ctx.esp-0x100,doors[i].handle,trigger.pointer);
    }
    Write(base,ctx.esp-uint32_t(scratch.size()),scratch);
    trace.phase=first?"native_reopen":"cancel_stale_close";
}

// Native60060 has just consumed its armed flag after the team reached zero.
// This is a completion witness, never an inference from an initially empty team.
void MinorityRestaurantGateCompleted(X86Context& ctx,uint8_t* base) {
    using namespace restaurant_gate;
    uint32_t handle=0,manager=0,world=0;
    if(!Field(base,ctx.ecx,0x10,handle))return;
    const uint32_t slot=(handle>>3)&0x3ff;const bool first=slot==20;
    if((slot!=20&&slot!=43)||!Read(base,0x2dc80c,manager)||!Read(base,0x2dafe8,world)||!world)return;
    Gate gate{};
    if(!GateIdentity(base,manager,first,gate)||gate.team.pointer!=ctx.ecx||!Finished(base,ctx.ecx))return;
    std::array<uint32_t,2> pending{};const std::array<Object,2> doors{gate.a,gate.b};
    for(size_t i=0;i<2;++i){uint32_t state=0;if(!Field(base,doors[i].pointer,0x38,state)||state>3||!Field(base,doors[i].pointer,0x3c,pending[i]))return;}
    for(size_t i=0;i<2;++i)Write(base,doors[i].pointer+0x3c,pending[i]&~2u);
    if(!first)completion={base,world,manager,gate,reset_epoch.load(std::memory_order_relaxed)};
    Trace trace{handle,ctx.ecx,"team_completed"};
}

// At original62380's ordinary target resolution, reject only the obsolete
// door41 OnClosed -> Enable94 action after witnessed ranged-team completion.
bool MinorityRestaurantGateLateEnable(X86Context& ctx,uint8_t* base) {
    using namespace restaurant_gate;
    if(ctx.esi!=0x10||completion.base!=base||ctx.edi!=completion.gate.a.pointer||
       completion.epoch!=reset_epoch.load(std::memory_order_relaxed))return false;
    uint32_t target=0,manager=0,world=0;
    if(!Field(base,ctx.esp,0xc,target)||target!=completion.gate.trigger.handle||
       !Read(base,0x2dc80c,manager)||manager!=completion.manager||!Read(base,0x2dafe8,world)||world!=completion.world)return false;
    Gate gate{};
    if(!GateIdentity(base,manager,false,gate)||!Finished(base,gate.team.pointer)||
       gate.team.handle!=completion.gate.team.handle||gate.team.pointer!=completion.gate.team.pointer||
       gate.trigger.handle!=completion.gate.trigger.handle||gate.trigger.pointer!=completion.gate.trigger.pointer||
       gate.a.handle!=completion.gate.a.handle||gate.a.pointer!=completion.gate.a.pointer||
       gate.b.handle!=completion.gate.b.handle||gate.b.pointer!=completion.gate.b.pointer)return false;
    Trace trace{target,gate.trigger.pointer,"late_enable_suppressed"};return true;
}

void MinorityRestaurantGateReset(X86Context&,uint8_t*) {
    restaurant_gate::reset_epoch.fetch_add(1,std::memory_order_relaxed);
    restaurant_gate::completion={};
}
