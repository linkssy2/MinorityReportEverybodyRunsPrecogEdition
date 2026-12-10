#include "cpu/x86_context.h"
#include "kernel/memory.h"
#include <cmath>
#include <cstring>

namespace {
template<class T> bool Read(uint8_t* base,uint32_t p,T& value) {
    if(!base||!p||p>UINT32_MAX-sizeof(T)+1)return false;
    for(uint32_t page=p&~(mem::kPage-1);;page+=mem::kPage){
        if(!mem::IsCommitted(page))return false;
        if(page==((p+sizeof(T)-1)&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+p,sizeof(T));return true;
}
struct Ledge {
    uint32_t hero=0,handle=0,state=0,edge=0,pose=0;
    float endpoints[4]{},position[3]{};
};
bool Get(uint8_t* base,Ledge& l) {
    uint32_t world=0,body=0,value=0,other=0;
    if(!Read(base,0x2dafe8,world)||!Read(base,world+0x110,l.hero)||!l.hero||
       !Read(base,l.hero+0x134,l.handle)||!l.handle||
       !Read(base,l.hero+0x130,body)||!Read(base,body+0x30,value)||value!=6||
       !Read(base,body+0x4c,l.state)||!Read(base,l.state,value)||value!=0x28cef8||
       !Read(base,l.state+0x28,value)||value>2||
       !Read(base,l.state+8,l.edge)||!Read(base,l.state+0x18,other)||l.edge!=other||
       !Read(base,l.edge+0x24,value)||value||!Read(base,l.edge,l.endpoints)||
       !Read(base,l.hero+0x54,l.pose)||!Read(base,l.pose+0x30,l.position))return false;
    for(float v:l.endpoints)if(!std::isfinite(v))return false;
    for(float v:l.position)if(!std::isfinite(v))return false;
    return std::hypot(double(l.endpoints[2])-l.endpoints[0],double(l.endpoints[3])-l.endpoints[1])>0;
}
struct Contact {
    uint8_t* base=nullptr;Ledge ledge{};uint32_t stack=0;
    double nx=0,nz=0,before=0,depth=0;bool resolved=false;
};
thread_local Contact contact;
bool Same(const Ledge& a,const Ledge& b) {
    return a.hero==b.hero&&a.handle==b.handle&&a.state==b.state&&a.edge==b.edge&&
        std::memcmp(a.endpoints,b.endpoints,sizeof(a.endpoints))==0;
}
}

void MinorityLedgeContactBegin(X86Context& ctx,uint8_t* base) {
    uint32_t world=0,hero=0,owner=0;
    if(!Read(base,0x2dafe8,world)||!Read(base,world+0x110,hero)||
       !Read(base,ctx.ecx+4,owner)||owner!=hero)return;
    Ledge l;
    if(!Get(base,l)){contact={};return;}
    if(contact.base!=base||!Same(l,contact.ledge)) {
        contact={};contact.base=base;contact.ledge=l;
        const double dx=double(l.endpoints[2])-l.endpoints[0],dz=double(l.endpoints[3])-l.endpoints[1];
        const double length=std::hypot(dx,dz);
        contact.nx=-dz/length;contact.nz=dx/length;
        if((l.position[0]-l.endpoints[0])*contact.nx+(l.position[2]-l.endpoints[1])*contact.nz<0){contact.nx=-contact.nx;contact.nz=-contact.nz;}
    }
    contact.stack=ctx.esp;
    contact.before=l.position[0]*contact.nx+l.position[2]*contact.nz;
}

void MinorityLedgeContactEnd(X86Context& ctx,uint8_t* base) {
    if(contact.base!=base||contact.stack!=ctx.esp)return;
    contact.stack=0;Ledge l;
    if(!Get(base,l)||!Same(l,contact.ledge)){contact={};return;}
    const double after=l.position[0]*contact.nx+l.position[2]*contact.nz;
    if(after>contact.before+0.00001) {
        contact.depth=after;contact.resolved=true;
    }
}

void MinorityLedgeContactTarget(X86Context& ctx,uint8_t* base) {
    Ledge l;uint32_t hero=0,target=0;float position[3]{};
    if(contact.base!=base||!contact.resolved||!Get(base,l)||!Same(l,contact.ledge)||ctx.esi!=l.state||
       !Read(base,ctx.esp,hero)||hero!=l.hero||!Read(base,ctx.esp+4,target)||!Read(base,target,position))return;
    for(float v:position)if(!std::isfinite(v))return;
    // Keep the wall clearance already resolved by native collision. Reapplying
    // the hand pose inside the wall creates a sideways push on every frame.
    const double inward=contact.depth-(position[0]*contact.nx+position[2]*contact.nz);
    if(inward<=0)return;
    position[0]=float(position[0]+inward*contact.nx);
    position[2]=float(position[2]+inward*contact.nz);
    std::memcpy(base+target,position,sizeof(position));
}
