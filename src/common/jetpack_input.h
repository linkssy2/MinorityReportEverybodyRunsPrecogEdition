#pragma once
#include "kernel/memory.h"
#include <cstdint>
#include <cstring>

namespace jetpack_input {
template<class T> bool Read(uint8_t* base, uint32_t address, T& value) {
    if (!base || !address || address > UINT32_MAX - (sizeof(T) - 1)) return false;
    const uint32_t end = address + sizeof(T) - 1;
    for (uint32_t page = address & ~(mem::kPage - 1);;) {
        if (!mem::IsCommitted(page)) return false;
        if (page == (end & ~(mem::kPage - 1))) break;
        page += mem::kPage;
    }
    std::memcpy(&value, base + address, sizeof(value));
    return true;
}
template<class T> bool Field(uint8_t* base, uint32_t object, uint32_t offset, T& value) {
    return object && object <= UINT32_MAX - offset && Read(base, object + offset, value);
}
inline bool Active(uint8_t* base, bool& controller_invert) {
    uint32_t manager=0,outer=0,flow=0,vtable=0,phase=0,world=0,hero=0,body=0,state=0,profile=0;
    uint8_t render_flags=0,invert=0;
    // Native 52C90 admits flight only for body state 2A; 52D48 reads profile+595.
    if (!Read(base,0x2df858,manager) || !Read(base,manager,outer) || outer!=3 ||
        !Field(base,manager,0x10,flow) || !Read(base,flow,vtable) || vtable!=0x2896e4 ||
        !Field(base,flow,0xc,phase) || phase!=3 ||
        !Field(base,flow,0x16,render_flags) || (render_flags&2) ||
        !Read(base,0x2dafe8,world) || !Field(base,world,0x110,hero) ||
        !Field(base,hero,0x130,body) || !Field(base,body,0x30,state) || state!=0x2a ||
        !Read(base,0x2dbd0c,profile) || !Field(base,profile,0x595,invert) || invert>1) return false;
    controller_invert=invert!=0;
    return true;
}
}
