#include "cpu/x86_context.h"
#include "kernel/memory.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
template<class T> bool AimRead(uint8_t* base,uint32_t p,T& value){
    if(!base||!p||p>UINT32_MAX-sizeof(T)+1)return false;
    for(uint32_t page=p&~(mem::kPage-1);;page+=mem::kPage){
        if(!mem::IsCommitted(page))return false;
        if(page==((p+sizeof(T)-1)&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+p,sizeof(T));return true;
}
}

void MinorityFirearmAimConvergence(X86Context& ctx,uint8_t* base){
    uint32_t caller=0,world=0,hero=0,body=0,proc=0,owner=0,handle=0,registry=0,generation=0,begin=0,end=0;
    // 136688 follows native angular-distance measurement, before dt*speed.
    // Restrict it to the two local firearm aim mixers in original12B3xx.
    if(!AimRead(base,ctx.esp+4,caller)||(caller!=0x12b3d3&&caller!=0x12b3fa&&caller!=0x12b40e)||
       !AimRead(base,0x2dafe8,world)||!AimRead(base,world+0x110,hero)||!hero||
       !AimRead(base,hero+0x130,body)||!AimRead(base,body+0x140,proc)||!proc||
       !AimRead(base,proc+4,owner)||owner!=hero||(ctx.esi!=proc+0x44&&ctx.esi!=proc+0x64)||
       !AimRead(base,hero+0x134,handle)||!handle||!AimRead(base,0x2db9f8,registry)||
       !AimRead(base,registry+0xa0+((handle>>3)&0x3ff)*8,owner)||owner!=hero||
       !AimRead(base,registry+0xa4+((handle>>3)&0x3ff)*8,generation)||generation!=(handle>>13)||
       !AimRead(base,ctx.esi,begin)||!AimRead(base,ctx.esi+4,end)||!begin||end<begin||
       (end-begin)%0x40||(end-begin)/0x40>128)return;
    double minimum=1;
    for(uint32_t p=begin;p<end;p+=0x40){
        float q[8]{};if(!AimRead(base,p+4,q))return;
        double dot=0,a=0,b=0;
        for(unsigned i=0;i<4;++i){
            if(!std::isfinite(q[i])||!std::isfinite(q[i+4]))return;
            dot+=double(q[i])*q[i+4];a+=double(q[i])*q[i];b+=double(q[i+4])*q[i+4];
        }
        if(a<=0||b<=0)return;
        // Packed/native rotations are not exactly unit length. Raw dot leaves
        // a false angle even for identical poses, blocking high-FPS readiness.
        minimum=std::min(minimum,std::clamp(std::abs(dot)/std::sqrt(a*b),0.0,1.0));
    }
    float original=0;if(!AimRead(base,ctx.esi+0x1c,original))return;
    const float angle=float(std::acos(minimum));
    std::memcpy(base+ctx.esi+0x1c,&angle,sizeof(angle));
}
