#include "../common/pc_controls.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"
#include "core/log.h"
#include "../../generated/private/nicki_rig_data.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>

namespace nicki_secondary {
using Matrix=std::array<float,16>;
struct Vec {float x=0,y=0,z=0;};
Vec operator+(Vec a,Vec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vec operator-(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vec operator*(Vec a,float s){return {a.x*s,a.y*s,a.z*s};}
float Dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec Cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
Vec Limit(Vec a,float cap){const float n=std::sqrt(Dot(a,a));return n>cap?a*(cap/n):a;}
Vec Unit(Vec a){const float n=std::sqrt(Dot(a,a));return n>.00001f?a*(1/n):Vec{};}
Vec Position(const Matrix& a){return {a[12],a[13],a[14]};}
Matrix Multiply(const Matrix& a,const Matrix& b){Matrix r{};for(int i=0;i<4;++i)for(int j=0;j<4;++j)for(int k=0;k<4;++k)r[i*4+j]+=a[i*4+k]*b[k*4+j];return r;}
Matrix InverseRotation(const Matrix& a){Matrix r{};r[15]=1;for(int i=0;i<3;++i)for(int j=0;j<3;++j)r[i*4+j]=a[j*4+i];return r;}
Vec Local(Vec a,const Matrix& parent){return {a.x*parent[0]+a.y*parent[1]+a.z*parent[2],a.x*parent[4]+a.y*parent[5]+a.z*parent[6],a.x*parent[8]+a.y*parent[9]+a.z*parent[10]};}
bool Valid(const Matrix& a){
    for(float v:a)if(!std::isfinite(v))return false;
    if(std::abs(a[15]-1)>.001f)return false;
    for(int i=0;i<3;++i){Vec v{a[i*4],a[i*4+1],a[i*4+2]};if(std::abs(Dot(v,v)-1)>.03f||std::abs(a[i*4+3])>.001f)return false;}
    return std::abs(a[0]*a[4]+a[1]*a[5]+a[2]*a[6])<.02f&&
        std::abs(a[0]*a[8]+a[1]*a[9]+a[2]*a[10])<.02f&&
        std::abs(a[4]*a[8]+a[5]*a[9]+a[6]*a[10])<.02f;
}
Matrix BlendRotation(Matrix a,const Matrix& b,float weight){
    Vec x=Unit(Vec{a[0],a[1],a[2]}*(1-weight)+Vec{b[0],b[1],b[2]}*weight);
    Vec y=Vec{a[4],a[5],a[6]}*(1-weight)+Vec{b[4],b[5],b[6]}*weight;
    y=Unit(y-x*Dot(x,y));const Vec z=Cross(x,y);
    a[0]=x.x;a[1]=x.y;a[2]=x.z;a[4]=y.x;a[5]=y.y;a[6]=y.z;a[8]=z.x;a[9]=z.y;a[10]=z.z;return a;
}
Matrix Rotate(Matrix a,Vec angle){
    const float length=std::sqrt(Dot(angle,angle));if(length<.000001f)return a;
    const Vec axis=angle*(1/length);const float c=std::cos(length),s=std::sin(length);
    for(int i=0;i<3;++i){Vec v{a[i*4],a[i*4+1],a[i*4+2]};v=v*c+Cross(axis,v)*s+axis*(Dot(axis,v)*(1-c));a[i*4]=v.x;a[i*4+1]=v.y;a[i*4+2]=v.z;}return a;
}
struct Spring {Vec angle{},velocity{};};
void Integrate(Spring& s,Vec target,float dt,float frequency,float damping,float cap){
    const int steps=std::max(1,int(std::ceil(dt*120)));const float h=dt/steps;
    target=Limit(target,cap);
    for(int i=0;i<steps;++i){s.velocity=s.velocity+((target-s.angle)*(frequency*frequency)-s.velocity*damping)*h;s.angle=s.angle+s.velocity*h;
        if(Dot(s.angle,s.angle)>cap*cap){s.angle=Limit(s.angle,cap);const Vec n=Unit(s.angle);const float outward=Dot(s.velocity,n);if(outward>0)s.velocity=s.velocity-n*outward;}}
}
template<class T> bool Read(uint8_t* base,uint32_t address,T& value){
    if(!base||!address||address>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t end=address+sizeof(T)-1;
    for(uint32_t p=address&~(mem::kPage-1);;p+=mem::kPage){if(!mem::IsCommitted(p))return false;if(p==(end&~(mem::kPage-1)))break;}
    std::memcpy(&value,base+address,sizeof(value));return true;
}
template<class T> bool Field(uint8_t* b,uint32_t a,uint32_t offset,T& v){return a&&a<=UINT32_MAX-offset&&Read(b,a+offset,v);}
struct Rig {uint8_t* base=nullptr;uint32_t world=0,hero=0,handle=0;std::array<uint32_t,65> nodes{};std::array<uint32_t,128> all{};unsigned count=0;std::array<Matrix,65> local{},world_pose{};};
bool Registered(uint8_t* b,uint32_t hero,uint32_t& handle){uint32_t registry=0,generation=0,actual=0;
    if(!Field(b,hero,0x134,handle)||!Read(b,0x2db9f8,registry))return false;const uint32_t slot=((handle>>3)&0x3ff)*8;
    return Field(b,registry,0xa0+slot,actual)&&actual==hero&&Field(b,registry,0xa4+slot,generation)&&generation==(handle>>13);
}
bool Collect(Rig& r,uint32_t entity,uint32_t parent,unsigned depth,bool attachment=false){
    if(depth>32||r.count==r.all.size()||std::find(r.all.begin(),r.all.begin()+r.count,entity)!=r.all.begin()+r.count)return false;
    int16_t bone=0;uint32_t link=0,actual_parent=0,child=0;uint8_t valid=0;
    if(!Field(r.base,entity,0x108,bone)||!Field(r.base,entity,0xc,link)||!Field(r.base,link,8,actual_parent)||actual_parent!=parent||!Field(r.base,entity,0x64,valid))return false;
    r.all[r.count++]=entity;attachment=attachment||(entity!=r.hero&&bone<0);
    if(!attachment){const int index=bone+1;if(index<0||index>=65||r.nodes[index]||(index==0)!=(entity==r.hero))return false;
        if(index&&r.nodes[nicki_rig::parents[index]]!=parent)return false;
        r.nodes[index]=entity;if(!Field(r.base,entity,0x14,r.local[index])||!Valid(r.local[index]))return false;}
    if(!Field(r.base,link,0xc,child))return false;
    while(child){if(!Collect(r,child,entity,depth+1,attachment)||!Field(r.base,child,0xc,link)||!Field(r.base,link,0x10,child))return false;}return true;
}
bool Nicki(uint8_t* b,uint32_t hero){uint32_t body=0,db=0,names=0,groups=0,count=0;
    if(!Field(b,hero,0x130,body)||!Field(b,body,0xf4,db)||!Field(b,db,0xc,names)||!Field(b,db,0x10,count)||count>64||!Field(b,db,0x14,groups))return false;
    for(uint32_t g=0;g<count;++g){uint32_t rows=0;int16_t n=0;if(!Field(b,groups,g*28+12,n)||n<0||n>1024||!Field(b,groups,g*28+16,rows))return false;
        for(int i=0;i<n;++i){uint16_t id=0;uint32_t text=0;char name[40]{};
            if(!Field(b,rows,i*28,id)||id==0xffff)continue;
            if(!Field(b,names,id*4,text)||!Field(b,text,4,name)||!std::memchr(name,0,sizeof(name)))continue;
            for(char& c:name)if(c>='a'&&c<='z')c-=32;
            if(!std::strcmp(name,"NIKI_CALM_IDLE"))return true;}}
    return false;
}
bool Gather(uint8_t* b,uint32_t world,Rig& r){uint32_t current=0;r={};r.base=b;r.world=world;
    if(!Read(b,0x2dafe8,current)||current!=world||!Field(b,world,0x110,r.hero)||!Registered(b,r.hero,r.handle)||!Nicki(b,r.hero)||!Collect(r,r.hero,0,0))return false;
    for(unsigned i=0;i<65;++i){if(!r.nodes[i])return false;if(i){
        const auto& rest=nicki_rig::rest[i];const Vec expected{rest[12],rest[13],rest[14]},actual=Position(r.local[i]);
        // Pelvis translation is authored locomotion, not a fixed limb length.
        if(i>1&&std::abs(std::sqrt(Dot(expected,expected))-std::sqrt(Dot(actual,actual)))>.08f)return false;
        r.world_pose[i]=Multiply(r.local[i],r.world_pose[nicki_rig::parents[i]]);
    }else r.world_pose[i]=r.local[i];}return true;
}
bool StandingIdle(uint8_t* b,uint32_t hero){
    uint32_t slots=0,tree=0,owner=0,name=0;char text[40]{};
    if(!Field(b,hero,0xa0,slots)||!Read(b,slots,tree)||!Field(b,tree,8,owner)||owner!=hero||
       !Field(b,tree,0x44,name)||!Field(b,name,4,text)||!std::memchr(text,0,sizeof(text)))return false;
    for(char& c:text)if(c>='a'&&c<='z')c-=32;
    return !std::strcmp(text,"NIKI_CALM_IDLE")||!std::strcmp(text,"NIKI_ALERT_H2H_IDLE")||
        !std::strcmp(text,"NIKI_ALERT_H2H_IDLE_BEHAVIOR1")||!std::strcmp(text,"NIKI_ALERT_H2H_IDLE_BEHAVIOR2");
}
constexpr std::array<unsigned,12> changed={1,2,7,8,9,10,11,54,55,56,60,64};
struct State {Rig rig{};std::array<Matrix,changed.size()> written{};std::array<Spring,7> springs{};std::array<Vec,7> anchors{},velocities{};Vec last_position{};float last_yaw=0,head_weight=0;bool applied=false,initialized=false;uint32_t pending_world=0;};
thread_local State state;
void Dirty(const Rig& r){for(unsigned i=0;i<r.count;++i){const uint8_t zero=0;std::memcpy(r.base+r.all[i]+0x64,&zero,1);}}
Vec WorldVector(Vec p,const Matrix& m){return {p.x*m[0]+p.y*m[4]+p.z*m[8],p.x*m[1]+p.y*m[5]+p.z*m[9],p.x*m[2]+p.y*m[6]+p.z*m[10]};}
void Translate(Matrix& m,Vec offset){m[12]+=offset.x;m[13]+=offset.y;m[14]+=offset.z;}
void HipOffset(Rig& r,Vec offset){
    // Only pelvis-weighted skin moves; countertranslation keeps legs, spine and grapple in place.
    Translate(r.local[1],offset);const Vec compensate=Local(offset,r.local[1])*-1.f;
    for(unsigned n:{2u,56u,60u,64u})Translate(r.local[n],compensate);
}
Vec Closest(Vec p,Vec a,Vec b){const Vec axis=b-a;const float length=Dot(axis,axis);return a+axis*(length>1e-8f?std::clamp(Dot(p-a,axis)/length,0.f,1.f):0.f);}
bool HairContact(Rig& r,unsigned bone){
    // Retail torso spans pelvis through upper spine; radius includes the hair's width.
    const Vec a=Position(r.world_pose[1]),b=Position(r.world_pose[4]),pivot=Position(r.world_pose[bone]);
    const Vec child=bone<11?Position(r.local[bone+1]):Vec{-.26f,0,0};
    const Vec original=WorldVector(child,r.world_pose[bone]);const float length=std::sqrt(Dot(original,original));
    Vec endpoint=pivot+original;bool contact=false;
    for(unsigned iteration=0;iteration<24;++iteration){bool hit=false;
        for(unsigned sample=1;sample<=8;++sample){const float t=float(sample)/8;const Vec point=pivot+(endpoint-pivot)*t;
            const Vec center=Closest(point,a,b),delta=point-center;const float distance=std::sqrt(Dot(delta,delta));
            if(distance>=.19f)continue;
            Vec away=distance>1e-6f?delta*(1/distance):Unit(pivot-Closest(pivot,a,b));
            if(Dot(away,away)<.5f)away={0,0,-1};
            endpoint=pivot+Unit(endpoint-pivot+away*((.1905f-distance)/t))*length;hit=contact=true;
        }
        if(!hit)break;
    }
    if(contact){const unsigned parent=nicki_rig::parents[bone];
        const Vec from=Unit(Local(original,r.world_pose[parent])),to=Unit(Local(endpoint-pivot,r.world_pose[parent]));
        Vec axis=Cross(from,to);const float sine=std::sqrt(Dot(axis,axis));
        if(sine>1e-6f)r.local[bone]=Rotate(r.local[bone],axis*(std::atan2(sine,std::clamp(Dot(from,to),-1.f,1.f))/sine));
        r.world_pose[bone]=Multiply(r.local[bone],r.world_pose[parent]);
    }
    return contact;
}
void Restore(uint8_t* b){
    if(!state.applied)return;Rig now{};
    if(state.rig.base==b&&Gather(b,state.rig.world,now)&&now.hero==state.rig.hero&&now.handle==state.rig.handle&&now.nodes==state.rig.nodes){
        for(unsigned i=0;i<changed.size();++i){const unsigned n=changed[i];if(now.local[n]==state.written[i])std::memcpy(b+now.nodes[n]+0x14,state.rig.local[n].data(),64);}Dirty(now);
    }else state.initialized=false;
    state.applied=false;
}
void Apply(uint8_t* b,uint32_t world,float dt){
    Rig r{};if(!std::isfinite(dt)||dt<.00001f||dt>.1f||!Gather(b,world,r)){state.initialized=false;return;}
    uint32_t body=0,mode=0,controller=0,flags=0;
    if(!Field(b,r.hero,0x130,body)||!Field(b,body,0x30,mode)||!Field(b,r.hero,0x13c,controller)||!Field(b,controller,4,flags)){state.initialized=false;return;}
    uint32_t body_flags=0;
    if(!Field(b,body,0x130,body_flags)||(body_flags&0x40)||mode==0x12||mode==0x13){state.initialized=false;return;}
    const Vec position=Position(r.local[0]);const float yaw=std::atan2(r.local[0][8],r.local[0][10]);
    const bool reset=!state.initialized||state.rig.base!=b||state.rig.world!=world||state.rig.hero!=r.hero||state.rig.handle!=r.handle||state.rig.nodes!=r.nodes||Dot(position-state.last_position,position-state.last_position)>4;
    if(reset){state.springs={};state.velocities={};state.last_position=position;state.last_yaw=yaw;state.head_weight=0;}
    const float turn=std::remainder(yaw-state.last_yaw,6.28318530718f)/dt;
    state.last_position=position;state.last_yaw=yaw;state.initialized=true;state.rig=r;
    uint32_t normal=0,normal_flags=0;
    const bool crouch=mode==0&&Field(b,body,0x34,normal)&&Field(b,normal,8,normal_flags)&&(normal_flags&4);
    // Idle and crouch facing must not depend on the gun latch; unrelated clips retain authorship.
    const bool aim=pc::ShoulderCameraEnabled()&&mode==0&&((flags&0x40000)||crouch||StandingIdle(b,r.hero))&&!(body_flags&0x40);
    state.head_weight=std::clamp(state.head_weight+(aim?dt*8:-dt*8),0.f,1.f);
    if(state.head_weight>0){
        // Facial markers establish head -Z as forward and -X as up; the bind pose faces sideways.
        const Matrix forward={0,-1,0,0, -1,0,0,0, 0,0,-1,0, 0,0,0,1};
        Matrix wanted=Multiply(Multiply(forward,r.world_pose[0]),InverseRotation(r.world_pose[6]));
        r.local[7]=BlendRotation(r.local[7],wanted,state.head_weight);
    }
    for(unsigned i=1;i<65;++i)r.world_pose[i]=Multiply(r.local[i],r.world_pose[nicki_rig::parents[i]]);
    // Animated attachment acceleration drives motion even at constant walking speed.
    // Hair rotates at its joints; soft-tissue endpoints have bounded inertial displacement.
    // shortcut: torso capsule instead of triangle collision; refine from rendered contact tests.
    for(unsigned i=0;i<6;++i){const unsigned bone=i<4?8+i:54+i-4,parent=nicki_rig::parents[bone];
        r.world_pose[bone]=Multiply(r.local[bone],r.world_pose[parent]);
        const Vec anchor=Position(r.world_pose[bone]);if(reset)state.anchors[i]=anchor;
        const Vec velocity=(anchor-state.anchors[i])*(1/dt);
        const Vec acceleration=Limit((velocity-state.velocities[i])*(1/dt),40);
        state.anchors[i]=anchor;state.velocities[i]=velocity;
        const Vec local=Local(acceleration,r.world_pose[parent]);const bool hair=i<4;
        Vec target=hair?Vec{-local.z*.006f,-turn*.035f,local.x*.006f}:local*(-1.f/144.f);
        if(reset)target={};Integrate(state.springs[i],target,dt,hair?10.f-i*1.5f:12.f,hair?5.f-i*.7f:8.f,hair?.28f+i*.05f:.035f);
        if(hair)r.local[bone]=Rotate(r.local[bone],state.springs[i].angle);
        else Translate(r.local[bone],state.springs[i].angle);
        r.world_pose[bone]=Multiply(r.local[bone],r.world_pose[parent]);
        if(hair&&HairContact(r,bone))state.springs[i].velocity={};
    }
    const Vec hip=Position(r.world_pose[1]);if(reset)state.anchors[6]=hip;
    const Vec hip_velocity=(hip-state.anchors[6])*(1/dt);
    const Vec hip_acceleration=Limit((hip_velocity-state.velocities[6])*(1/dt),40);
    state.anchors[6]=hip;state.velocities[6]=hip_velocity;
    Integrate(state.springs[6],reset?Vec{}:Local(hip_acceleration,r.world_pose[0])*(-1.f/196.f),dt,14.f,10.f,.014f);
    HipOffset(r,state.springs[6].angle);
    for(unsigned i=0;i<changed.size();++i){const auto n=changed[i];if(!Valid(r.local[n])){state.initialized=false;return;}state.written[i]=r.local[n];}
    for(unsigned i=0;i<changed.size();++i)std::memcpy(b+r.nodes[changed[i]]+0x14,state.written[i].data(),64);
    Dirty(r);state.applied=true;
    static thread_local unsigned trace=0,frames=0;
    if(diag::Environment("MR_NICKI_TRACE")&&trace<64&&++frames%30==0){++trace;LOGR("event=nicki_pose hero=%08X head=%.3f hair=%.5f chest=%.5f hips=%.5f dt=%.5f",r.hero,state.head_weight,std::sqrt(Dot(state.springs[0].angle,state.springs[0].angle)),std::sqrt(Dot(state.springs[4].angle,state.springs[4].angle)),std::sqrt(Dot(state.springs[6].angle,state.springs[6].angle)),dt);}
}
}

void MinorityNickiPoseBegin(X86Context& ctx,uint8_t* base){nicki_secondary::Restore(base);nicki_secondary::state.pending_world=ctx.ecx;}
void MinorityNickiPoseEnd(X86Context& ctx,uint8_t* base){uint32_t world=0;float dt=0;
    if(nicki_secondary::Field(base,ctx.esp,0x10,world)&&world==nicki_secondary::state.pending_world&&nicki_secondary::Field(base,ctx.esp,0x24,dt))nicki_secondary::Apply(base,world,dt);
    nicki_secondary::state.pending_world=0;
}
