#include "app/app.h"
#include "common/pc_controls.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"
#include "core/log.h"
#include "xdk/d3d8.h"
#include <array>
#include <cstring>
#include <cstdlib>

namespace {
template<class T> bool Read(uint8_t* base,uint32_t address,T& value){
    if(!base||!address||address>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t end=address+sizeof(T)-1;
    for(uint32_t page=address&~(mem::kPage-1);;page+=mem::kPage){
        if(!mem::IsCommitted(page))return false;
        if(page==(end&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+address,sizeof(value));return true;
}
template<class T> bool Field(uint8_t* b,uint32_t a,uint32_t offset,T& value){
    return a&&a<=UINT32_MAX-offset&&Read(b,a+offset,value);
}
}

// Original 1E58CA lies between the opaque and blended native scene queues.
void MinorityAmbientOcclusionWorldPass(X86Context&,uint8_t* base){
    if(!app::Get().ambient_occlusion)return;
    uint32_t manager=0,outer=0,flow=0,vtable=0,state=0,render=0,world=0,hero=0;
    uint8_t orthographic=1,flags=0;std::array<float,16> projection{};
    if(!Read(base,0x2df858,manager)||!Read(base,manager,outer)||outer!=3||
       !Field(base,manager,0x10,flow)||!Read(base,flow,vtable)||vtable!=0x2896e4||
       !Field(base,flow,0xc,state)||state!=3||!Field(base,flow,0x16,flags)||(flags&2)||
       !Read(base,0x2dafe8,world)||!Field(base,world,0x110,hero)||!hero||
       !Read(base,0x2d98ac,render)||!Field(base,render,0x250,orthographic)||orthographic||
       !Field(base,render,0x40,projection))return;
    // 1E7500 writes the actual scene projection here, including the PC FOV/aim adjustment.
    static const bool trace = diag::Environment("MR_AO_TRACE") != nullptr;
    static unsigned reports = 0;
    if (trace && reports++ < 80) {
        uint32_t opaque=0, blended=0, child=0, sibling=0;
        Field(base,render,0x1f4,opaque); Field(base,render,0x1f8,blended);
        Field(base,render,0x108,child); Field(base,render,0x104,sibling);
        LOGR("AO scene render=%08X opaque=%08X blended=%08X child=%08X sibling=%08X projection=%.3f,%.3f",
            render,opaque,blended,child,sibling,projection[0],projection[5]);
    }
    // The native render tree also visits empty containers and blended-only
    // effect layers. Reapplying AO there shadows the same world repeatedly and
    // darkens already-drawn transparency. Each nonempty opaque queue owns its
    // own projection/viewport; do not use a global once-per-frame latch.
    uint32_t opaque = 0;
    if (!Field(base,render,0x1f4,opaque) || !opaque) return;
    d3d::ApplyAmbientOcclusion(projection);
}

// Both native LENSFLARE and LIGHT_GLOW entries skip before queueing their draw.
bool MinorityHideLensFlare(X86Context&, uint8_t*) {
    return !pc::LensFlareEnabled();
}
