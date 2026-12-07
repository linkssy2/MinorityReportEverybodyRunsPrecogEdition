#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"
#include "core/log.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ammo_drops {
template<class T> bool Read(uint8_t* b,uint32_t a,T& v){
    if(!b||!a||a>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t end=a+sizeof(T)-1;
    for(uint32_t p=a&~(mem::kPage-1);;p+=mem::kPage){
        if(!mem::IsCommitted(p))return false;
        if(p==(end&~(mem::kPage-1)))break;
    }
    std::memcpy(&v,b+a,sizeof(v));return true;
}
template<class T> bool Field(uint8_t* b,uint32_t o,uint32_t d,T& v){return o&&o<=UINT32_MAX-d&&Read(b,o+d,v);}
bool Resolve(uint8_t* b,uint32_t h,uint32_t& entity){
    uint32_t registry=0,generation=0,back=0;const uint32_t slot=((h>>3)&0x3ff)*8;
    return h&&Read(b,0x2db9f8,registry)&&Field(b,registry,0xa0+slot,entity)&&entity&&
        Field(b,registry,0xa4+slot,generation)&&generation==(h>>13)&&Field(b,entity,0x134,back)&&back==h;
}
bool Firearm(uint32_t tag){
    switch(tag){case 0x5347554e:case 0x50435246:case 0x4d414348:case 0x534d464c:case 0x474c4348:case 0x534b474c:return true;}
    return false;
}
uint32_t Gun(uint8_t* b,uint32_t actor){
    uint32_t controller=0,node=0;
    if(!Field(b,actor,0x13c,controller)||!Field(b,controller,0x14,node))return 0;
    for(unsigned n=0;node&&node!=controller+0x18&&n<128;++n){
        uint32_t type=0,next=0;
        if(!Read(b,node,next)||!Field(b,node,8,type))return 0;
        if(type==0x2f&&node>=4){
            uint32_t items=0,count=0;
            if(!Field(b,node-4,0x10,items)||!Field(b,node-4,0x14,count)||count>30)return 0;
            for(uint32_t i=0;i<count;++i){
                uint32_t h=0,weapon=0,props=0,tag=0;
                if(Field(b,items,i*12+4,h)&&Resolve(b,h,weapon)&&Field(b,weapon,0x140,props)&&Field(b,props,8,tag)&&Firearm(tag))return tag;
            }
            return 0;
        }
        if(next==node)return 0;
        node=next;
    }
    return 0;
}
uint32_t Template(uint8_t* b,uint32_t desired,bool fallback){
    uint32_t registry=0,node=0,first=0;
    if(!Read(b,0x2daf80,registry)||!Field(b,registry,4,node))return 0;
    for(unsigned i=0;node&&i<4096;++i){
        uint32_t next=0,kind=0,factory=0,tag=0;int amount=0;
        if(node<4||!Read(b,node,next))return 0;
        const uint32_t p=node-4;
        if(Field(b,p,0x14,factory)&&factory==11&&Field(b,p,0x28,kind)&&kind==8&&
           Field(b,p,0xdc,tag)&&Firearm(tag)&&Field(b,p,0xd4,amount)&&amount>0){
            if(tag==desired)return p;
            if(!first)first=p;
        }
        if(next==node)return 0;
        node=next;
    }
    return fallback?first:0;
}
}

// Original119B3 runs only after a new corpse entry, never on repeated add/update.
void MinorityEnemyAmmoDrop(X86Context& ctx,uint8_t* base){
    using namespace ammo_drops;
    uint32_t world=0,hero=0,handle=0,actual=0,props=0,kind=0,tag=0,flags=0,body=0,manager=0,owner=0;
    float health=0;std::array<float,3> position{};
    if(!Read(base,0x2dafe8,world)||!Field(base,world,0x110,hero)||!hero||ctx.esi==hero||
       !Read(base,0x2dae7c,manager)||!Field(base,ctx.esp,4,owner)||owner!=manager||
       !Field(base,ctx.esi,0x134,handle)||!Resolve(base,handle,actual)||actual!=ctx.esi||
       !Field(base,ctx.esi,0x130,body)||!body||!Field(base,ctx.esi,0x144,flags)||!(flags&0x4000000)||
       !Field(base,ctx.esi,0x154,health)||!std::isfinite(health)||health>0||
       !Field(base,ctx.esi,0x140,props)||!Field(base,props,0x28,kind)||(kind!=1&&kind!=2)||
       !Field(base,props,8,tag)||!Field(base,ctx.esi,0x54,actual)||
       !Field(base,actual,0x30,position))return;
    for(float v:position)if(!std::isfinite(v))return;
    const bool robot=tag==0x424f5431;
    uint32_t weapon=Gun(base,ctx.esi);
    if(!weapon&&!robot)return;
    if(!weapon)weapon=Gun(base,hero);
    const uint32_t pickup_props=Template(base,weapon,robot);
    if(!pickup_props){LOGR("AMMO_DROP no_loaded_template victim=%08X weapon=%08X robot=%u",handle,weapon,unsigned(robot));return;}
    std::array<uint8_t,0x400> saved{};
    if(ctx.esp<saved.size()||!Read(base,ctx.esp-uint32_t(saved.size()),saved))return;
    const uint32_t header=ctx.esp-0xc0,name=ctx.esp-0x80,start=ctx.esp-0x100;
    std::array<uint8_t,0x30> record{};const float one=1.f;
    std::memcpy(record.data()+8,position.data(),12);std::memcpy(record.data()+0x14,&one,4);
    std::memcpy(base+header,record.data(),record.size());
    char label[48];std::snprintf(label,sizeof(label),"PC_AMMO_%08X",handle);
    std::memcpy(base+name,label,std::strlen(label)+1);
    auto call=ctx;call.esp=start-20;
    const uint32_t args[]{0xfffffff0u,header,name,pickup_props,0};std::memcpy(base+call.esp,args,sizeof(args));
    x86_icall(call,base,0x7c680);
    const uint32_t pickup=call.eax;uint32_t component=0,vt=0;
    if(pickup&&Field(base,pickup,0x13c,component)&&Read(base,component,vt)&&vt==0x2878e4){
        position[1]+=.5f;std::memcpy(base+header,position.data(),12);
        call=ctx;call.ecx=component;call.esp=start-16;
        const uint32_t drop[]{0xfffffff0u,pickup,header,header};std::memcpy(base+call.esp,drop,sizeof(drop));
        x86_icall(call,base,0x5ef30);
        LOGR("AMMO_DROP spawned victim=%08X pickup=%08X definition=%08X robot=%u",handle,pickup,pickup_props,unsigned(robot));
    }else LOGR("AMMO_DROP creation_failed victim=%08X definition=%08X",handle,pickup_props);
    std::memcpy(base+ctx.esp-uint32_t(saved.size()),saved.data(),saved.size());
}
