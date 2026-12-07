#include "../src/game/shoulder_movement.cpp"
#ifndef MR_SHOULDER_POSE_TEST
namespace shoulder_pose { uint32_t Clip(uint8_t*,uint32_t,const char*,bool){return 0;} bool Owned(uint8_t*,uint32_t){return false;} bool Matches(uint8_t*,uint32_t,bool){return false;} bool Active(uint8_t*){return false;} uint32_t TurnClip(uint8_t*,uint32_t,const char*,int){return 0;} bool TurnOwned(uint8_t*,uint32_t){return false;} uint32_t CrouchClip(uint8_t*,uint32_t,const char*){return 0;} bool CrouchOwned(uint8_t*,uint32_t){return false;} }
#endif
#include "cpu/x86_ops.h"
#include "../sdk/runtime/xdk/crt_math.cpp"
#ifdef MR_SHOULDER_TURN_TEST
X86_FUNC(sub_0002B9C0);
#endif
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(90); } } while(0)
std::vector<uint8_t> guest(0x400000);
bool enabled=true, heading_valid=true;
bool pending_heading=false;
bool locked_heading=false;
float lock_heading_x=1,lock_heading_z=0;
bool movement_command=true;
bool run_held=false, run_input_valid=true;
bool pose_keyboard_move=false;
uint64_t run_epoch=1;
uint32_t last_animation_query=0;
uint32_t denied_page=UINT32_MAX;
unsigned reads=0;
unsigned heading_calls=0;
float heading_x=0,heading_z=1,animation_angle=999,animation_abs_angle=999;
constexpr uint32_t hero=0x6000,body=0xc000,state=0xc200,camera=0x3000,stack=0x20000;
template<class T> void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T> T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
bool Near(float a,float b,float epsilon=.0001f){return std::abs(a-b)<epsilon;}
namespace mem { bool IsCommitted(uint32_t a){++reads;return a>=0x1000 && a<0x400000 && a!=denied_page;} }
namespace pc { bool ShoulderCameraEnabled(){return enabled;} }
#ifndef MR_SHOULDER_INTEGRATION
namespace pc { bool ShoulderLookSnapshot(ShoulderLook& input){input={};input.serial=1;input.epoch=run_epoch;input.run_held=run_held;input.keyboard_move=pose_keyboard_move;return run_input_valid;} }
#endif
#ifndef MR_SHOULDER_COMBAT_INTEGRATION
bool MinorityShoulderPendingHeading(uint8_t*,uint32_t,float& x,float& z){x=-1;z=0;return pending_heading;}
#endif
#ifndef MR_SHOULDER_LOCK_INTEGRATION
bool MinorityShoulderLockHeading(uint8_t*,uint32_t,float& x,float& z){x=lock_heading_x;z=lock_heading_z;return locked_heading;}
#endif
#ifndef MR_SHOULDER_INTEGRATION
namespace logx { void Write(Level, const char*, ...) {} }
#endif
#ifndef MR_SHOULDER_INTEGRATION
bool MinorityShoulderHeading(uint8_t* base,uint32_t actor,float& x,float& z){
    ++heading_calls;CHECK(base==guest.data());if(!heading_valid || actor!=hero)return false;x=heading_x;z=heading_z;return true;
}
#endif
void Push(X86Context& c,uint32_t value){c.esp-=4;W(c.esp,value);}
void PushF(X86Context& c,float value){uint32_t v;std::memcpy(&v,&value,4);Push(c,v);}
X86Context Context(){X86Context c{};c.esp=stack;c.fcw=0x27f;return c;}
#ifdef MR_SHOULDER_INTEGRATION
#include "../analysis/shoulder_integration_native_fixture.inc"
#else
#include "../analysis/shoulder_movement_native_fixture.inc"
#endif
X86_FUNC(sub_0001D730){CHECK(false);}
#ifndef MR_SHOULDER_PLAYBACK_TEST
X86_FUNC(sub_000290A0){CHECK(false);}
X86_FUNC(sub_0002A350){CHECK(false);}
X86_FUNC(sub_0002A380){CHECK(false);}
#endif
X86_FUNC(sub_0002BE90){ctx.eax=0;ctx.esp+=8;}
#ifndef MR_SHOULDER_ANIMATION_TEST
X86_FUNC(sub_000E5360){CHECK(false);}
#endif
X86_FUNC(sub_00029390){ctx.eax=0x9000;ctx.esp+=4;}
#ifdef MR_SHOULDER_ARMED_POSE_TEST
extern uint32_t armed_pose_weapon;
X86_FUNC(sub_000E5600){ctx.eax=armed_pose_weapon;ctx.esp+=4;}
#else
X86_FUNC(sub_000E5600){ctx.eax=0;ctx.esp+=4;}
#endif
X86_FUNC(sub_000C3CF0){ctx.esp+=4;}
#ifndef MR_SHOULDER_DEFENSE_TEST
X86_FUNC(sub_0010BA30){ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_0012DE80){ctx.eax=movement_command && R<uint32_t>(ctx.esp+4)==3?0xd000:0;ctx.esp+=8;}
#endif
#ifndef MR_SHOULDER_PLAYBACK_TEST
X86_FUNC(sub_0001BB00){
    const auto id=R<uint32_t>(ctx.esp+4);x87_push(ctx,id==0x4b?180.0:R<float>(ctx.esp+8));ctx.esp+=12;
}
#endif
X86_FUNC(sub_000B5A30){
    // Controlled angular wrap leaf; production rotate/angles themselves execute original code.
    float a=std::fmod(R<float>(ctx.esp+4),6.28318530718f);if(a<0)a+=6.28318530718f;x87_push(ctx,a);ctx.esp+=4;
}
X86_FUNC(sub_001F3170){uint32_t ret=R<uint32_t>(ctx.esp);ctx.esp-=ctx.eax;W(ctx.esp,ret);ctx.esp+=4;}
X86_FUNC(sub_00108B60){
    const auto query=R<uint32_t>(ctx.esp+12),count=R<uint32_t>(query);CHECK(count<40);
    last_animation_query=query;
    for(uint32_t i=0;i<count;++i){const auto p=R<uint32_t>(query+4+4*i),id=R<uint32_t>(p+4);
        if(id==0x36)animation_angle=R<float>(p+0x10);
        if(id==0x37)animation_abs_angle=R<float>(p+0x10);
    }
#ifdef MR_SHOULDER_PLAYBACK_TEST
    ShoulderPlayAnimation(ctx, base);
    return;
#elif defined(MR_SHOULDER_ANIMATION_TEST)
    ShoulderResolveAnimation(ctx, base);
#endif
    ctx.esp+=28;
}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t target){
    switch(target){
#ifdef MR_SHOULDER_POSE_TEST
    case 0xdead0003:ctx.esp+=12;return; // Native tree flag setter boundary.
#endif
#ifdef MR_SHOULDER_TURN_TEST
    case 0x2b9c0:sub_0002B9C0(ctx,base);return;
    case 0x1076b0:sub_001076B0(ctx,base);return;
#endif
#ifdef MR_SHOULDER_JUMP_TEST
    case 0x1076b0:++jump_turn_calls;sub_001076B0(ctx,base);return;
#elif defined(MR_SHOULDER_DEFENSE_TEST)
    case 0x1076b0:sub_001076B0(ctx,base);return;
#endif
    case 0x3fc90:sub_0003FC90(ctx,base);return;
    case 0x4a750:sub_0004A750(ctx,base);return;
#ifdef MR_SHOULDER_ANIMATION_TEST
    case 0x105b30:ShoulderSelectAnimation(ctx,base);return;
#endif
#ifdef MR_SHOULDER_PLAYBACK_TEST
    case 0xdead0002:ShoulderSetPlaybackPhase(ctx,base);return;
#endif
    case 0xdead0001:ctx.eax=0xd100;ctx.esp+=4;return;
    default:std::fprintf(stderr,"unhandled virtual target %x\n",target);CHECK(false);
    }
}
void Setup(){
    std::fill(guest.begin(),guest.end(),0);LoadMovementConstants();enabled=heading_valid=true;reads=heading_calls=0;denied_page=UINT32_MAX;
    heading_x=0;heading_z=1;lock_heading_x=1;lock_heading_z=0;animation_angle=animation_abs_angle=999;movement_command=true;pending_heading=false;locked_heading=false;
    forward_run={};directional_selection={};
    run_held=false;run_input_valid=true;run_epoch=1;pose_keyboard_move=false;
    W(0x2dbd1c,camera);W(0x2dafe8,0x5000u);W(0x5110,hero);W(0x2dbc08,0x4000u);W(0x4050,camera);
    W(camera,0x286f10u);W(camera+0x54,camera+0x14);W(camera+0x338,4u);W(camera+0x2cc,0x800u);
    W(camera+0x14,1.f);W(camera+0x28,1.f);W(camera+0x3c,1.f);W(camera+0x50,1.f);
    W(hero+0x54,hero+0x14);W(hero+0x14,1.f);W(hero+0x28,1.f);W(hero+0x3c,1.f);W(hero+0x50,1.f);
    W(hero+0x130,body);W(body+0x34,state);W(state,0x28cc8cu);W(hero+0x13c,0xc400u);
    W(hero+0x140,0xc600u);W(0xc610,1u);W(0xc63c,50.f);W(0xc874,180.f);W(state+0x54,50.f);
    W(body+0xf8,0xc800u);W(state+0x6b,uint8_t(1));W(state+0x4c,1.f);
    W(0xd000,0xd200u);W(0xd208,0xdead0001u);W(0xd100,MoveVector{1,0,0});
    W(0x2e1de4,3.14159265359f);W(0x2e1de8,6.28318530718f);
}
MoveVector Input(float horizontal,float vertical){
    W(0xe000,horizontal);W(0xe004,vertical);auto c=Context();c.ecx=camera;
    Push(c,0xe000);Push(c,0xe100);Push(c,0xf00d);sub_0003E950(c,guest.data());
    CHECK(c.esp==stack && c.top==0);return R<MoveVector>(0xe100);
}
void Directions(float dt=1.f/60){
    auto c=Context();c.ecx=state;PushF(c,dt);Push(c,body);Push(c,hero);Push(c,0xf00d);
    sub_0010FC90(c,guest.data());CHECK(c.esp==stack && c.top==0);
}
void Animation(float dt=1.f/60){
    auto c=Context();c.ecx=state;PushF(c,dt);Push(c,body);Push(c,hero);Push(c,0xf00d);
    sub_00110390(c,guest.data());CHECK(c.esp==stack && c.top==0);
}
void Turn(float dt=1.f/60){
    auto c=Context();c.ecx=state;PushF(c,dt);Push(c,body);Push(c,hero);Push(c,0xf00d);
    sub_001102A0(c,guest.data());CHECK(c.esp==stack && c.top==0);
}
void HookNoOp(){
    X86Context c;std::memset(&c,0x5a,sizeof(c));c.esp=stack;c.esi=camera;W(stack+8,camera);
    const auto snapshot=guest;const auto cpu=c;MinorityShoulderMovementBasis(c,guest.data());
    CHECK(guest==snapshot && std::memcmp(&cpu,&c,sizeof(c))==0);
    c.esi=state;c.ebp=hero;W(stack+0x30,body);W(stack+0x34,1.f/60);
    const auto facing=guest;const auto face_cpu=c;MinorityShoulderLocomotionFacing(c,guest.data());
    CHECK(guest==facing && std::memcmp(&face_cpu,&c,sizeof(c))==0);
    c.edi=state;c.ebx=hero;W(stack+0x10c8,body);W(stack+0x10cc,1.f/60);
    const auto snap=guest;const auto snap_cpu=c;CHECK(!MinorityShoulderLocomotionSnap(c,guest.data()));
    CHECK(guest==snap && std::memcmp(&snap_cpu,&c,sizeof(c))==0);
    c.edi=body;c.esi=state+0x3c;c.ebp=hero;W(stack,hero);W(stack+4,state+0x3c);W(stack+8,1.f/60);W(stack+12,50.f);
    const auto turn=guest;const auto turn_cpu=c;MinorityShoulderLocomotionTurn(c,guest.data());
    CHECK(guest==turn && std::memcmp(&turn_cpu,&c,sizeof(c))==0);
}
#if !defined(MR_SHOULDER_INTEGRATION) && !defined(MR_SHOULDER_TEST_NO_MAIN)
void ManualLockTransitions(){
    constexpr float pi=3.14159265359f;
    unsigned transitions=0,frames=0;float maximum_rate=0;
    struct Case{float view,target;};
    const Case cases[]={{0,pi*.5f},{0,-pi*.5f},{0,pi-.1f},{0,-pi+.1f},
                        {170*pi/180,-170*pi/180},{-170*pi/180,170*pi/180}};
    for(unsigned hz:{30u,60u})for(bool armed:{false,true})for(const auto test:cases){
        Setup();heading_x=std::sin(test.view);heading_z=std::cos(test.view);
        W(hero+0x14,MoveVector{heading_z,0,-heading_x});W(hero+0x34,MoveVector{heading_x,0,heading_z});
        if(armed){W(0xc404,0x40000u);W(state+8,0x2002u);}
        lock_heading_x=std::sin(test.target);lock_heading_z=std::cos(test.target);
        const auto camera_before=R<std::array<uint8_t,64>>(camera+0x14);
        const auto position_before=R<MoveVector>(hero+0x44);
        const float dt=1.f/hz;
        // Lock, unlock, then lock again without releasing movement. The shortest
        // wrap cases cross +/-180 rather than taking the long path around.
        for(bool lock:{true,false,true}){
            locked_heading=lock;++transitions;const float target=lock?test.target:test.view;
            for(unsigned frame=0;frame<hz;++frame){
                ++frames;const auto input=Input(0,-127);W(0xd100,input);
                CHECK(Near(input.x,heading_x)&&Near(input.z,heading_z));
                const auto before=R<MoveVector>(hero+0x34);
                const float yaw_before=std::atan2(before.x,before.z);
                const float error=std::remainder(target-yaw_before,2*pi);
                Directions(dt);
                const auto movement=R<MoveVector>(state+0x2c),facing=R<MoveVector>(state+0x3c);
                CHECK(Near(movement.x,input.x)&&Near(movement.z,input.z));
                CHECK(Near(facing.x,std::sin(target))&&Near(facing.z,std::cos(target)));
                Animation(dt);
                // The old dt=100 animation path must not rotate before native Turn.
                CHECK(!std::memcmp(&before,guest.data()+hero+0x34,sizeof(before)));
                Turn(dt);const auto after=R<MoveVector>(hero+0x34);
                const float step=std::remainder(std::atan2(after.x,after.z)-yaw_before,2*pi);
                CHECK(std::abs(step)<=7.f*dt+.0005f);
                if(std::abs(error)>.002f)CHECK(step*error>0);
                CHECK(std::abs(step)<=std::abs(error)+.0005f);
                maximum_rate=std::max(maximum_rate,std::abs(step)/dt);
                CHECK((R<std::array<uint8_t,64>>(camera+0x14)==camera_before));
                CHECK(!std::memcmp(&position_before,guest.data()+hero+0x44,sizeof(position_before)));
                const auto unchanged_input=Input(0,-127);
                CHECK(Near(unchanged_input.x,input.x)&&Near(unchanged_input.z,input.z));
            }
            const auto end=R<MoveVector>(hero+0x34);
            CHECK(std::abs(std::remainder(std::atan2(end.x,end.z)-target,2*pi))<.002f);
        }
    }
    std::printf("PASS manual lock/unlock: %u transitions, %u native frames at 30/60 Hz; side/behind/shortest-wrap, armed/unarmed, max yaw rate %.5f rad/s; no animation snap, camera transform or input-basis feedback\n",transitions,frames,maximum_rate);
}
int main(){
    Setup();enabled=false;HookNoOp();CHECK(reads==0);
    for(auto [a,v]:std::vector<std::pair<uint32_t,uint32_t>>{{hero+0x130,0},{body+0x30,32},{body+0x34,state+4},
      {state,0x28cccc},{hero+0x54,0x7000},{0xc80c,8}}){Setup();W(a,v);HookNoOp();}
    Setup();W(hero+0xc,0xc900u);W(0xc908,0x9000u);HookNoOp();
    Setup();heading_valid=false;HookNoOp();Setup();heading_x=std::numeric_limits<float>::quiet_NaN();HookNoOp();
    Setup();denied_page=body&~4095u;HookNoOp();
    Setup();auto npc=Context();npc.ebp=0x16000;npc.esi=0x16200;
    W(0x16130,0x16400u);W(0x16434,0x16200u);W(0x16200,0x28cc8cu);W(stack+0x30,0x16400u);W(stack+0x34,1.f/60);
    const auto npc_before=guest;MinorityShoulderLocomotionFacing(npc,guest.data());CHECK(heading_calls==0 && guest==npc_before);
    for(float yaw:{0.f,1.f,-1.f,3.14159265f}){
        Setup();heading_x=std::sin(yaw);heading_z=std::cos(yaw);
        for(int frame=0;frame<60;++frame){
            auto f=Input(0,-127);CHECK(Near(f.x,heading_x)&&Near(f.z,heading_z));
            auto r=Input(127,0);CHECK(Near(r.x,heading_z)&&Near(r.z,-heading_x));
            auto b=Input(0,127);CHECK(Near(b.x,-heading_x)&&Near(b.z,-heading_z));
            // Actor turning cannot feed back into the input basis.
            W(hero+0x34,MoveVector{std::sin(float(frame)),0,std::cos(float(frame))});
        }
    }
    Setup();Directions();CHECK(Near(R<MoveVector>(state+0x2c).x,1));CHECK(Near(R<MoveVector>(state+0x3c).z,1));
    std::printf("native movement angle %.5f facing angle %.5f\n",R<float>(state+0x38),R<float>(state+0x48));CHECK(Near(std::abs(R<float>(state+0x38)),90));CHECK(Near(R<float>(state+0x48),0));
    Animation();CHECK(Near(std::abs(animation_angle),90));CHECK(Near(R<MoveVector>(hero+0x34).z,1));
    Setup();heading_x=1;heading_z=0;W(0xd100,MoveVector{0,0,-1});Directions();Animation();
    CHECK(Near(std::abs(animation_angle),180));CHECK(Near(R<MoveVector>(hero+0x34).z,1));
    Turn();auto forward=R<MoveVector>(hero+0x34);std::printf("native bounded turn %.5f %.5f yaw %.5f\n",forward.x,forward.z,std::atan2(forward.x,forward.z));CHECK(Near(std::atan2(forward.x,forward.z),7.f/60));
    for(int i=0;i<30;++i){Directions();Turn();}forward=R<MoveVector>(hero+0x34);CHECK(Near(forward.x,1)&&Near(forward.z,0));
    Setup();movement_command=false;heading_x=1;heading_z=0;Directions();CHECK(Near(R<float>(state+0x4c),0));
    Turn();forward=R<MoveVector>(hero+0x34);CHECK(Near(std::atan2(forward.x,forward.z),7.f/60));
    Setup();pending_heading=true;Directions();CHECK(Near(R<MoveVector>(state+0x3c).x,-1));CHECK(Near(R<MoveVector>(state+0x2c).x,1));
    Setup();W(0xc404,0x40000u);W(state+8,0x2002u);heading_x=1;heading_z=0;
    W(0xd100,MoveVector{0,0,1});Directions();Turn();
    CHECK(Near(R<MoveVector>(state+0x3c).x,1));CHECK(Near(R<MoveVector>(state+0x2c).z,1));
    CHECK(Near(std::atan2(R<MoveVector>(hero+0x34).x,R<MoveVector>(hero+0x34).z),7.f/60));
    run_held=true;Directions();CHECK(!forward_run.run);
    Setup();locked_heading=true;W(0xd100,MoveVector{0,0,1});Directions();
    CHECK(Near(R<MoveVector>(state+0x3c).x,1));CHECK(Near(R<MoveVector>(state+0x2c).z,1));
    run_held=true;W(state+8,0x2000u);Directions();CHECK(forward_run.run);CHECK(Near(R<MoveVector>(state+0x3c).z,1));
    pending_heading=true;Directions();CHECK(!forward_run.run);CHECK(Near(R<MoveVector>(state+0x3c).x,-1));
    ManualLockTransitions();
    // Native negative control: disabling retains the dt=100 snap and angle zeroing.
    Setup();enabled=false;Directions();Animation();CHECK(Near(animation_angle,0));forward=R<MoveVector>(hero+0x34);CHECK(Near(forward.x,1));
    std::puts("PASS: actual native input basis, separate movement/facing, directional animation query, snap suppression, bounded original quaternion turn, no actor feedback, off/native baseline, ownership/carry/forced/parent/malformed guards and CPU preservation.");
    std::puts("LIMIT: camera heading, input command lookup, animation resolver and angle-wrap leaf are controlled; actual clip selection and visual animation blending require separate evidence.");
}
#endif
