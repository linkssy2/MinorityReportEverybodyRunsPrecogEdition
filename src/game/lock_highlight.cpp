#include "shoulder_lock.h"
#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"
#include "xdk/d3d8.h"
#include <array>
#include <cstdlib>
#include <cstring>

namespace lock_highlight {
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
    return object && object<=UINT32_MAX-offset && Read(base,object+offset,value);
}
struct Model {
    uint8_t* base=nullptr;
    uint32_t submission=0,render=0,model=0,actor=0,handle=0;
};
struct Scope {
    uint8_t* base=nullptr;
    uint32_t stack=0,node=0,packet=0,callback=0;
    std::array<float,4> previous{};
    bool accented=false;
};
constexpr std::array<float,4> accent{1.f,.12f,.10f,.55f};
thread_local std::array<Model,64> models{};
thread_local size_t model_count=0;
thread_local std::array<Scope,32> scopes{};
thread_local size_t depth=0,overflow=0;
thread_local std::array<float,4> overflow_previous{};

bool TraceEnabled() {
    static const bool enabled=[] {const char* v=diag::Environment("MR_CAMERA_TRACE");return v&&!std::strcmp(v,"1");}();
    return enabled;
}
struct FrameTrace {
    uint32_t target=0,actor=0,tags=0,meshes=0,scenes=0,tag_reject=0,mesh_reject=0;
    uint32_t primary=0,zwrite=0,no_zwrite=0,mode2=0,light_passes=0;
};
thread_local FrameTrace trace_frame{};
thread_local uint64_t trace_frame_number=0;
thread_local uint32_t trace_last_actor=0,trace_last_target=0,trace_last_presence=0;
thread_local unsigned trace_frame_rows=0;

void NextTraceFrame() {
    if (!TraceEnabled()) return;
    const auto& f=trace_frame;
    const uint32_t presence=(f.tags?1u:0u)|(f.meshes?2u:0u)|(f.zwrite?4u:0u);
    const bool relevant=f.tags || f.meshes || trace_last_presence || f.tag_reject || f.mesh_reject;
    if (relevant && trace_frame_rows<512 && (trace_frame_number<=3 ||
        trace_frame_number%60==0 || presence!=trace_last_presence)) {
        ++trace_frame_rows;
        LOGR("CAMERA event=manual_lock_outline_frame frame=%llu target=%08X actor=%08X tags=%u meshes=%u scenes=%u tag_reject=%u mesh_reject=%u primary=%u zwrite=%u no_zwrite=%u mode2=%u lights=%u",
            static_cast<unsigned long long>(trace_frame_number),f.target?f.target:trace_last_target,
            f.actor?f.actor:trace_last_actor,f.tags,f.meshes,f.scenes,f.tag_reject,f.mesh_reject,
            f.primary,f.zwrite,f.no_zwrite,f.mode2,f.light_passes);
    }
    trace_last_presence=presence;trace_frame={};++trace_frame_number;
}

bool Selected(uint8_t* base,uint32_t actor,uint32_t& handle) {
    uint32_t world=0,hero=0,actual=0,registry=0,entity=0,generation=0;
    if (!pc::ShoulderCameraEnabled() || !Read(base,0x2dafe8,world) ||
        !Field(base,world,0x110,hero) || !hero || actor==hero ||
        !MinorityShoulderLockTarget(base,hero,handle) || !handle ||
        !Field(base,actor,0x134,actual) || actual!=handle ||
        !Read(base,0x2db9f8,registry)) return false;
    const uint32_t slot=((handle>>3)&0x3ff)*8;
    return Field(base,registry,0xa0+slot,entity) && entity==actor &&
        Field(base,registry,0xa4+slot,generation) && generation==(handle>>13);
}
void Trace(const char* event,uint32_t actor,uint32_t handle,uint32_t submission,
           uint32_t packet,uint32_t callback) {
    static thread_local unsigned rows=0;
    if (TraceEnabled() && rows<96) {
        ++rows;
        LOGR("CAMERA event=%s actor=%08X target=%08X submission=%08X packet=%08X callback=%08X",
             event,actor,handle,submission,packet,callback);
    }
}
}

// Native 1EB9F0 starts a fresh submission arena. Ownership never survives reuse.
void MinorityShoulderHighlightReset(X86Context&,uint8_t*) {
    using namespace lock_highlight;
    NextTraceFrame();
    model_count=0;depth=0;overflow=0;
    d3d::SwapDrawAccent({});
}

// 1ECF10 has copied the complete original packet. Its saved ESI is the actor
// only for these two exact 4ED40 callers. No guest packet or material is edited.
void MinorityShoulderHighlightTag(X86Context& ctx,uint8_t* base) {
    using namespace lock_highlight;
    for (size_t i=0;i<model_count;++i) {
        if (models[i].base==base && models[i].submission==ctx.ebx) {
            models[i]=models[--model_count];break;
        }
    }
    const uint32_t aligned=ctx.ebp&~15u;
    uint32_t caller=0,actor=0,handle=0,render=0,model=0,actual_model=0;
    if (aligned<0x150 || ctx.esp!=aligned-0x150 ||
        !Field(base,ctx.ebp,4,caller) || (caller!=0x4ef9c && caller!=0x4f13c) ||
        !Field(base,ctx.esp,4,actor)) return;
    if (!Selected(base,actor,handle)) {
        if (TraceEnabled() && actor==trace_last_actor) ++trace_frame.tag_reject;
        return;
    }
    if (!Read(base,0x2d98ac,render) || !render ||
        !Field(base,ctx.ebp,8,model) || !model ||
        !Field(base,ctx.ebx,0xc0,actual_model) || actual_model!=model ||
        model_count==models.size()) return;
    models[model_count++]={base,ctx.ebx,render,model,actor,handle};
    if (TraceEnabled()) {
        ++trace_frame.tags;trace_frame.target=trace_last_target=handle;
        trace_frame.actor=trace_last_actor=actor;
    }
    Trace("manual_lock_accent_tag",actor,handle,ctx.ebx,0,0);
}

// Both native opaque/transparent queue dispatches arrive after pushing the
// mesh packet argument. The renderer snapshots the accent with each GPU draw.
void MinorityShoulderHighlightBegin(X86Context& ctx,uint8_t* base) {
    using namespace lock_highlight;
    if (depth==scopes.size()) {
        const auto previous=d3d::SwapDrawAccent({});
        if (!overflow++) overflow_previous=previous;
        return;
    }
    Scope scope{};scope.base=base;scope.stack=ctx.esp;scope.node=ctx.esi;
    uint32_t type=0,argument=0,submission=0,mesh=0,callback=0,render=0,model=0;
    const Model* selected=nullptr;
    if (Field(base,ctx.esi,4,type) && type==1 &&
        Field(base,ctx.esi,0x14,scope.packet) && Read(base,ctx.esp,argument) && argument==scope.packet &&
        Field(base,ctx.esi,0x10,scope.callback) && scope.callback &&
        Read(base,scope.packet,submission) && Field(base,scope.packet,4,mesh) &&
        Field(base,mesh,0x3c,callback) && callback==scope.callback &&
        Read(base,0x2d98ac,render) && Field(base,submission,0xc0,model)) {
        for (size_t i=0;i<model_count;++i) {
            const auto& candidate=models[i];uint32_t handle=0;
            if (candidate.base==base && candidate.submission==submission && candidate.render==render &&
                candidate.model==model) {
                if (Selected(base,candidate.actor,handle) && handle==candidate.handle) selected=&candidate;
                else if (TraceEnabled()) ++trace_frame.mesh_reject;
                break;
            }
        }
    }
    scope.accented=selected!=nullptr;
    scope.previous=d3d::SwapDrawAccent(scope.accented?accent:std::array<float,4>{});
    scopes[depth++]=scope;
    if (selected && TraceEnabled()) ++trace_frame.meshes;
    if (selected) Trace("manual_lock_accent_mesh",selected->actor,selected->handle,
                        submission,scope.packet,scope.callback);
}

// Original 1E7110 has completed its primary mesh draw. Its additional light
// passes redraw this same owned mesh, so keep coverage until the callback ends.
void MinorityShoulderHighlightPrimaryEnd(X86Context& ctx,uint8_t* base) {
    using namespace lock_highlight;
    uint32_t packet=0;
    if (overflow || !depth) return;
    auto& scope=scopes[depth-1];
    if (scope.base==base && scope.callback==0x1e7110 && scope.accented &&
        Field(base,ctx.ebp,8,packet) && packet==scope.packet) {
        if (TraceEnabled()) {
            uint32_t zwrite=0,mode=0,lighting=0;uint8_t lights=0;
            ++trace_frame.primary;
            if (Read(base,0x2f79c8,zwrite)) {
                if (zwrite) ++trace_frame.zwrite;else ++trace_frame.no_zwrite;
            }
            if (Read(base,0x2d9978,mode) && mode==2) ++trace_frame.mode2;
            if (Field(base,packet,0xc,lighting) && Field(base,lighting,0x16,lights))
                trace_frame.light_passes+=lights;
        }
    }
}
void MinorityShoulderHighlightEnd(X86Context& ctx,uint8_t* base) {
    using namespace lock_highlight;
    if (overflow) {
        if (!--overflow) d3d::SwapDrawAccent(overflow_previous);
        return;
    }
    if (!depth) {d3d::SwapDrawAccent({});return;}
    const auto scope=scopes[--depth];
    if (scope.base!=base || scope.stack!=ctx.esp || scope.node!=ctx.esi) {
        depth=0;d3d::SwapDrawAccent({});return;
    }
    d3d::SwapDrawAccent(scope.previous);
}

// Both queues for the current native scene are complete. Queue the union-mask
// contour before the next scene context (including the separate gameplay HUD).
void MinorityShoulderHighlightFinish(X86Context&,uint8_t*) {
    if (lock_highlight::TraceEnabled()) ++lock_highlight::trace_frame.scenes;
    d3d::FinishDrawOutline();
}
