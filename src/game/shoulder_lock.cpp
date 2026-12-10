#include "shoulder_lock.h"
#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

bool MinorityShoulderHeading(uint8_t*, uint32_t, float&, float&);
bool MinorityShoulderLockVisible(X86Context&, uint8_t*, uint32_t, uint32_t);

namespace shoulder_lock {
struct Vector { float x, y, z; };
template<class T> bool LockRead(uint8_t* base, uint32_t address, T& value) {
    if (!address || address > UINT32_MAX - (sizeof(T)-1)) return false;
    const uint32_t end = address + sizeof(T)-1;
    for (uint32_t page = address & ~(mem::kPage-1);;) {
        if (!mem::IsCommitted(page)) return false;
        if (page == (end & ~(mem::kPage-1))) break;
        page += mem::kPage;
    }
    std::memcpy(&value, base+address, sizeof(value)); return true;
}
template<class T> bool LockField(uint8_t* base, uint32_t object, uint32_t offset, T& value) {
    return object && object <= UINT32_MAX-offset && LockRead(base, object+offset, value);
}
template<class T> void LockWrite(uint8_t* base, uint32_t address, const T& value) { std::memcpy(base+address,&value,sizeof(value)); }
bool Finite(Vector p) { return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z); }
struct Owner { uint8_t* base = nullptr; uint32_t world=0,hero=0,controller=0,handle=0,target=0; uint64_t epoch=0,press=0; bool input=false,acquire=false; };
thread_local Owner owner;
thread_local bool melee_query = false;
thread_local unsigned candidate_rows = 0;
thread_local uint32_t query_membership = 0, query_controller = 0;
struct GrabQuery { uint8_t* base = nullptr; uint32_t hero = 0, controller = 0, membership = 0; };
thread_local GrabQuery grab_query;
bool Resolve(uint8_t* base,uint32_t handle,uint32_t& entity) {
    uint32_t manager=0,generation=0,current=0;
    const uint32_t offset=((handle>>3)&0x3ff)*8;
    return handle && LockRead(base,0x2db9f8,manager) && LockField(base,manager,0xa0+offset,entity) &&
        LockField(base,manager,0xa4+offset,generation) && generation==(handle>>13) &&
        LockField(base,entity,0x134,current) && current==handle;
}
bool Position(uint8_t* base,uint32_t entity,Vector& p) {
    uint32_t matrix=0;return LockField(base,entity,0x54,matrix)&&LockField(base,matrix,0x30,p)&&Finite(p);
}
bool AliveTarget(uint8_t* base,uint32_t hero,uint32_t handle,uint32_t& entity) {
    uint32_t flags=0,body=0,index=0;float health=0;Vector a{},b{};
    return Resolve(base,handle,entity)&&entity!=hero&&LockField(base,entity,0x130,body)&&body&&
        // Original 10DCD0 constructs 46 enum-indexed body-state slots.
        LockField(base,body,0x30,index)&&index<0x2e&&LockField(base,entity,0x144,flags)&&
        (flags&0x800000)&&!(flags&0x8000000)&&LockField(base,entity,0x154,health)&&std::isfinite(health)&&health>0&&
        Position(base,hero,a)&&Position(base,entity,b);
}
bool GrabEligible(uint8_t* base,uint32_t hero,uint32_t handle,uint32_t& entity) {
    uint32_t flags=0,body=0,index=0,slot=0,controller=0,controller_flags=0,link=0,parent=0,definition=0,kind=0,tag=0;
    float health=0;Vector a{},b{};
    return Resolve(base,handle,entity)&&entity!=hero&&LockField(base,entity,0x130,body)&&
        LockField(base,body,0x30,index)&&index<0x2e&&index!=0x13&&LockField(base,body,0x80,slot)&&slot&&
        LockField(base,entity,0x144,flags)&&(flags&0x800000)&&
        LockField(base,entity,0x154,health)&&std::isfinite(health)&&
        LockField(base,entity,0x140,definition)&&LockField(base,definition,8,tag)&&
        LockField(base,definition,0x28,kind)&&(kind==1||kind==2)&&
        LockField(base,entity,0x13c,controller)&&controller&&LockField(base,controller,4,controller_flags)&&
        (index==0x16||index==0xc||health<=0||(controller_flags&0x4000000))&&
        LockField(base,entity,0xc,link)&&(!link||(LockField(base,link,8,parent)&&!parent))&&
        Position(base,hero,a)&&Position(base,entity,b);
}
bool LiveMembership(uint8_t* base,uint32_t hero,std::array<uint32_t,32>& bits) {
    uint32_t registry=0;
    if(!LockRead(base,0x2db9f8,registry)||!registry)return false;
    for(uint32_t slot=0;slot<1024;++slot){
        uint32_t entity=0,handle=0,resolved=0;
        if(!LockField(base,registry,0xa0+slot*8,entity)||!entity||!LockField(base,entity,0x134,handle)||
           ((handle>>3)&0x3ff)!=slot||!AliveTarget(base,hero,handle,resolved)||resolved!=entity)continue;
        bits[slot/32]|=uint32_t(1)<<(slot%32);
    }
    return true;
}
bool OwnerFields(uint8_t* base,uint32_t hero,uint32_t controller,Owner& current,float& x,float& z) {
    uint32_t world=0,local=0,actual=0,handle=0,body=0,action=0,flags=0,link=0,parent=0,matrix=0;
    if (!pc::ShoulderCameraEnabled()||!LockRead(base,0x2dafe8,world)||!LockField(base,world,0x110,local)||local!=hero||
        !LockField(base,hero,0x134,handle)||!Resolve(base,handle,actual)||actual!=hero||
        !LockField(base,hero,0x13c,actual)||actual!=controller||!LockField(base,controller,4,flags)||
        !LockField(base,hero,0x130,body)||!LockField(base,body,0xf8,action)||
        (action&&(!LockField(base,action,12,flags)||(flags&8)))||
        !LockField(base,hero,12,link)||(link&&(!LockField(base,link,8,parent)||parent))||
        !LockField(base,hero,0x54,matrix)||matrix!=hero+0x14||
        !MinorityShoulderHeading(base,hero,x,z)||!std::isfinite(x)||!std::isfinite(z)||std::abs(x*x+z*z-1)>.001f) return false;
    current={base,world,hero,controller,handle};return true;
}
bool TraceEnabled() {
    static const bool enabled=[] { const char* s=diag::Environment("MR_CAMERA_TRACE");return s&&!std::strcmp(s,"1"); }();
    return enabled;
}
void LockTrace(const char* reason) {
    static unsigned rows=0;if(!TraceEnabled()||rows>=128)return;++rows;
    LOGR("CAMERA event=manual_lock reason=%s hero=%08X target=%08X acquire=%u press=%llu epoch=%llu",
         reason,owner.hero,owner.target,unsigned(owner.acquire),static_cast<unsigned long long>(owner.press),static_cast<unsigned long long>(owner.epoch));
}
void CandidateTrace(uint8_t* base,uint32_t entity,uint32_t handle,bool alive,int visible) {
    static unsigned rows=0;if(!TraceEnabled()||candidate_rows>=32||rows>=256)return;
    ++candidate_rows;++rows;
    uint32_t body=0,index=UINT32_MAX,flags=0;float health=0,distance=-1;Vector a{},b{};
    LockField(base,entity,0x130,body);LockField(base,body,0x30,index);
    LockField(base,entity,0x144,flags);LockField(base,entity,0x154,health);
    if(Position(base,owner.hero,a)&&Position(base,entity,b))distance=std::hypot(b.x-a.x,b.y-a.y,b.z-a.z);
    LOGR("CAMERA event=manual_lock_candidate press=%llu handle=%08X body_state=%u health=%.3f flags=%08X distance=%.4f alive=%u visible=%d",
         static_cast<unsigned long long>(owner.press),handle,index,health,flags,distance,unsigned(alive),visible);
}
struct ViewGapFields {
    uint32_t valid=0,world=0,local=0,hero_flags=0,body=0,action=0,action_flags=0,link=0,parent=0,matrix=0;
    uint32_t camera=0,camera_type=0,requested=0,mode=0,camera_flags=0,transition=0,letterbox_bits=0;
    uint32_t manager=0,outer=0,flow=0,flow_type=0,flow_state=0,flow_flags=0;
    bool operator==(const ViewGapFields&) const = default;
};
struct ViewGapState {
    uint8_t* base=nullptr;uint32_t hero=0,target=0;uint64_t epoch=0;
    unsigned rows=0;bool failed=false;ViewGapFields fields{};
    std::chrono::steady_clock::time_point next{};
};
thread_local ViewGapState view_gap;
void ViewGapTrace(uint8_t* base,uint32_t hero,bool available) {
    if(!TraceEnabled()||!base||owner.base!=base||owner.hero!=hero||view_gap.rows>=96)return;
    if(view_gap.base!=base||view_gap.hero!=hero||view_gap.target!=owner.target||view_gap.epoch!=owner.epoch){
        view_gap.base=base;view_gap.hero=hero;view_gap.target=owner.target;view_gap.epoch=owner.epoch;view_gap.failed=false;
    }
    if(!owner.target||(available&&!view_gap.failed))return;
    ViewGapFields f{};unsigned bit=0;
    auto field=[&](uint32_t object,uint32_t offset,uint32_t& value){if(LockField(base,object,offset,value))f.valid|=1u<<bit;++bit;};
    field(0x2dafe8,0,f.world);field(f.world,0x110,f.local);field(hero,0x144,f.hero_flags);
    field(hero,0x130,f.body);field(f.body,0xf8,f.action);field(f.action,12,f.action_flags);
    field(hero,12,f.link);field(f.link,8,f.parent);field(hero,0x54,f.matrix);
    field(0x2dbd1c,0,f.camera);field(f.camera,0,f.camera_type);field(f.camera,0x330,f.requested);
    field(f.camera,0x338,f.mode);field(f.camera,0x2cc,f.camera_flags);field(f.camera,0x22c,f.transition);
    field(0x2dbe84,0,f.letterbox_bits);field(0x2df858,0,f.manager);field(f.manager,0,f.outer);
    field(f.manager,0x10,f.flow);field(f.flow,0,f.flow_type);field(f.flow,12,f.flow_state);
    uint8_t flow_flags=0;if(LockField(base,f.flow,0x16,flow_flags)){f.flow_flags=flow_flags;f.valid|=1u<<bit;}
    const auto now=std::chrono::steady_clock::now();
    if(!available&&view_gap.failed&&f==view_gap.fields&&now<view_gap.next)return;
    view_gap.failed=!available;view_gap.fields=f;view_gap.next=now+std::chrono::seconds(1);++view_gap.rows;
    // The cached owner epoch is intentional: diagnosing a failed getter must not issue another input/view query.
    LOGR("CAMERA event=manual_lock_view_gap state=%s hero=%08X target=%08X owner_epoch=%llu owner_input=%u press=%llu valid=%08X world=%08X local=%08X hero_flags=%08X body=%08X action=%08X action_flags=%08X link=%08X parent=%08X matrix=%08X camera=%08X camera_type=%08X requested=%u mode=%u camera_flags=%08X transition=%u letterbox_bits=%08X manager=%08X outer=%u flow=%08X flow_type=%08X flow_state=%u flow_flags=%02X",
        available?"restored":"unavailable",hero,owner.target,static_cast<unsigned long long>(owner.epoch),unsigned(owner.input),
        static_cast<unsigned long long>(owner.press),f.valid,f.world,f.local,f.hero_flags,f.body,f.action,f.action_flags,f.link,f.parent,f.matrix,
        f.camera,f.camera_type,f.requested,f.mode,f.camera_flags,f.transition,f.letterbox_bits,f.manager,f.outer,f.flow,f.flow_type,f.flow_state,f.flow_flags);
}
bool Refresh(uint8_t* base,uint32_t hero,uint32_t controller,MinorityLockView& view) {
    view={};Owner current{};float x=0,z=0;
    if(!OwnerFields(base,hero,controller,current,x,z))return false;
    if(owner.base!=base||owner.world!=current.world||owner.hero!=hero||owner.controller!=controller||owner.handle!=current.handle)return false;
    uint64_t serial=0,epoch=0;
    if(!pc::LockOnSnapshot(serial,epoch)||epoch!=owner.epoch){if(owner.target||owner.acquire)LockTrace("input_reset");owner.target=0;owner.acquire=false;owner.input=false;}
    uint32_t flags=0;
    if(LockField(base,controller,4,flags)&&(flags&0x40000)){
        // Keep the owned Free route: falling back to Native would restore gun auto-aim.
        owner.target=0;owner.acquire=false;owner.press=serial;
    }
    if(owner.target){uint32_t entity=0;if(!AliveTarget(base,hero,owner.target,entity)){owner.target=0;owner.acquire=false;LockTrace("target_invalid");}}
    view={owner.target?MinorityLockMode::Locked:owner.acquire?MinorityLockMode::Acquire:MinorityLockMode::Free,hero,controller,owner.target,x,z};
    return true;
}
}

void MinorityShoulderLockFrame(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock;
    uint32_t world=0,local=0;
    if(!LockRead(base,0x2dafe8,world)||!LockField(base,world,0x110,local)){if(owner.target||owner.acquire)LockTrace("world_reset");owner={};return;}
    if(ctx.esi!=local&&ctx.esi!=owner.hero)return;
    Owner current{};float x=0,z=0;
    if(!OwnerFields(base,ctx.esi,ctx.ebp,current,x,z)){if(owner.target||owner.acquire)LockTrace("owner_reset");owner={};return;}
    uint64_t serial=0,epoch=0;const bool available=pc::LockOnSnapshot(serial,epoch);
    const bool same=owner.base==base&&owner.world==current.world&&owner.hero==current.hero&&
        owner.controller==current.controller&&owner.handle==current.handle;
    if(!same||!available||!owner.input||epoch!=owner.epoch){
        if(owner.target||owner.acquire)LockTrace(!same?"owner_reset":"input_reset");
        owner=current;owner.press=serial;owner.epoch=epoch;owner.input=available;return;
    }
    owner.acquire=false;
    if(serial!=owner.press){
        const uint64_t count=serial-owner.press;owner.press=serial;
        if(count&1){if(owner.target){owner.target=0;LockTrace("button_unlock");}else{owner.acquire=true;LockTrace("button_acquire");}}
    }
    MinorityLockView view{};Refresh(base,current.hero,current.controller,view);
}
bool MinorityShoulderLockView(uint8_t* base,uint32_t hero,uint32_t controller,MinorityLockView& view) {
    return shoulder_lock::Refresh(base,hero,controller,view);
}
void MinorityShoulderLockCommit(uint8_t* base,uint32_t hero,uint32_t handle) {
    using namespace shoulder_lock;
    MinorityLockView view{};if(owner.base!=base||owner.hero!=hero||!Refresh(base,hero,owner.controller,view))return;
    if(view.mode!=MinorityLockMode::Acquire)return;
    uint32_t entity=0;
    owner.target=handle&&AliveTarget(base,hero,handle,entity)?handle:0;owner.acquire=false;
    LockTrace(owner.target?"selected":"no_target");
}
bool MinorityShoulderLockTarget(uint8_t* base,uint32_t hero,uint32_t& handle) {
    handle=0;MinorityLockView view{};
    const bool available=MinorityShoulderLockView(base,hero,shoulder_lock::owner.controller,view);
    shoulder_lock::ViewGapTrace(base,hero,available);
    if(!available||view.mode!=MinorityLockMode::Locked)return false;
    handle=view.target;return true;
}
bool MinorityShoulderLockHeading(uint8_t* base,uint32_t hero,float& x,float& z) {
    using namespace shoulder_lock;
    uint32_t handle=0,target=0;Vector a{},b{};
    if(!MinorityShoulderLockTarget(base,hero,handle)||!Resolve(base,handle,target)||!Position(base,hero,a)||!Position(base,target,b))return false;
    const float length=std::hypot(b.x-a.x,b.z-a.z);if(!std::isfinite(length)||length<.001f)return false;
    x=(b.x-a.x)/length;z=(b.z-a.z)/length;return true;
}

// 5A860 has saved its native frame, but has not yet inspected/acquired an enemy.
// Rejoin at 5A92F so native target allocation, refresh, clear and alert state remain native.
bool MinorityShoulderLockMelee(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock;
    uint32_t hero=0,controller=0,target=0;MinorityLockView view{};
    if(!LockField(base,ctx.esp,0x28,hero)||!LockField(base,ctx.esp,0x10,controller)||ctx.ecx!=controller||
        !MinorityShoulderLockView(base,hero,controller,view))return false;
    if(view.mode==MinorityLockMode::Acquire){
        std::array<uint8_t,0x2000> scratch{};std::array<uint32_t,32> members{};Vector origin{};
        if(ctx.esp>=scratch.size()&&LockRead(base,ctx.esp-uint32_t(scratch.size()),scratch)){
            const uint32_t mask=ctx.esp-0x100,proxy=mask-0x80,top=proxy-0x80;
            // Restore the original5A8CA refresh before copying its query origin.
            auto refresh=ctx;refresh.ecx=hero;refresh.esp=top-4;
            LockWrite(base,refresh.esp,0xfffffff0u);x86_icall(refresh,base,0x35c20);
            if(refresh.esp==top&&Position(base,hero,origin)&&LiveMembership(base,hero,members)){
                // This selector reads only controller+44 and controller+4 before
                // iterating. A private empty controller avoids its sensor-slot gate
                // and old-target bias; its membership is supplied by the scoped hook.
                LockWrite(base,mask,members);LockWrite(base,proxy,std::array<uint8_t,0x80>{});
                auto call=ctx;call.ecx=proxy;call.esp=top-40;
                LockWrite(base,call.esp,0xfffffff0u);LockWrite(base,call.esp+4,hero);LockWrite(base,call.esp+8,origin);
                // The explicit button searches all directions. Native range and
                // eligibility still run; a zero direction disables native angle bias.
                LockWrite(base,call.esp+20,4.f);LockWrite(base,call.esp+24,0u);LockWrite(base,call.esp+28,Vector{});
                candidate_rows=0;query_membership=mask;query_controller=proxy;melee_query=true;
                x86_icall(call,base,0x5a3f0);melee_query=false;query_membership=query_controller=0;
                uint32_t handle=0;
                if(call.esp==top&&LockField(base,call.eax,0x134,handle)&&AliveTarget(base,hero,handle,target))MinorityShoulderLockCommit(base,hero,handle);
                else MinorityShoulderLockCommit(base,hero,0);
            }else MinorityShoulderLockCommit(base,hero,0);
            LockWrite(base,ctx.esp-uint32_t(scratch.size()),scratch);
        }else MinorityShoulderLockCommit(base,hero,0);
    }
    uint32_t handle=0;target=0;
    if(MinorityShoulderLockTarget(base,hero,handle))Resolve(base,handle,target);
    ctx.eax=target;return true;
}

bool MinorityShoulderGrabTarget(X86Context& ctx,uint8_t* base,uint32_t hero,uint32_t controller,uint64_t epoch,uint32_t& handle) {
    using namespace shoulder_lock;
    handle=0;Owner current{};float x=0,z=0;
    if(!base||melee_query||grab_query.base||!OwnerFields(base,hero,controller,current,x,z))return false;
    std::array<uint8_t,0x2000> scratch{};
    if(ctx.esp<scratch.size()||!LockRead(base,ctx.esp-uint32_t(scratch.size()),scratch))return false;
    const uint32_t mask=ctx.esp-0x100,proxy=mask-0x80,top=proxy-0x80;
    auto refresh=ctx;refresh.ecx=hero;refresh.esp=top-4;
    LockWrite(base,refresh.esp,0xfffffff0u);x86_icall(refresh,base,0x35c20);
    Vector origin{};
    if(refresh.esp==top&&Position(base,hero,origin)) {
        auto query=[&](const std::array<uint32_t,32>& members) {
            LockWrite(base,mask,members);LockWrite(base,proxy,std::array<uint8_t,0x80>{});
            auto call=ctx;call.ecx=proxy;call.esp=top-40;
            LockWrite(base,call.esp,0xfffffff0u);LockWrite(base,call.esp+4,hero);LockWrite(base,call.esp+8,origin);
            LockWrite(base,call.esp+20,4.f);LockWrite(base,call.esp+24,1u);LockWrite(base,call.esp+28,Vector{x,0,z});
            grab_query={base,hero,proxy,mask};x86_icall(call,base,0x5a3f0);grab_query={};
            uint32_t candidate=0,resolved=0;
            if(call.esp==top&&LockField(base,call.eax,0x134,candidate)&&GrabEligible(base,hero,candidate,resolved)&&resolved==call.eax)handle=candidate;
        };
        std::array<uint32_t,32> members{};uint32_t entity=0;
        if(owner.base==base&&owner.world==current.world&&owner.hero==hero&&owner.controller==controller&&
            owner.handle==current.handle&&owner.input&&owner.epoch==epoch&&GrabEligible(base,hero,owner.target,entity)) {
            const uint32_t slot=(owner.target>>3)&0x3ff;members[slot/32]|=1u<<(slot%32);query(members);
        }
        if(!handle) {
            members={};uint32_t registry=0;
            if(LockRead(base,0x2db9f8,registry)&&registry) {
                for(uint32_t slot=0;slot<1024;++slot) {
                    uint32_t candidate=0,registered=0,resolved=0;
                    if(LockField(base,registry,0xa0+slot*8,registered)&&registered&&
                        LockField(base,registered,0x134,candidate)&&((candidate>>3)&0x3ff)==slot&&
                        GrabEligible(base,hero,candidate,resolved)&&resolved==registered)members[slot/32]|=1u<<(slot%32);
                }
                query(members);
            }
        }
    }
    LockWrite(base,ctx.esp-uint32_t(scratch.size()),scratch);
    return handle!=0;
}

bool MinorityShoulderLockQuery(uint8_t* base) { return (shoulder_lock::grab_query.base&&shoulder_lock::grab_query.base==base)||(shoulder_lock::melee_query&&shoulder_lock::owner.base==base); }

// 5A444: E5250 has returned the automatic sensor membership. Only an explicit
// local query uses the private live registry mask; native queries are untouched.
void MinorityShoulderLockMembership(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock;
    if(grab_query.base&&grab_query.base==base&&ctx.ebp==grab_query.hero&&ctx.esi==grab_query.controller){ctx.eax=grab_query.membership;return;}
    if(MinorityShoulderLockQuery(base)&&ctx.ebp==owner.hero&&ctx.esi==query_controller&&query_membership)ctx.eax=query_membership;
}

bool MinorityShoulderLockCandidate(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock;
    if(grab_query.base&&grab_query.base==base&&ctx.ebp==grab_query.hero){
        uint32_t handle=0,entity=0;
        return !LockField(base,ctx.esi,0x134,handle)||!GrabEligible(base,grab_query.hero,handle,entity)||entity!=ctx.esi;
    }
    if(!MinorityShoulderLockQuery(base)||ctx.ebp!=owner.hero)return false;
    uint32_t handle=0,target=0;MinorityLockView view{};
    if(!MinorityShoulderLockView(base,owner.hero,owner.controller,view)||view.mode!=MinorityLockMode::Acquire)return true;
    const bool alive=LockField(base,ctx.esi,0x134,handle)&&AliveTarget(base,owner.hero,handle,target)&&target==ctx.esi;
    // Original first-pass35C20 has now refreshed every enumerated world pose.
    // Skip far-away visibility queries with slack; native4-unit range remains exact.
    Vector a{},b{};
    const bool nearby=alive&&Position(base,owner.hero,a)&&Position(base,ctx.esi,b)&&
        std::hypot(double(b.x)-a.x,double(b.y)-a.y,double(b.z)-a.z)<=5.0;
    const bool visible=nearby&&MinorityShoulderLockVisible(ctx,base,owner.hero,ctx.esi);
    CandidateTrace(base,ctx.esi,handle,alive,nearby?int(visible):-1);
    return !visible;
}

// All native eligibility and range checks precede this final score comparison.
// Replace only the ranking; native iteration and selected-record ownership remain.
void MinorityShoulderLockDistance(X86Context& ctx,uint8_t* base) {
    using namespace shoulder_lock;
    if(grab_query.base&&grab_query.base==base)return;
    float distance=0;uint32_t handle=0,target=0;
    if(!MinorityShoulderLockQuery(base)||ctx.ebp!=owner.hero||
       !LockField(base,ctx.esi,0x134,handle)||!AliveTarget(base,owner.hero,handle,target)||target!=ctx.esi||
       !LockField(base,ctx.esp,0x14,distance)||!std::isfinite(distance)||distance<0)return;
    X87_ST(0)=1.0/(1.0+distance);
}
