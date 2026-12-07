#include "cpu/x86_context.h"
void ShoulderLoadPose(X86Context&,uint8_t*);
#define MR_SHOULDER_POSE_TEST
#define MR_SHOULDER_ARMED_POSE_TEST
#define MR_SHOULDER_PLAYBACK_NO_MAIN
#include "shoulder_playback_test.cpp"
#include "../src/game/shoulder_pose.cpp"
#include "../analysis/shoulder_armed_pose_native_fixture.inc"

constexpr uint32_t pose_tree=0x170000,pose_slots=0x180000,pose_source=0x1c0000;
uint32_t allocation_next=0x210000,loading=0;unsigned decoded=0,constructed=0;
uint32_t armed_pose_weapon=0;
bool old_armed_guard=false;
namespace mem {uint32_t AllocSystem(uint32_t size,uint32_t){auto p=allocation_next;allocation_next+=(size+15)&~15u;CHECK(allocation_next<0x280000);return p;}}
X86_FUNC(sub_000A8D90){decoded=(ctx.ecx-loading-0x30)/0x38;W(0x290000,uint8_t(decoded?'x':0));ctx.eax=0x290000;ctx.esp+=4;}
X86_FUNC(sub_0002F980){ctx.eax=100+decoded;ctx.esp+=8;}
X86_FUNC(sub_000B04E0){auto a=R<uint32_t>(R<uint32_t>(ctx.esp+4)),b=R<uint32_t>(R<uint32_t>(ctx.esp+8));ctx.eax=!std::strcmp((char*)base+a+4,(char*)base+b+4);ctx.esp+=4;}
X86_FUNC(sub_0010F790){ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_0012FFA0){ctx.esp+=4;}
X86_FUNC(sub_00133510){CHECK(false);}
X86_FUNC(sub_0001EF40){ctx.esp+=8;}
void ConstructGait(X86Context& c,bool reuse){
    ++constructed;const auto clip=R<uint32_t>(c.esp+(reuse?12:8));
    CHECK(R<uint32_t>(c.esp+(reuse?4:12))==(reuse?pose_tree:hero));CHECK(R<uint32_t>(c.esp+24)==0);
    W(pose_tree,0x1b0000u);W(0x1b0000,0xdead0003u);W(0x1b000c,0xdead0002u);
    W(pose_tree+4,uint16_t(0x1010));W(pose_tree+8,hero);
    W(pose_tree+0x44,R<uint32_t>(R<uint32_t>(c.esp+(reuse?8:4))));W(pose_tree+0x48,clip);
    W(pose_tree+0x50,R<float>(c.esp+20));W(pose_tree+0x54,0.f);W(pose_tree+0x58,R<float>(clip+0x10));W(pose_tree+0x5c,1.f);
    W(pose_tree+0x60,4u);W(pose_tree+0x64,int16_t(-1));W(pose_tree+0x84,0u);W(pose_tree+0x88,0.f);
    W(pose_tree+0x74,0x1b1000u);W(pose_tree+0x78,0x1b1004u);W(0x1b1000,0x1b1100u);W(0x1b1108,hero);
    c.eax=pose_tree;c.esp+=32;
}
X86_FUNC(sub_00135450){ConstructGait(ctx,false);}
X86_FUNC(sub_001354D0){ConstructGait(ctx,true);}
void ShoulderLoadPose(X86Context& ctx,uint8_t* base){
    auto string=R<uint32_t>(R<uint32_t>(ctx.esp+8));const char* name=(char*)base+string;
    unsigned id=0;while(id<4&&std::strcmp(name,shoulder_pose_data::clips[id].name))++id;
    uint32_t source=pose_source+id*0x10000;
    if(id==4){unsigned crouch=0;while(crouch<16&&std::strcmp(name,crouch_pose_data::clips[crouch].name))++crouch;CHECK(crouch<16);
        const auto& d=crouch_pose_data::clips[crouch];loading=source=0x200000;
        std::memcpy(guest.data()+source,d.original,d.original_size);W(0x2b47e8,R<uint32_t>(source));
        auto load=Context();Push(load,0);Push(load,source);Push(load,0xf00d);sub_0012F7D0(load,guest.data());CHECK(load.esp==stack-8);
    }
    played.push_back({ctx.ecx,R<uint32_t>(ctx.esp+4),R<uint32_t>(ctx.esp+12),
        R<uint32_t>(ctx.esp+16),R<uint32_t>(ctx.esp+20),name});
    // Resource lookup/string construction is controlled. The original argument
    // tail and full native2B9C0 execute before the controlled tree allocator.
    auto c=ctx;c.esp-=0x200;c.esi=source;
    W(c.esp+8,hero);W(c.esp+0x18,R<uint32_t>(ctx.esp+4));W(c.esp+0x1c,c.esp+0xc);W(c.esp+0xc,string-4);
    W(c.esp+0x20,R<uint32_t>(ctx.esp+12));W(c.esp+0x24,R<uint32_t>(ctx.esp+16));W(c.esp+0x28,R<uint32_t>(ctx.esp+20));
    if(old_armed_guard&&(R<uint32_t>(last_animation_query+0x88)&1))animation_query={};
    NativeGaitPlaybackArgs(c,base);CHECK(c.esp==ctx.esp-0x200&&c.top==ctx.top);
    ctx.eax=c.eax;ctx.esp+=24;
}
void ArmedSetup(bool armed=true){
    auto& family=families[13];CHECK(!std::strcmp(family.name,"precrime.gz"));PreparePlayback(family);
    run_held=false;pose_keyboard_move=true;old_armed_guard=false;constructed=0;allocation_next=0x210000;shoulder_pose::variants={};shoulder_pose::crouch_variants={};armed_pose_weapon=0;
    W(hero+0x134,0x2008u);W(0x2db9f8,0x2a0000u);W(0x2a00a8,hero);W(0x2a00ac,1u);
    W(hero+0x10,1u);W(hero+0x108,int16_t(-1));W(hero+0xa0,pose_slots);W(pose_slots,0u);
    W(0xc404,armed?0x40000u:0u);W(state+8,armed?0x601au:0x2000u);
    for(unsigned i=0;i<4;++i){const auto& d=shoulder_pose_data::clips[i];loading=pose_source+i*0x10000;
        std::memcpy(guest.data()+loading,d.original,d.original_size);W(0x2b47e8,R<uint32_t>(loading));
        auto c=Context();Push(c,0);Push(c,loading);Push(c,0xf00d);sub_0012F7D0(c,guest.data());CHECK(c.esp==stack-8);
    }
}
float ClockStep(float dt){auto c=Context();c.ecx=pose_tree+0x50;PushF(c,dt);Push(c,0x130dd5);const float before=R<float>(pose_tree+0x50);
    sub_0010F7E0(c,guest.data());CHECK(c.esp==stack&&c.top==0);CHECK(R<float>(pose_tree+0x54)==dt&&R<float>(pose_tree+0x5c)==1);
    return R<float>(pose_tree+0x50)-before;
}
int main(){
    for(uint32_t tag:{0x50435246u,0x5347554eu,0x4d414348u,0x534d464cu,0x474c4348u,0x534b474cu})for(float dt:{1.f/30,1.f/60})for(unsigned direction=0;direction<8;++direction){
        ArmedSetup();armed_pose_weapon=0x2b0000;W(armed_pose_weapon+0x140,0x2b1000u);W(0x2b1008,tag);W(state+8,0xe01eu);
        const MoveVector moves[]={{0,0,1},{-1,0,0},{1,0,0},{0,0,-1},{-.70710678f,0,.70710678f},{.70710678f,0,.70710678f},{-.70710678f,0,-.70710678f},{.70710678f,0,-.70710678f}};
        W(0xd100,moves[direction]);Directions(dt);Animation(dt);CHECK(constructed==1&&played.size()==1);
        const auto clip=R<uint32_t>(pose_tree+0x48);CHECK(shoulder_pose::CrouchOwned(guest.data(),clip)&&!shoulder_pose::Owned(guest.data(),clip));
        CHECK(played[0].name==crouch_pose_data::clips[direction+(tag==0x50435246?0:8)].name);
        CHECK(R<uint32_t>(state+8)==0xe01e);float pace=0;CHECK(!DirectionalGait(guest.data(),pose_tree,pace));CHECK(Near(ClockStep(dt),dt,.000001f));
    }
    std::puts("PASS96 connected armed crouch cases: six exact weapon tags, eight directions,30/60; native110390/PAS/resource arguments/2B9C0 select16 private upper poses with unchanged nativeclock and normal-state flags.");
    for(bool armed:{false,true})for(float dt:{1.f/30,1.f/60})for(unsigned direction=0;direction<4;++direction){
        ArmedSetup(armed);const MoveVector moves[]={{0,0,1},{-1,0,0},{1,0,0},{0,0,-1}};W(0xd100,moves[direction]);
        Directions(dt);Animation(dt);CHECK(constructed==1&&played.size()==1);
        const auto clip=R<uint32_t>(pose_tree+0x48);CHECK(shoulder_pose::Owned(guest.data(),clip)&&shoulder_pose::Matches(guest.data(),clip,armed));
        CHECK(played[0].name==shoulder_pose_data::clips[direction].name);
        CHECK(bool(R<uint32_t>(last_animation_query+0x88)&1)==armed);CHECK(R<uint32_t>(state+8)==(armed?0x601au:0x2000u));
        float pace=0;CHECK(DirectionalGait(guest.data(),pose_tree,pace)&&pace==(direction==3?.8f:1.f));
        CHECK(Near(ClockStep(dt),dt*pace,.000001f));
        const auto track=R<uint32_t>(clip+0x58),channel=R<uint32_t>(track+8),keys=R<uint32_t>(channel+4);
        const float speed=std::hypot(R<float>(keys+20),R<float>(keys+28))/R<float>(clip+0x10)*pace;
        CHECK(Near(speed,direction==3?4.60673974f:5.758424675f,.001f));
    }
    ArmedSetup();old_armed_guard=true;W(0xd100,MoveVector{0,0,-1});Directions();Animation();
    CHECK(played.size()==1&&!shoulder_pose::Owned(guest.data(),R<uint32_t>(pose_tree+0x48)));
    CHECK(played[0].name=="JB_ARMED_QUICK_STRAFE_B");CHECK(ClockStep(1.f/60)>1.f/60);
    for(unsigned exclusion=0;exclusion<4;++exclusion){ArmedSetup();
        if(exclusion==0)pose_keyboard_move=false;if(exclusion==1)run_input_valid=false;if(exclusion==2)run_held=true;if(exclusion==3)enabled=false;
        W(0xd100,MoveVector{0,0,-1});Directions();Animation();CHECK(played.size()==1);
        CHECK(!shoulder_pose::Owned(guest.data(),R<uint32_t>(pose_tree+0x48)));
    }
    ArmedSetup();W(0x10000c,uint16_t(0));W(0xd100,MoveVector{0,0,-1});Directions();Animation();
    CHECK(played.empty()&&!constructed&&!animation_query.base&&Near(R<MoveVector>(state+0x3c).z,1));
    CHECK((R<uint32_t>(last_animation_query+0x88)&1)!=0);
    std::puts("PASS16 connected armed/unarmed direction cases: actual110390 armed-bit query ->108B60/108530/106F30 scorer ->2CCCF/2B9C0 -> exact private cache ->native10F7E0; private backward0.8 at30/60, forward/side1, rawdt/rate/state/query preserved.");
    std::puts("PASS old armed-scope rejection reproduces retail backward accelerated clock; physical-only/focus/Run/off retain retail. Resource lookup, dictionary and tree construction remain controlled; no rendered/live acceptance.");
}
