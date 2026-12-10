#include "weapon_magazine.h"
#include "shoulder_pose.h"
#include "../common/pc_controls.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"
#include "core/log.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace weapon_magazine {
template<class T> bool Read(uint8_t* b,uint32_t a,T& v){
    if(!b||!a||a>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t last=(a+sizeof(T)-1)&~(mem::kPage-1);
    for(uint32_t p=a&~(mem::kPage-1);;p+=mem::kPage){if(!mem::IsCommitted(p))return false;if(p==last)break;}
    std::memcpy(&v,b+a,sizeof(v));return true;
}
template<class T> bool Field(uint8_t* b,uint32_t a,uint32_t o,T& v){return a&&a<=UINT32_MAX-o&&Read(b,a+o,v);}
template<class T> void Write(uint8_t* b,uint32_t a,const T& v){std::memcpy(b+a,&v,sizeof(v));}
bool Registered(uint8_t* b,uint32_t entity,uint32_t handle){
    uint32_t r=0,e=0,g=0;return handle&&Read(b,0x2db9f8,r)&&Field(b,r,0xa0+((handle>>3)&0x3ff)*8,e)&&e==entity&&
        Field(b,r,0xa4+((handle>>3)&0x3ff)*8,g)&&g==(handle>>13);
}
struct Owner{uint8_t* base=nullptr;uint32_t world=0,hero=0,hero_handle=0,controller=0,body=0,proc=0,weapon=0,handle=0,component=0;};
bool Same(const Owner& a,const Owner& b){return a.base==b.base&&a.world==b.world&&a.hero==b.hero&&a.hero_handle==b.hero_handle&&
    a.weapon==b.weapon&&a.handle==b.handle&&a.component==b.component;}
bool SameReload(const Owner& a,const Owner& b){return Same(a,b)&&a.controller==b.controller&&a.body==b.body&&a.proc==b.proc;}
enum class OwnerScope{Gameplay,Presentation,Save};
bool InventoryOwner(uint8_t* b,uint32_t weapon,uint32_t component,Owner& o,OwnerScope scope=OwnerScope::Gameplay){
    uint32_t flow=0,outer=0,child=0,inner=0,back=0,holder=0,props=0,tag=0,vt=0;
    if(!pc::ShoulderCameraEnabled())return false;
    if(scope!=OwnerScope::Save&&(!Read(b,0x2df858,flow)||!Read(b,flow,outer)||outer!=3||
       !Field(b,flow,0x10,child)||!Field(b,child,0xc,inner)||(inner!=3&&(scope!=OwnerScope::Presentation||inner!=5))))return false;
    o={};o.base=b;o.weapon=weapon;o.component=component;
    if(!Read(b,0x2dafe8,o.world)||!Field(b,o.world,0x110,o.hero)||!Field(b,o.hero,0x134,o.hero_handle)||!Registered(b,o.hero,o.hero_handle)||
       !Field(b,o.hero,0x13c,o.controller)||!o.controller)return false;
    if(scope!=OwnerScope::Save&&(!Field(b,o.hero,0x130,o.body)||!Field(b,o.body,0x140,o.proc)||
       (o.proc&&(!Field(b,o.proc,4,back)||back!=o.hero))))return false;
    if(!Field(b,weapon,0x134,o.handle)||!Registered(b,weapon,o.handle)||!Field(b,weapon,0x13c,back)||back!=component||
       !Read(b,component,vt)||vt!=0x28c560||!Field(b,component,4,back)||back!=weapon||
       !Field(b,component,0x18,holder)||holder!=o.hero_handle||!Field(b,weapon,0x140,props)||!Field(b,props,8,tag)||tag==0x42424154)return false;
    return true;
}
bool OwnedInventory(const Owner& o,uint32_t inventory){
    uint32_t node=0;if(!Field(o.base,o.controller,0x14,node))return false;
    for(unsigned i=0;node&&node!=o.controller+0x18&&i<128;++i){
        uint32_t next=0,type=0;if(!Read(o.base,node,next)||!next||!Field(o.base,node,8,type))return false;
        if(type==0x2f)return node>=4&&node-4==inventory;
        node=next;
    }return false;
}
bool Current(uint8_t* b,uint32_t weapon,uint32_t component,Owner& o){
    uint32_t flags=0,node=0;
    if(!InventoryOwner(b,weapon,component,o)||!o.proc||!Field(b,o.controller,4,flags)||(flags&0x40000)==0||
       !(flags&(1u<<0x13))||!Field(b,o.controller,0x14,node))return false;
    for(unsigned i=0;node&&node!=o.controller+0x18&&i<128;++i){
        uint32_t next=0,type=0,h=0;if(!Read(b,node,next)||!next||!Field(b,node,8,type))return false;
        if(type==0x13)return Field(b,node,0xc,h)&&h==o.handle;
        node=next;
    }
    return false;
}
bool EmptyInventoryGun(uint8_t* b,uint32_t weapon,uint32_t component,Owner& o,OwnerScope scope=OwnerScope::Gameplay){
    uint32_t props=0,tag=0;int total=-1;
    if(!InventoryOwner(b,weapon,component,o,scope)||!Field(b,component,0x1c,total)||total!=0||
       !Field(b,weapon,0x140,props)||!Field(b,props,8,tag))return false;
    switch(tag){case 0x5347554e:case 0x50435246:case 0x4d414348:case 0x534d464c:case 0x474c4348:case 0x534b474c:return true;}
    return false;
}
struct Magazine{Owner owner{};int loaded=0,capacity=0;
    uint32_t database=0,map=0,reload_tag=0,reload_rig=0;bool checked=false,supported=false,initialized=false,private_reload=false;};
thread_local std::array<Magazine,32> magazines;
enum class Stage{None,Queued,Accepted,Playing};
struct Reload{Owner owner{};Stage stage=Stage::None;uint32_t command=0,tree=0,clip=0;};
thread_local Reload reload;
struct ReloadTrace {uint32_t requests=0,active=0,events=0;};
thread_local ReloadTrace reload_trace;
void Trace(const char* event,X86Context& ctx,const Owner& o,uint32_t attempt,uint32_t detail=0){
#ifndef XBE_QUIET_RELEASE
    if(!attempt||attempt>64)return;
    int loaded=-1,capacity=-1,total=-1;uint32_t ready=UINT32_MAX,private_pose=0;
    for(const auto& m:magazines)if(Same(m.owner,o)){loaded=m.loaded;capacity=m.capacity;private_pose=m.private_reload;break;}
    Field(o.base,o.component,0x1c,total);Field(o.base,o.proc,0x88,ready);
    uint32_t stack[5]{};constexpr uint32_t offsets[]={0,4,0x14,0x18,0x34};
    for(unsigned i=0;i<5;++i)Field(o.base,ctx.esp,offsets[i],stack[i]);
    LOGR("RELOAD attempt=%u event=%s stage=%u detail=%u hero=%08X weapon=%08X component=%08X proc=%08X command=%08X tree=%08X clip=%08X loaded=%d capacity=%d total=%d ready=%u private=%u eax=%08X ebx=%08X ecx=%08X esi=%08X edi=%08X ebp=%08X esp=%08X stack0=%08X stack4=%08X stack14=%08X stack18=%08X stack34=%08X",
        attempt,event,uint32_t(reload.stage),detail,o.hero,o.weapon,o.component,o.proc,reload.command,reload.tree,reload.clip,
        loaded,capacity,total,ready,private_pose,ctx.eax,ctx.ebx,ctx.ecx,ctx.esi,ctx.edi,ctx.ebp,ctx.esp,stack[0],stack[1],stack[2],stack[3],stack[4]);
#endif
}
void TraceOnce(const char* event,X86Context& ctx,uint32_t bit,uint32_t detail=0){
#ifndef XBE_QUIET_RELEASE
    if(reload_trace.events&bit)return;reload_trace.events|=bit;
    Trace(event,ctx,reload.owner,reload_trace.active,detail);
#endif
}
bool Alive(const Magazine& m){
    uint32_t world=0,h=0,c=0,owner=0,vt=0;const auto& o=m.owner;
    return o.base&&Read(o.base,0x2dafe8,world)&&world==o.world&&Registered(o.base,o.hero,o.hero_handle)&&Registered(o.base,o.weapon,o.handle)&&
        Field(o.base,o.weapon,0x13c,c)&&c==o.component&&Read(o.base,c,vt)&&vt==0x28c560&&Field(o.base,c,4,h)&&h==o.weapon&&Field(o.base,c,0x18,owner)&&owner==o.hero_handle;
}
bool Numbers(const Owner& o,uint32_t action,int& total,int& capacity,int& cost){
    uint32_t props=0;int base_capacity=0;
    if(!Field(o.base,o.component,0x1c,total)||total<0||!Field(o.base,o.component,0x20,base_capacity)||base_capacity<=0||base_capacity>1000000||
       !Field(o.base,action,0x20,props)||!Field(o.base,props,0xe8,cost)||cost<=0||cost>base_capacity)return false;
    capacity=std::max(1,(base_capacity/cost)/2)*cost;return true;
}
bool Property(uint8_t* b,uint32_t row,uint32_t property,uint32_t kind,uint32_t& value){
    uint32_t group=0,count=0,desc=0,indices=0,columns=0;
    if(!Field(b,row,0x18,group)||!Field(b,row,4,indices)||!Field(b,group,4,count)||count>64||
       !Field(b,group,8,desc)||!Field(b,group,0x14,columns))return false;
    for(uint32_t i=0;i<count;++i){uint32_t p=0,k=0,column=0,values=0,size=0;int16_t index=-1;
        if(!Field(b,desc,i*16+4,p))return false;if(p!=property)continue;
        return Field(b,desc,i*16+8,k)&&k==kind&&Field(b,indices,i*2,index)&&index>=0&&
            Field(b,columns,i*4,column)&&Field(b,column,0x10,size)&&uint32_t(index)<size&&
            Field(b,column,0xc,values)&&Field(b,values,uint32_t(index)*4,value);
    }return false;
}
bool ClipReady(uint8_t* b,uint32_t map,const char* name){
    uint32_t node=0;if(!Field(b,map,4,node))return false;
    const size_t length=std::strlen(name);
    for(unsigned depth=0;node&&node!=map&&depth<64;++depth){
        uint32_t payload=0,text=0,clip=0;uint16_t size=0;char key[128]{};
        if(!Field(b,node,0x10,payload)||!Read(b,payload,text)||!Read(b,text,size)||size>=sizeof(key))return false;
        for(uint32_t i=0;i<size;++i)if(!Field(b,text,4+i,key[i]))return false;
        const int compare=std::memcmp(name,key,std::min(length,size_t(size)));
        const int order=compare?compare:(length<size?-1:length>size?1:0);
        if(!order){uint8_t loaded=0;float duration=0;return Field(b,payload,4,clip)&&Read(b,clip,loaded)&&loaded=='Z'&&
            Field(b,clip,0x10,duration)&&std::isfinite(duration)&&duration>0;}
        if(!Field(b,node,order<0?8:12,node))return false;
    }return false;
}
unsigned ReloadFamily(const Owner& o,uint32_t database,uint32_t map){
    uint32_t count=0,groups=0,names=0;
    if(!Field(o.base,database,0x10,count)||count>64||!Field(o.base,database,0x14,groups)||groups>UINT32_MAX-count*0x1c||
       !Field(o.base,database,0xc,names))return false;
    constexpr const char* family[]={"JB_ARMED_QUICK_STRAFE_F_SHOTGUN","JB_ARMED_QUICK_STRAFE_L","JB_ARMED_QUICK_STRAFE_R","JB_ARMED_QUICK_STRAFE_B"};
    for(uint32_t i=0;i<count;++i){uint32_t group=groups+i*0x1c,kind=0,rows=0;int16_t size=0;
        if(!Read(o.base,group,kind))return false;if(kind!=0)continue;
        if(!Field(o.base,group,0xc,size)||size<=0||size>1024||!Field(o.base,group,0x10,rows)||rows>UINT32_MAX-uint32_t(size)*0x1c)return false;
        unsigned found=0;
        for(int j=0;j<size;++j){uint16_t id=0;uint32_t text=0;char name[40]{};
            if(!Read(o.base,rows+j*0x1c,id)||id==0xffff||!Field(o.base,names,id*4,text)||!Field(o.base,text,4,name))return false;
            if(!std::memchr(name,0,sizeof(name)))continue;
            for(char& c:name)if(c>='a'&&c<='z')c-=32;
            if(!std::strcmp(name,"NIKI_CALM_IDLE"))return ClipReady(o.base,map,name)?2u:0u;
            if(!std::strcmp(name,"BENM_CALM_IDLE"))return ClipReady(o.base,map,name)?3u:0u;
            for(unsigned k=0;k<4;++k)if(!(found&(1u<<k))&&!std::strcmp(name,family[k])){
                if(!ClipReady(o.base,map,family[k]))return false;found|=1u<<k;
            }
        }
        return found==15;
    }return false;
}
bool Capability(const Owner& o,uint32_t database,uint32_t map,uint32_t& reload_tag){
    uint32_t props=0,tag=0,count=0,groups=0,names=0;
    if(!Field(o.base,o.weapon,0x140,props)||!Field(o.base,props,8,tag))return false;
    switch(tag){case 0x5347554e:reload_tag=tag;break;
    case 0x50435246:case 0x4d414348:case 0x534d464c:case 0x474c4348:case 0x534b474c:reload_tag=0x50435246;break;
    default:return false;}
    if(!Field(o.base,database,0x10,count)||count>64||!Field(o.base,database,0x14,groups)||groups>UINT32_MAX-count*0x1c||
       !Field(o.base,database,0xc,names))return false;
    constexpr const char* rifle[]={"JB_ARMED_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE","JB_ARMED_QUICK_STRAFE_B_RELOAD",
        "JB_ARMED_CRH_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE","JB_ARMED_CRH_STRAFE_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE"};
    for(uint32_t i=0;i<count;++i){uint32_t group=groups+i*0x1c,kind=0,rows=0;int16_t size=0;
        if(!Read(o.base,group,kind))return false;if(kind!=0xb)continue;
        if(!Field(o.base,group,0xc,size)||size<=0||size>1024||!Field(o.base,group,0x10,rows)||rows>UINT32_MAX-uint32_t(size)*0x1c)return false;
        unsigned found=0;
        for(int j=0;j<size;++j){const uint32_t row=rows+j*0x1c;uint32_t action_kind=0,weapon_tag=0,text=0;uint16_t id=0;char name[128]{};
            if(!Property(o.base,row,0x40,8,action_kind)||action_kind!=5||!Property(o.base,row,0x41,11,weapon_tag)||weapon_tag!=reload_tag)continue;
            if(!Read(o.base,row,id)||id==0xffff||!Field(o.base,names,id*4,text))return false;
            bool terminated=false;for(uint32_t k=0;k<sizeof(name);++k){if(!Field(o.base,text,4+k,name[k]))return false;if(!name[k]){terminated=true;break;}}
            if(!terminated)return false;
            for(char& c:name)if(c>='a'&&c<='z')c-=32;
            unsigned bit=0;
            if(reload_tag==0x5347554e){if(!std::strcmp(name,"JB_ARMED_RELOAD_SHOTGUN"))bit=1;}
            else for(unsigned k=0;k<4;++k)if(!std::strcmp(name,rifle[k]))bit=1u<<k;
            if(bit&&!(found&bit)){if(!ClipReady(o.base,map,name))return false;found|=bit;}
        }
        return found==(reload_tag==0x5347554e?1u:15u);
    }return false;
}
Magazine* Find(const Owner& o,bool create,uint32_t action=0,bool initialize=true){
    int total=0,cap=0,cost=0;uint32_t database=0,map=0;
    if(!action&&!Field(o.base,o.component,0x14,action))return nullptr;
    if(!Numbers(o,action,total,cap,cost)||!Field(o.base,o.body,0xf4,database)||!Read(o.base,0x2e2224,map))return nullptr;
    Magazine* vacant=nullptr;Magazine* found=nullptr;
    for(auto& m:magazines){
        if(Same(m.owner,o)){found=&m;break;}
        if(!vacant&&!Alive(m))vacant=&m;
    }
    if(!create)return found&&found->supported&&found->owner.body==o.body&&found->database==database&&found->map==map?found:nullptr;
    // A HUD preview never repairs or reconciles an existing live partition.
    if(!initialize&&found&&found->initialized)return nullptr;
    if(!found){if(!vacant)return nullptr;*vacant={};vacant->owner=o;found=vacant;}
    auto& m=*found;
    // shortcut: late resources inserted into the same map stay native until body/PAS/map changes; retry only if live evidence needs it.
    if(!m.checked||m.owner.body!=o.body||m.database!=database||m.map!=map){
        m.supported=Capability(o,database,map,m.reload_tag);
        // Shared retail reload clips need separately authored arm rotations
        // for Nikki and Moseley's proportions. Unknown rigs retain native clips.
        const unsigned family=m.supported?ReloadFamily(o,database,map):0;
        m.private_reload=family!=0;m.reload_rig=family?family-1:0;
        // First-draw HUD can precede resource publication. Positive previews are
        // reused by Find(false), but gameplay rechecks all resources, including
        // the private-pose family. Only gameplay retains a negative capability.
        m.checked=initialize;m.database=database;m.map=map;
    }
    m.owner=o;if(!m.supported)return nullptr;
    if(!initialize)return &m;
    m.loaded=m.initialized?std::min({m.loaded,total,cap}):std::min(total,cap);m.capacity=cap;m.initialized=true;return &m;
}
bool Infinite(const Owner& o,uint32_t action){
    uint32_t flags=0,game=0,mode=0,settings=0;
    if(Field(o.base,action,0x1c,flags)&&(flags&4))return true;
    return Read(o.base,0x2dbc08,game)&&(!game||(Field(o.base,game,0x6c,mode)&&!mode))&&
        Read(o.base,0x2e0dec,settings)&&Field(o.base,settings,8,flags)&&(flags&0x20);
}
bool Effect(uint8_t* b,uint32_t effect){
    uint32_t vt=0,fn=0;if(!Read(b,effect,vt)||!Field(b,vt,4,fn))return false;
    constexpr uint32_t functions[]={0xe83d0,0xe8530,0xe8660,0xe8800,0xe8850,0xe8a50,0xe8c10,0xe8db0,0xea4a0};
    return std::find(std::begin(functions),std::end(functions),fn)!=std::end(functions);
}
bool Queue(X86Context& ctx,const Owner& o,uint32_t& command){
    std::array<uint8_t,0x800> saved{};uint32_t pool=0;
    if(ctx.esp<saved.size()||!Read(o.base,ctx.esp-uint32_t(saved.size()),saved)||!Read(o.base,0x2e20d0,pool)||!pool)return false;
    auto call=ctx;const uint32_t top=ctx.esp-0x40;
    call.ecx=pool;call.esp=top-12;Write(o.base,call.esp,0xfffffff0u);Write(o.base,call.esp+4,0x14u);Write(o.base,call.esp+8,0u);
    x86_icall(call,o.base,0xb49a0);command=call.esp==top?call.eax:0;
    if(command){call.ecx=command;call.esp=top-4;Write(o.base,call.esp,0xfffffff0u);x86_icall(call,o.base,0x5b630);
        if(call.esp==top){call.ecx=o.body;call.esp=top-8;Write(o.base,call.esp,0xfffffff0u);Write(o.base,call.esp+4,command);x86_icall(call,o.base,0x106e50);}
        if(call.esp!=top)command=0;
    }
    Write(o.base,ctx.esp-uint32_t(saved.size()),saved);return command!=0;
}
bool Tree(const Owner& o,uint32_t& tree,uint32_t& clip,bool complete){
    uint32_t slots=0,flags=0,owner=0;float time=0,duration=0;int16_t repeats=0;
    if(!Field(o.base,o.hero,0xa0,slots)||!Field(o.base,slots,12,tree)||!Field(o.base,tree,4,flags)||!(flags&0x10)||
       !Field(o.base,tree,8,owner)||owner!=o.hero||!Field(o.base,tree,0x48,clip)||!clip||!Field(o.base,tree,0x50,time)||!Field(o.base,tree,0x58,duration)||
       !std::isfinite(time)||!std::isfinite(duration)||duration<=0||!Field(o.base,tree,0x60,flags)||!Field(o.base,tree,0x64,repeats))return false;
    return !complete||(!((flags&4)&&(repeats==-1||repeats>0))&&((flags&2)?time<=0:time>=duration));
}
bool ReloadPose(const Owner& o,uint32_t tree){
    uint32_t selected=0,kind=0,database=0,names=0,expected=0,actual=0;
    if(!Field(o.base,o.proc,0xb8,selected)||selected>=0xffff||!Field(o.base,o.proc,0xbc,kind)||kind!=5||
       !Field(o.base,o.body,0xf4,database)||!Field(o.base,database,0xc,names)||!Field(o.base,names,selected*4,expected)||
       !Field(o.base,tree,0x44,actual))return false;
    for(uint32_t i=4;i<132;++i){char a=0,b=0;if(!Field(o.base,expected,i,a)||!Field(o.base,actual,i,b)||a!=b)return false;if(!a)return i>4;}
    return false;
}
bool Unavailable(const Owner& o,uint32_t action){
    auto* m=Find(o,true,action);int total=0,cap=0,cost=0;
    return m&&Numbers(o,action,total,cap,cost)&&((reload.stage!=Stage::None&&SameReload(reload.owner,o))||(!Infinite(o,action)&&m->loaded<cost));
}
}

void MinorityWeaponMagazineFrame(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;Owner o;uint32_t hero=0,controller=0,input=0,action=0,ready=0;
    if(!Field(base,ctx.esp,0x1c,hero)||!Field(base,ctx.esp,0x14,controller)||!Current(base,ctx.esi,ctx.edi,o)||
       o.hero!=hero||o.controller!=controller||o.proc!=ctx.ebx){if(reload.owner.base==base&&hero==reload.owner.hero&&controller==reload.owner.controller){TraceOnce("owner_cancel",ctx,1);reload={};}return;}
    if(reload.stage!=Stage::None&&(!SameReload(reload.owner,o)||reload.stage==Stage::Queued)){TraceOnce("frame_cancel",ctx,1);reload={};}
    auto* m=Find(o,true);if(!m||!Read(base,0x2dc084,input))return;
    const bool edge=MinorityPcReloadX(base,input);
    const uint32_t attempt=diag::Enabled&&edge&&reload_trace.requests<64?++reload_trace.requests:0;
    if(edge)Trace("edge",ctx,o,attempt);
    uint32_t disabled=0,button=0;
    if(!Field(base,input,0x10c,disabled)){if(edge)Trace("input_unavailable",ctx,o,attempt);return;}
    for(unsigned a:{3u,4u})if(Field(base,input,0x10+4*a,button)&&button==1&&(disabled&(1u<<a))){if(edge)Trace("masked",ctx,o,attempt,disabled);return;}
    int total=0,cap=0,cost=0;if(!Field(base,o.component,0x14,action)||!Numbers(o,action,total,cap,cost))return;
    if(!edge)return;
    if(reload.stage!=Stage::None||m->loaded>=cap||total<=m->loaded||!Field(base,o.proc,0x88,ready)||ready!=1){Trace("unavailable",ctx,o,attempt);return;}
    uint32_t command=0;if(Queue(ctx,o,command)){reload={o,Stage::Queued,command};reload_trace.active=attempt;reload_trace.events=0;TraceOnce("queued",ctx,2);}
    else Trace("queue_failed",ctx,o,attempt);
}
bool MinorityWeaponMagazineEmpty(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;uint32_t component=0;if(!Effect(base,ctx.ecx)||!Field(base,ctx.ebp,0x13c,component))return false;
    Owner o;if(!Current(base,ctx.ebp,component,o))return false;
    return Unavailable(o,ctx.esi);
}
bool MinorityWeaponMagazineUnavailable(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;Owner o;
    return Current(base,ctx.esi,ctx.edi,o)&&Unavailable(o,ctx.ebp);
}
void MinorityWeaponAmmoChanged(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;uint32_t caller=0;int delta=0,total=0;
    if(!Read(base,ctx.esp,caller)||!Field(base,ctx.esp,4,delta)||!Field(base,ctx.ecx,0x1c,total))return;
    for(auto& m:magazines)if(m.owner.base==base&&m.owner.component==ctx.ecx&&Alive(m)){
        if(caller==0x37e29){if(Same(reload.owner,m.owner))reload={};m={};}
        else if(caller==0xe7a76&&delta<0){m.loaded=std::max(0,m.loaded+std::max(delta,-m.loaded));}
        break;
    }
}
bool MinorityWeaponKeepSelectedEmpty(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;Owner o;uint32_t weapon=0,hero=0,selected=0;
    return Field(base,ctx.esp,4,weapon)&&Field(base,ctx.esp,0xc,hero)&&
        EmptyInventoryGun(base,weapon,ctx.eax,o)&&o.controller==ctx.esi&&o.hero==hero&&
        Field(base,o.controller,0x118,selected)&&selected==weapon;
}
bool MinorityWeaponKeepStowedEmpty(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;Owner o;uint32_t list=0,items=0,count=0,status=0,handle=0;
    return EmptyInventoryGun(base,ctx.edi,ctx.eax,o)&&OwnedInventory(o,ctx.ebx)&&Field(base,ctx.esp,0x14,list)&&list==o.controller+4&&
        Field(base,ctx.ebx,0x14,count)&&count<=128&&ctx.esi<count&&Field(base,ctx.ebx,0x10,items)&&
        Field(base,items,ctx.esi*12,status)&&status==0&&Field(base,items,ctx.esi*12+4,handle)&&handle==o.handle;
}
bool MinorityWeaponSaveEmpty(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;Owner o;uint32_t component=0,items=0,count=0,kind=0;
    // Native saves already store ownership separately from ammo. Keep that bit
    // for an empty gun without changing its zero total or the save format.
    if(ctx.eax||ctx.ebp>=16||!Field(base,ctx.ecx,0x13c,component)||
       !EmptyInventoryGun(base,ctx.ecx,component,o,OwnerScope::Save)||o.hero!=ctx.esi||!OwnedInventory(o,ctx.edi)||
       !Field(base,ctx.edi,0xc,kind)||kind!=0x2f||!Field(base,ctx.edi,0x14,count)||count>128||
       !Field(base,ctx.edi,0x10,items))return false;
    for(uint32_t i=0;i<count;++i){uint32_t handle=0;if(!Field(base,items,i*12+4,handle))return false;if(handle==o.handle)return true;}
    return false;
}
void MinorityWeaponReloadAccepted(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;if(reload.stage!=Stage::Queued||reload.owner.base!=base)return;
    uint32_t caller=0,body=0,type=0,subtype=0;Owner o;
    // Normal, rappel, jump and jetpack each convert the same successful query
    // into a reload command. The old jetpack-only seam missed standing gameplay.
    if(!Read(base,ctx.esp,caller)||(caller!=0x110d40&&caller!=0x10b3ea&&caller!=0x119643&&caller!=0x128c1d))return;
    if(Field(base,ctx.esp,4,body)&&body==reload.owner.body&&Field(base,ctx.esp,8,type)&&type==0xa&&
       Field(base,ctx.esp,12,subtype)&&subtype==0&&ctx.eax==reload.command&&
       Current(base,reload.owner.weapon,reload.owner.component,o)&&SameReload(o,reload.owner)){reload.stage=Stage::Accepted;TraceOnce("accepted",ctx,4,caller);}
    else if(body==reload.owner.body)TraceOnce("accept_rejected",ctx,4,caller);
}
void MinorityWeaponReloadStarted(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;if(reload.stage!=Stage::Accepted||reload.owner.base!=base||ctx.edi!=reload.owner.proc||ctx.ebx!=reload.owner.hero)return;
    Owner o;uint32_t tree=0,clip=0;
    if((ctx.eax&255)&&Current(base,reload.owner.weapon,reload.owner.component,o)&&SameReload(o,reload.owner)&&Tree(o,tree,clip,false)&&
       ReloadPose(o,tree)&&!Tree(o,tree,clip,true)){
        reload.stage=Stage::Playing;reload.tree=tree;reload.clip=clip;TraceOnce("started",ctx,16);
    }else {TraceOnce("start_rejected",ctx,16);reload={};}
}
void MinorityWeaponReloadVariant(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;
    if(reload.stage!=Stage::Accepted||reload.owner.base!=base||ctx.edi!=reload.owner.proc||ctx.ebx!=reload.owner.hero)return;
    Owner o;if(!Current(base,reload.owner.weapon,reload.owner.component,o)||!SameReload(o,reload.owner))return;
    if(const auto* m=Find(o,false))ctx.eax=m->reload_tag;
}
void MinorityWeaponReloadPlayback(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;
    if(reload.stage!=Stage::Accepted||reload.owner.base!=base||ctx.ecx!=reload.owner.hero)return;
    Owner o;uint32_t caller=0,parent=0,slot=0,object=0,text=0,original=0,flags=0,repeats=0,selected=0,kind=0,database=0,names=0,expected=0;
    float start=0;char name[128]{},actual[128]{};
    if(!Current(base,reload.owner.weapon,reload.owner.component,o)||!SameReload(o,reload.owner))return;
    const auto* magazine=Find(o,false);if(!magazine||!magazine->private_reload){TraceOnce("playback_family",ctx,8);return;}
    if(!Field(base,ctx.esp,4,caller)||caller!=0x2ccf2||!Field(base,ctx.esp,0x34,parent)||parent!=0x129bc6||
       !Field(base,ctx.esp,8,slot)||slot!=3||!Field(base,ctx.esp,0xc,object)||!Read(base,object,text)||
       !Field(base,text,4,actual)||!std::memchr(actual,0,sizeof(actual))||
       !Field(base,ctx.esp,0x10,original)||!original||!Field(base,ctx.esp,0x14,start)||start!=0||
       !Field(base,ctx.esp,0x18,flags)||flags!=0x8a01||!Field(base,ctx.esp,0x1c,repeats)||repeats!=UINT32_MAX||
       !Field(base,o.proc,0xb8,selected)||selected>=0xffff||!Field(base,o.proc,0xbc,kind)||kind!=5||
       !Field(base,o.body,0xf4,database)||!Field(base,database,0xc,names)||!Field(base,names,selected*4,expected)||
       !Field(base,expected,4,name)||!std::memchr(name,0,sizeof(name))||std::strcmp(name,actual)){
        if(slot==3)TraceOnce("playback_rejected",ctx,8);return;
    }
    for(char& c:name)if(c>='a'&&c<='z')c-=32;
    // Before native tree construction: retain its SPINE overlay, start, flags,
    // blend and lifetime. Only this accepted manual request gets a private pose.
    if(const uint32_t replacement=shoulder_pose::ReloadClip(base,original,name,magazine->reload_rig)){Write(base,ctx.esp+0x10,replacement);TraceOnce("playback_private",ctx,8,replacement);}
    else TraceOnce("playback_resource",ctx,8,original);
}
bool MinorityWeaponReloadPose(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;
    if(reload.stage!=Stage::Playing||reload.owner.base!=base||ctx.esi!=reload.owner.proc||ctx.eax!=reload.owner.weapon)return false;
    Owner o;uint32_t tree=0,clip=0;
    // The native reload updater also runs firearm aim IK. Keep this authored
    // manual gesture intact; retail reloads and every other aim update stay native.
    return Current(base,reload.owner.weapon,reload.owner.component,o)&&SameReload(o,reload.owner)&&Find(o,false)&&
        Tree(o,tree,clip,false)&&tree==reload.tree&&clip==reload.clip&&ReloadPose(o,tree)&&shoulder_pose::ReloadOwned(base,clip);
}
void MinorityWeaponReloadCompleted(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;if(reload.stage!=Stage::Playing||reload.owner.base!=base||ctx.esi!=reload.owner.proc)return;
    Owner o;uint32_t tree=0,clip=0;bool committed=false;
    if(Current(base,reload.owner.weapon,reload.owner.component,o)&&SameReload(o,reload.owner)&&Tree(o,tree,clip,true)&&tree==reload.tree&&clip==reload.clip){
        if(auto* m=Find(o,true)){int total=0;if(Field(base,o.component,0x1c,total)){m->loaded=std::min(m->capacity,total);committed=true;}}
    }
    TraceOnce("completed",ctx,32,committed);
    reload={};
}
void MinorityWeaponReloadEnded(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;uint32_t proc=0;
    if(reload.owner.base==base&&Field(base,ctx.esp,4,proc)&&proc==reload.owner.proc){TraceOnce("ended",ctx,64);reload={};}
}
void MinorityWeaponMagazineDestroyed(X86Context& ctx,uint8_t* base){
    using namespace weapon_magazine;
    for(auto& m:magazines)if(m.owner.base==base&&m.owner.component==ctx.ecx){if(Same(reload.owner,m.owner))reload={};m={};}
}
bool MinorityWeaponAmmoDisplay(uint8_t* base,uint32_t weapon,uint32_t component,int native_capacity,int& loaded,int& reserve){
    using namespace weapon_magazine;
    Owner o;int total=0,capacity=0,cost=0;uint32_t action=0;
    if(!InventoryOwner(base,weapon,component,o,OwnerScope::Presentation)||!Field(base,component,0x14,action)||
       !Numbers(o,action,total,capacity,cost)||total>native_capacity)return false;
    auto* m=Find(o,false);if(!m)m=Find(o,true,action,false);
    if(!m)return false;
    // The HUD can render before the first equipped update, or while paused or
    // holstered. Predict the same initial split without loading ammo; an existing
    // partition remains authoritative until a gameplay transaction changes it.
    loaded=std::min(m->initialized?m->loaded:capacity,total);reserve=total-loaded;return true;
}
