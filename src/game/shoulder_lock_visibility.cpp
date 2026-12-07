// Explicit lock queries use the same world/entity occlusion test as native guns.
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"
#include <array>
#include <cmath>
#include <cstring>
#include <initializer_list>

namespace shoulder_lock_visibility {
struct Point { float x,y,z; };
template<class T> bool Read(uint8_t* base,uint32_t address,T& value) {
    if(!address||address>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t end=address+sizeof(T)-1;
    for(uint32_t page=address&~(mem::kPage-1);;page+=mem::kPage){
        if(!mem::IsCommitted(page))return false;
        if(page==(end&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+address,sizeof(value));return true;
}
template<class T> void Write(uint8_t* base,uint32_t address,const T& value){std::memcpy(base+address,&value,sizeof(value));}
bool Call(const X86Context& original,uint8_t* base,uint32_t top,uint32_t function,uint32_t object,
          std::initializer_list<uint32_t> args,uint32_t& result) {
    auto c=original;c.ecx=object;c.esp=top-uint32_t((args.size()+1)*4);
    Write(base,c.esp,0xfffffff0u);uint32_t offset=4;
    for(uint32_t value:args){Write(base,c.esp+offset,value);offset+=4;}
    x86_icall(c,base,function);result=c.eax;return c.esp==top;
}
bool Finite(Point p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
}

static bool LockVisible(X86Context& outer,uint8_t* base,uint32_t hero,uint32_t target,uint32_t original_from) {
    using namespace shoulder_lock_visibility;
    std::array<uint8_t,0x2000> scratch{};
    if(!hero||!target||hero==target||outer.esp<scratch.size()||!Read(base,outer.esp-uint32_t(scratch.size()),scratch))return false;
    const uint32_t low=outer.esp-uint32_t(scratch.size()),top=outer.esp-0x400;
    const uint32_t query=outer.esp-0x240,from=outer.esp-0x80,to=outer.esp-0x70;
    uint32_t result=0;Point a{},b{};bool visible=false;
    const bool origin_valid=original_from?Read(base,original_from,a)&&Finite(a):
        Call(outer,base,top,0x2ab30,hero,{from},result)&&result==from&&Read(base,from,a)&&Finite(a);
    if(origin_valid)Write(base,from,a);
    if(origin_valid&&
       Call(outer,base,top,0x2ab30,target,{to},result)&&result==to&&Read(base,to,b)&&Finite(b)&&
       Call(outer,base,top,0x5b800,query,{hero,target},result)&&result==query){
        Write(base,query,0x2877b8u);
        visible=Call(outer,base,top,0x153ec0,query,{from,to},result)&&!(result&0xff);
    }
    Write(base,low,scratch);return visible;
}
bool MinorityShoulderLockVisible(X86Context& outer,uint8_t* base,uint32_t hero,uint32_t target) {
    return LockVisible(outer,base,hero,target,0);
}
bool MinorityShoulderLockVisibleFrom(X86Context& outer,uint8_t* base,uint32_t hero,uint32_t target,uint32_t original_from) {
    return original_from&&LockVisible(outer,base,hero,target,original_from);
}
