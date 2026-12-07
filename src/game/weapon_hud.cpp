#include "../common/fist_icon.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "weapon_magazine.h"
#include "../common/pc_controls.h"
#include "kernel/memory.h"
#include <array>
#include <cmath>
#include <cstring>

namespace weapon_hud {
template<class T> bool Read(uint8_t* base,uint32_t address,T& value) {
    if (!base || !address || address > UINT32_MAX-(sizeof(T)-1)) return false;
    const uint32_t last=(address+sizeof(T)-1)&~(mem::kPage-1);
    for (uint32_t page=address&~(mem::kPage-1);;page+=mem::kPage) {
        if (!mem::IsCommitted(page)) return false;
        if (page==last) break;
    }
    std::memcpy(&value,base+address,sizeof(value));return true;
}
template<class T> bool Field(uint8_t* base,uint32_t object,uint32_t offset,T& value) {
    return object && object<=UINT32_MAX-offset && Read(base,object+offset,value);
}
template<class T> void Write(uint8_t* base,uint32_t address,const T& value) {
    std::memcpy(base+address,&value,sizeof(value));
}
using fist_icon::fist;
}

bool MinorityUnarmedWeaponHud(X86Context& original,uint8_t* base) {
    using namespace weapon_hud;
    uint32_t world=0,hero=0,controller=0,handle=0,registry=0,registered=0,generation=0,flags=0;
    uint32_t flow=0,outer=0,child=0,inner=0,hud=0,icon_vtable=0;
    int32_t suppressed=0;
    std::array<float,2> scale{},size{};
    if (!pc::ShoulderCameraEnabled() || !Read(base,0x2df858,flow) || !Read(base,flow,outer) || outer!=3 ||
        !Field(base,flow,0x10,child) || !Field(base,child,0xc,inner) || (inner!=3 && inner!=5) ||
        !Read(base,0x2dafe8,world) || !Field(base,world,0x110,hero) ||
        !Field(base,hero,0x13c,controller) || controller!=original.edi ||
        !Field(base,hero,0x134,handle) || !handle || !Read(base,0x2db9f8,registry) ||
        !Field(base,registry,0xa0+((handle>>3)&0x3ff)*8,registered) || registered!=hero ||
        !Field(base,registry,0xa4+((handle>>3)&0x3ff)*8,generation) || generation!=(handle>>13) ||
        !Field(base,controller,4,flags) || (flags&0x40000) ||
        !Read(base,0x2ef9cc,hud) || !Field(base,hud,0xc,suppressed) || suppressed>0 ||
        !Field(base,hud,4,scale) || !Field(base,hud,0xa0,icon_vtable) || icon_vtable!=0x28f834 ||
        !Field(base,hud,0xa8,size)) return false;
    for (float value : {scale[0],scale[1],size[0],size[1]})
        if (!std::isfinite(value) || value<=0 || value>4096) return false;

    std::array<uint8_t,4096> saved{};
    if (original.esp<saved.size() || !Read(base,original.esp-uint32_t(saved.size()),saved)) return false;
    const uint32_t scratch=original.esp-uint32_t(saved.size()),call_sp=scratch+2048,position=scratch+3072,quad=scratch+3104;
    struct Restore {uint8_t* at;const std::array<uint8_t,4096>& bytes;~Restore(){std::memcpy(at,bytes.data(),bytes.size());}} restore{base+scratch,saved};
    X86Context call;std::memcpy(&call,&original,sizeof(call));
    const auto invoke=[&](uint32_t address,uint32_t argument) {
        call.esp=call_sp-8;Write(base,call.esp,uint32_t(0xfffffff0));Write(base,call.esp+4,argument);
        x86_icall(call,base,address);
        return call.esp==call_sp-4 && call.top==original.top;
    };
    if (!invoke(0x1cb390,position)) return false; // Same origin and widescreen safe area as the selected gun.
    std::array<float,2> origin{};float inset_x=0,inset_y=0;
    if (!Read(base,position,origin) || !Read(base,0x2bdcf8,inset_x) || !Read(base,0x2bdcfc,inset_y)) return false;
    for (float value : {origin[0],origin[1],inset_x,inset_y})
        if (!std::isfinite(value) || std::abs(value)>8192) return false;
    if (!invoke(0x1ee020,quad)) return false; // Original untextured quad defaults and current render context.
    constexpr unsigned order[]={0,1,3,2};
    for (const auto& shape:fist) {
        for (unsigned i=0;i<4;++i) {
            const unsigned j=order[i];
            // Centre the half-size fist within the existing weapon slot.
            const float x=(origin[0]+(32.f+shape.xy[j*2]*0.5f)*size[0]/128.f)*scale[0]+inset_x;
            const float y=(origin[1]+(32.f+shape.xy[j*2+1]*0.5f)*size[1]/128.f)*scale[1]+inset_y;
            Write(base,quad+i*20,x);Write(base,quad+i*20+4,y);Write(base,quad+i*20+16,shape.color);
        }
        if (!invoke(0x1e23f0,quad)) return false; // Queue owns a copy, never a pointer into scratch storage.
    }
    return true; // Skip only gun/ammo/carousel drawing; the remaining native HUD still runs.
}

void MinorityWeaponAmmoHud(X86Context& ctx, uint8_t* base) {
    if (!base || ctx.ebx == 0x42424154) return;
    int loaded = 0, reserve = 0;
    if (!MinorityWeaponAmmoDisplay(base, ctx.esi, ctx.edi, int(ctx.eax), loaded, reserve)) return;
    // Feed the original numeric formatter; its font, slash, colour and placement stay native.
    ctx.ebp = uint32_t(loaded);
    ctx.eax = uint32_t(reserve);
}
