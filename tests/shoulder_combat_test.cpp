#define TurnSample CombatTurnSample
#include "../src/game/shoulder_combat.cpp"
#undef TurnSample
#include "../src/game/shoulder_movement.cpp"
namespace shoulder_pose { uint32_t Clip(uint8_t*,uint32_t,const char*,bool){return 0;} bool Owned(uint8_t*,uint32_t){return false;} bool Matches(uint8_t*,uint32_t,bool){return false;} bool Active(uint8_t*){return false;} uint32_t TurnClip(uint8_t*,uint32_t,const char*,int){return 0;} bool TurnOwned(uint8_t*,uint32_t){return false;} uint32_t CrouchClip(uint8_t*,uint32_t,const char*){return 0;} bool CrouchOwned(uint8_t*,uint32_t){return false;} }
#include "cpu/x86_ops.h"
#include "../sdk/runtime/xdk/crt_math.cpp"
#include <array>
#include <cstdarg>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000);
bool enabled=true, camera_active=true, native_hooks=true;
#ifdef MR_SHOULDER_LOCK_INTEGRATION
bool lock_distance_hook=true;
bool lock_membership_hook=true;
bool deep_lock_candidates=false;
unsigned lock_candidate_logs=0;
unsigned lock_origin_refreshes=0;
unsigned lock_heading_queries=0,lock_page_queries=0;
std::vector<std::string> lock_view_logs;
X86_FUNC(native_lock_E5250);
X86_FUNC(native_lock_27710);
X86_FUNC(native_lock_EE380);
#endif
bool input_active=true;
uint64_t input_epoch=7;
uint32_t test_lock_handle=0;
unsigned fallback_allocs=0, freed_commands=0;
uint32_t denied=UINT32_MAX;
Vec3 camera_heading{0,0,1};
constexpr uint32_t hero=0x6000, body=0x8000, state=0x9000, controller=0xa000, registry=0x10000;
unsigned eligible_calls=0;
std::vector<uint16_t> candidates;
namespace mem { bool IsCommitted(uint32_t a) {
#ifdef MR_SHOULDER_LOCK_INTEGRATION
    ++lock_page_queries;
#endif
    return a>=0x1000 && a<0x400000 && a!=denied;
} }
namespace pc {
bool ShoulderCameraEnabled() { return enabled; }
bool ShoulderLookSnapshot(ShoulderLook& look) { look.epoch=input_epoch;return input_active; }
}
namespace logx { void Write(Level,const char* format,...) {
#ifdef MR_SHOULDER_LOCK_INTEGRATION
    if(std::strstr(format,"event=manual_lock_candidate"))++lock_candidate_logs;
    if(std::strstr(format,"event=manual_lock_view_gap")){
        char text[2048]{};va_list args;va_start(args,format);std::vsnprintf(text,sizeof(text),format,args);va_end(args);
        lock_view_logs.emplace_back(text);
    }
#endif
} }
bool MinorityShoulderHeading(uint8_t*,uint32_t h,float& x,float& z) {
#ifdef MR_SHOULDER_LOCK_INTEGRATION
    ++lock_heading_queries;
#endif
    x=camera_heading.x;z=camera_heading.z;return h==hero&&camera_active;
}
template<class T> void W(uint32_t a,T v) { std::memcpy(guest.data()+a,&v,sizeof(v)); }
template<class T> T R(uint32_t a) { T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v; }
bool Near(float a,float b,float e=.00003f) { return std::abs(a-b)<e; }
#ifndef MR_SHOULDER_LOCK_INTEGRATION
bool MinorityShoulderLockQuery(uint8_t*) { return false; }
bool MinorityShoulderLockTarget(uint8_t*,uint32_t h,uint32_t& target) {
    target=0;if(h!=hero||!test_lock_handle)return false;
    const auto slot=((test_lock_handle>>3)&0x3ff)*8;
    const auto e=R<uint32_t>(registry+0xa0+slot);
    if(!e||R<uint32_t>(registry+0xa4+slot)!=(test_lock_handle>>13)||R<uint32_t>(e+0x134)!=test_lock_handle)return false;
    target=test_lock_handle;return true;
}
bool MinorityShoulderLockHeading(uint8_t* b,uint32_t h,float& x,float& z) {
    uint32_t handle=0;if(!MinorityShoulderLockTarget(b,h,handle))return false;
    const auto target=R<uint32_t>(registry+0xa0+((handle>>3)&0x3ff)*8);
    const auto a=R<Vec3>(hero+0x44),p=R<Vec3>(target+0x44);const float length=std::hypot(p.x-a.x,p.z-a.z);
    if(length<.001f)return false;x=(p.x-a.x)/length;z=(p.z-a.z)/length;return true;
}
#endif
#include "../analysis/shoulder_combat_native_fixture.inc"
X86_FUNC(sub_0001D730) { CHECK(false); }
X86_FUNC(sub_000E5250) {
#ifdef MR_SHOULDER_LOCK_INTEGRATION
    if(deep_lock_candidates){native_lock_E5250(ctx,base);return;}
#endif
    ctx.eax=0x20000;ctx.esp+=4;
}
X86_FUNC(sub_00027710) {
#ifdef MR_SHOULDER_LOCK_INTEGRATION
    if(deep_lock_candidates){native_lock_27710(ctx,base);return;}
#endif
    const uint16_t n=R<uint16_t>(ctx.ecx+8);
    if (n>=candidates.size()) { W(ctx.ecx+8,uint16_t(0xffff)); W(ctx.ecx+10,uint16_t(0xffff)); }
    else { W(ctx.ecx+8,uint16_t(n+1)); W(ctx.ecx+10,candidates[n]); }
    ctx.esp+=4;
}
X86_FUNC(sub_0002DEF0) { ++eligible_calls;ctx.eax=R<uint32_t>(R<uint32_t>(ctx.esp+4)+0x150)?0:1;ctx.esp+=8; }
X86_FUNC(sub_000EE380) {
#ifdef MR_SHOULDER_LOCK_INTEGRATION
    if(deep_lock_candidates){native_lock_EE380(ctx,base);return;}
#endif
    ctx.eax=R<uint32_t>(R<uint32_t>(ctx.esp+4)+0x158);ctx.esp+=4;
}
X86_FUNC(sub_00029310) { ctx.eax=0;ctx.esp+=4; }
X86_FUNC(sub_000B25D0) { ctx.eax=0x21000;ctx.esp+=8; }
#ifndef MR_SHOULDER_LOCK_INTEGRATION
X86_FUNC(sub_000F7BA0) { ctx.eax=0x22000;ctx.esp+=8; }
#endif
X86_FUNC(sub_0003DA20) { CHECK(false); } // Camera direction is explicitly nonzero in candidate cases.
X86_FUNC(sub_001F2740) { ctx.esp+=4; }
X86_FUNC(sub_001F2F25) { ++fallback_allocs;ctx.eax=0;ctx.esp+=4; }
X86_FUNC(sub_001F2BDB) { CHECK(false); }
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t target) {
    switch(target) {
#ifdef MR_PC_GRAB_INTEGRATION
    case 0x123456:CHECK(ctx.ecx==hero&&R<uint32_t>(ctx.esp+4)==0x83);ctx.eax=0;ctx.esp+=4;return;
    case 0x123457:ctx.eax=0x60000;ctx.esp+=8;return; // Controlled native target-region accessor.
#endif
    case 0xb49a0:sub_000B49A0(ctx,base);return;
    case 0x55b30:sub_00055B30(ctx,base);return;
    case 0x106e50:sub_00106E50(ctx,base);return;
    case 0x12c90:sub_00012C90(ctx,base);return;
    case 0x126b20:++freed_commands;sub_00126B20(ctx,base);return;
#ifdef MR_SHOULDER_LOCK_INTEGRATION
    case 0x35c20:++lock_origin_refreshes;sub_00035C20(ctx,base);return;
    case 0x5a3f0:sub_0005A3F0(ctx,base);return;
#endif
    default:std::fprintf(stderr,"unhandled target %x return=%x ecx=%x\n",target,R<uint32_t>(ctx.esp),ctx.ecx);CHECK(false);
    }
}

void Identity(uint32_t entity,Vec3 position) {
    W(entity+0x54,entity+0x14); W(entity+0x14,1.f);W(entity+0x28,1.f);W(entity+0x3c,1.f);W(entity+0x50,1.f);
    W(entity+0x44,position);
}
uint32_t Register(uint32_t entity,uint16_t slot) {
    const uint32_t handle=0x2000+uint32_t(slot)*8;
    W(entity+0x134,handle);W(registry+0xa0+slot*8,entity);W(registry+0xa4+slot*8,1u);return handle;
}
uint32_t Candidate(uint16_t slot,float yaw,float distance=2.f) {
    const uint32_t entity=0x30000+slot*0x1000;
    Identity(entity,{distance*std::sin(yaw),0,distance*std::cos(yaw)});
    W(entity+0x144,0x800000u);W(entity+0x140,0x2a000u); Register(entity,slot);candidates.push_back(slot);return entity;
}
void Setup(bool melee=false) {
    std::fill(guest.begin(),guest.end(),0);LoadNativeConstants();enabled=camera_active=native_hooks=true;denied=UINT32_MAX;
    camera_heading={0,0,1};turn={};pending={};wait_for_release=false;candidates.clear();eligible_calls=0;
    input_active=true;input_epoch=7;fallback_allocs=freed_commands=0;test_lock_handle=0;
    W(0x2dafe8,0x5000u);W(0x5110,hero);W(0x2db9f8,registry);Register(hero,1);
    Identity(hero,{});W(hero+0x130,body);W(hero+0x13c,controller);W(hero+0x140,0xb000u);W(0xb03c,100.f);W(0xb2f4,180.f);
    W(body+0x30,melee?0x15u:0u);W(body+0x34+(melee?0x15*4:0),state);W(state,melee?0x28cdfcu:0x28cc8cu);
    W(state+0x90,0u);W(state+0x3c,1u);W(state+8,0x800u);W(0x2dc084,0xc000u);W(0xc0fc,0x20u);
    W(controller+0x44,0x20000u);
    W(body,body+4);W(body+8,body);W(0x2f0360,1000u);
    W(0x2e20d0,0x50000u);W(0x50000,0x50020u);W(0x50004,0x50024u);W(0x50020,0x50100u);
    W(0x50100,0x30u);W(0x5010c,0x26000u);W(0x50110,0x27000u);
}
X86Context Context() { X86Context c{};c.esp=0x18000;c.fcw=0x27f;return c; }
void Preserved(X86Context& ctx,void(*hook)(X86Context&,uint8_t*)) {
    const auto before=ctx;hook(ctx,guest.data());CHECK(!std::memcmp(&before,&ctx,sizeof(ctx)));
}
uint32_t Select(bool use_aim=true) {
    auto c=Context(); c.ecx=controller;
    uint32_t hc=0,hs=0;Vec3 hh{};CHECK(Hero(guest.data(),hero,hc,hs,hh));CHECK(OrdinaryIntent(guest.data(),hs));
    W(c.esp,hero);W(c.esp+4,Vec3{});W(c.esp+0x10,4.f);W(c.esp+0x14,1u);W(c.esp+0x18,Vec3{1,0,0});
    if (use_aim) Preserved(c,MinorityShoulderMeleeAim);
    c.esp-=4;W(c.esp,0x5a92fu);sub_0005A3F0(c,guest.data());
    CHECK(c.esp==0x18024 && c.top==0);return c.eax;
}
uint32_t Command(uint32_t target,uint32_t attack,uint32_t caller=0x54e54) {
    auto c=Context();c.ecx=0x26000;c.ebx=hero;c.ebp=controller;c.edi=controller;
    W(c.esp,caller);W(c.esp+4,target);W(c.esp+8,attack);W(c.esp+0xc,Vec3{1,0,0});W(c.esp+0x4c,hero);
    sub_00055B30(c,guest.data());CHECK(c.esp==0x18030);CHECK(c.eax==0x26000);return R<uint32_t>(0x26014);
}
float TurnNative(float yaw,bool hooks=true,float dt=1.f/60.f,float default_rate=100.f) {
    native_hooks=hooks;W(0xb03c,default_rate);
    const uint32_t target=Candidate(2,yaw);W(state+0x10,R<uint32_t>(target+0x134));
    auto c=Context();c.ecx=state;W(c.esp,0x116139u);W(c.esp+4,hero);W(c.esp+8,body);W(c.esp+12,dt);
    sub_00114A20(c,guest.data());CHECK(c.esp==0x18010 && c.top==0);
    const Vec3 f=R<Vec3>(hero+0x34);return std::atan2(f.x,f.z);
}
void Queue(uint32_t command=0x26000) {
    auto c=Context();c.ecx=body;W(c.esp,0xfffffff0u);W(c.esp+4,command);
    sub_00106E50(c,guest.data());CHECK(c.esp==0x18008);
}
void ClearQueue() {
    auto c=Context();c.ecx=body;W(c.esp,0xfffffff0u);
    sub_0012DAB0(c,guest.data());CHECK(c.esp==0x18004);
    CHECK(R<uint32_t>(body)==body+4 && R<uint32_t>(body+8)==body);
}
uint32_t Transition() {
    auto c=Context();c.ecx=state;W(c.esp,0x110f0cu);W(c.esp+4,hero);W(c.esp+8,body);
    sub_0010FFD0(c,guest.data());CHECK(c.esp==0x1800c && c.top==0);return c.eax;
}
void Prepare(uint32_t actor=hero,uint32_t b=body) {
    auto c=Context();c.eax=b;W(c.esp+0x2c,actor);
    std::array<uint8_t,16> low{},high{};low.fill(0xa5);high.fill(0x5a);
    W(c.esp-0x410,low);W(c.esp+0x80,high);
    std::array<uint8_t,0x400> scratch{};std::memcpy(scratch.data(),guest.data()+c.esp-0x400,0x400);
    Preserved(c,MinorityShoulderMeleePrepare);
    CHECK(R<decltype(low)>(c.esp-0x410)==low && R<decltype(high)>(c.esp+0x80)==high);
    CHECK(!std::memcmp(scratch.data(),guest.data()+c.esp-0x400,0x400));
}
void Yaw(float angle) {
    W(hero+0x34,Vec3{std::sin(angle),0,std::cos(angle)});
    W(hero+0x14,Vec3{std::cos(angle),0,-std::sin(angle)});
}
void StartPreparation(uint32_t target=0) {
    camera_heading={0,0,-1};Command(target,1);Queue();CHECK(Transition()==UINT32_MAX);CHECK(pending.base);
    ClearQueue();CHECK(freed_commands==1);W(0xc0fc,0u);
}
void NativePreparationStep() {
    auto c=Context();c.esi=state;c.ebp=hero;W(c.esp+0x30,body);W(c.esp+0x34,1.f/60.f);
    const auto movement=R<Vec3>(state+0x2c);Preserved(c,MinorityShoulderLocomotionFacing);
    const auto desired=R<Vec3>(state+0x3c);CHECK(Near(desired.x,pending.values.direction.x) && Near(desired.z,pending.values.direction.z));
    CHECK(!std::memcmp(&movement,guest.data()+state+0x2c,sizeof(movement)));
    c=Context();c.esi=state+0x3c;c.ebp=hero;c.edi=body;
    W(c.esp,hero);W(c.esp+4,state+0x3c);W(c.esp+8,1.f/60.f);W(c.esp+12,-1.f);
    Preserved(c,MinorityShoulderLocomotionTurn);CHECK(Near(R<float>(c.esp+12),3.5f));
    c.esp-=4;W(c.esp,0xfffffff0u);sub_001076B0(c,guest.data());CHECK(c.esp==0x18010);
}
void PreparationTests() {
    Setup();StartPreparation();const auto saved=pending.values;
    CHECK(R<uint16_t>(0x50108)==1);CHECK(R<uint32_t>(0x50114)==0x26004); // Native cleanup returned the original command.
    float x=0,z=0;CHECK(MinorityShoulderPendingHeading(guest.data(),hero,x,z));CHECK(Near(z,-1));
    Prepare(0x7000,0x8800);CHECK(pending.base); // NPC callback must not cancel a hero tap.
    // Actual original rotate_body advances the stationary character; no animation is
    // committed until the original transition routine sees an aligned queued command.
    unsigned frames=0;
    while (pending.base && frames++<40) {
        W(0x2f0360,1000u+frames*16);Prepare();
        if(!pending.base)break;
        CHECK(Transition()==UINT32_MAX);
        NativePreparationStep();
    }
    CHECK(frames>=24 && frames<=27);CHECK(!pending.base);CHECK(Transition()==0x15);CHECK(fallback_allocs==0);
    CHECK(R<uint32_t>(0x26018)==saved.attack);CHECK(R<uint32_t>(0x26004)==body+4);CHECK(R<uint32_t>(body)==0x26004);
    const auto after=guest;Prepare();CHECK(guest==after); // Deliver a tap exactly once.
    ClearQueue();CHECK(freed_commands==2 && R<uint16_t>(0x50108)==1);

    Setup();camera_heading={0,0,-1};Command(0,1);Queue();native_hooks=false;CHECK(Transition()==0x15);CHECK(!pending.base); // Omitted-hook negative control.
    Setup();camera_heading={0,0,-1};Command(0,1);Queue();W(0xc0fc,0u);CHECK(Transition()==0x15);CHECK(!pending.base);
    Setup();camera_heading={0,0,-1};Command(0,4);W(0x26010,0xfffffffeu);W(0x26028,0x01000100u);W(0x2602c,.25f);
    Queue();CHECK(Transition()==UINT32_MAX);ClearQueue();W(0xc0fc,0u);Yaw(3.141592654f);Prepare();
    CHECK(!pending.base && R<uint32_t>(0x26010)==0xfffffffeu && R<uint32_t>(0x26018)==4);
    CHECK(R<uint32_t>(0x26028)==0x01000100u && Near(R<float>(0x2602c),.25f));
    for(float degrees:{19.99f,20.01f}) {
        Setup();camera_heading={0,0,1};Yaw(degrees*3.141592654f/180);Command(0,1);Queue();
        CHECK(Transition()==(degrees<20?0x15u:UINT32_MAX));CHECK(bool(pending.base)==(degrees>20));
    }
    // Alignment follows the same validated target, not just the center of the view.
    Setup();const auto side=Candidate(2,.8f);test_lock_handle=R<uint32_t>(side+0x134);Command(test_lock_handle,1);Queue();CHECK(Transition()==UINT32_MAX);
    CHECK(MinorityShoulderPendingHeading(guest.data(),hero,x,z));CHECK(Near(x,std::sin(.8f)));
    ClearQueue();W(0xc0fc,0u);unsigned side_frames=0;
    while(pending.base && side_frames++<10){Prepare();if(pending.base)NativePreparationStep();}
    CHECK(side_frames>=4 && side_frames<=6);CHECK(Transition()==0x15);ClearQueue();
    // 12DE80(...,3) selects movement variant3 within command type0, not type3.
    Setup();Command(0,1);Queue();W(0x27000,0x287500u);W(0x2700c,0u);W(0x27010,3u);Queue(0x27000);
    uint32_t ordinary=0;CHECK(PreparationQueue(guest.data(),body,ordinary) && ordinary==0x26000);
    auto lookup=Context();lookup.ecx=body;W(lookup.esp,0xfffffff0u);W(lookup.esp+4,3u);
    sub_0012DE80(lookup,guest.data());CHECK(lookup.eax==0x27000);
    // A deleted/reused target cannot survive buffering; the latest view owns a targetless strike.
    Setup();const auto enemy=Candidate(2,3.141592654f);StartPreparation(R<uint32_t>(enemy+0x134));
    W(registry+0xa4+16,2u);camera_heading={1,0,0};Yaw(1.570796327f);Prepare();
    CHECK(!pending.base && R<uint32_t>(0x26014)==0);CHECK(Near(R<Vec3>(0x2601c).x,1));
    for(int mode=0;mode<11;++mode) {
        Setup();StartPreparation();
        if(mode==0)enabled=false;if(mode==1)input_active=false;if(mode==2)++input_epoch;
        if(mode==3){W(hero+12,0x29000u);W(0x29008,0x28000u);}if(mode==4)W(body+0x30,0x19u);
        if(mode==5){W(body+0xf8,0x29000u);W(0x2900c,8u);}if(mode==6)W(body+0x130,0x1000000u);
        if(mode==7)W(0xc0fc,8u);if(mode==8)W(0x2dafe8,0x5200u);if(mode==9)W(registry+0xa4+8,2u);
        if(mode==10){Command(0,10);Queue();}
        Prepare();CHECK(!pending.base);CHECK(R<uint32_t>(body)==(mode==10?0x26004u:body+4));
        if(mode==10)CHECK(Transition()==0x15);
    }
    Setup();StartPreparation();W(0xc0fc,0x20u);W(0x2f0360,1751u);Prepare();CHECK(!pending.base && wait_for_release);
    Command(0,1);Queue();CHECK(Transition()==UINT32_MAX);CHECK(!pending.base);ClearQueue();
    W(0xc0fc,0u);Prepare();CHECK(!pending.base); // A future deliberate press can start a new preparation.
    W(0xc100,0x20u);Command(0,1);Queue();CHECK(Transition()==UINT32_MAX);
    // Existing allocation fallback remains a failure rather than a partially linked command.
    Setup();StartPreparation();W(0x50114,0u);Yaw(3.141592654f);const auto c=Context();
    std::array<uint8_t,0x400> scratch{};std::memcpy(scratch.data(),guest.data()+c.esp-scratch.size(),scratch.size());
    Prepare();CHECK(pending.base && fallback_allocs==1 && R<uint32_t>(body)==body+4);
    CHECK(!std::memcmp(scratch.data(),guest.data()+c.esp-scratch.size(),scratch.size()));
    std::puts("PASS: native one-tap preparation/queue allocation/destruction, production movement facing + native turn, 180-degree and off-center target alignment, 20-degree boundary, movement variant3/type0 coexistence, payload/scratch/canary preservation and lifecycle cancellation");
}
int main() {
    PreparationTests();
    Setup();const auto front=Candidate(2,0), side=Candidate(3,1.4f,.5f), rear=Candidate(4,3.0f,.4f);
    const auto selected=Select();std::printf("selected=%x expected=%x eligible=%u cone=%g\n",selected,front,eligible_calls,R<float>(0x18000-0x70+0x24));CHECK(selected==front); CHECK(eligible_calls==3);
    native_hooks=false;CHECK(Select(false)==side); // Direction/cone hooks are behaviorally necessary.
    Setup();Candidate(2,1.4f,.5f);CHECK(Select()==0);
    Setup();const auto invalid=Candidate(2,0,.5f);W(invalid+0x150,1u);const auto good=Candidate(3,.3f,2.f);CHECK(Select()==good);
    Setup();const auto skipped=Candidate(2,0,.5f);W(skipped+0x158,1u);const auto good2=Candidate(3,.3f,2.f);CHECK(Select()==good2);
    Setup();const auto t=Candidate(2,0);const auto handle=R<uint32_t>(t+0x134);CHECK(Command(handle,1)==0);
    test_lock_handle=handle;CHECK(Command(handle,1)==handle);
    CHECK(Near(R<Vec3>(0x2601c).z,1));CHECK(Command(handle,4,0x5ac30)==handle);
    Identity(t,{2,0,0});CHECK(Command(handle,1)==handle);CHECK(Command(handle,6,0x54e54)==handle);
    CHECK(Near(R<Vec3>(0x2601c).x,1));Identity(t,{5,0,0});CHECK(Command(handle,1)==0);Identity(t,{2,0,0});
    CHECK(Command(handle,10,0x5ac30)==handle);CHECK(Near(R<Vec3>(0x2601c).x,1));
    CHECK(Command(handle,1,0xdeadbeef)==handle);test_lock_handle=handle+0x2000;CHECK(Command(handle+0x2000,1)==0);
    Setup();W(0xc0fc,0u);auto c=Context();c.ecx=controller;W(c.esp,hero);W(c.esp+0x18,Vec3{});
    auto before=guest;Preserved(c,MinorityShoulderMeleeAim);CHECK(guest==before);
    W(0xc0fc,0x20u);Preserved(c,MinorityShoulderMeleeAim);CHECK(Near(R<Vec3>(c.esp+0x18).z,1));
    W(0xc0fc,0x28u);W(c.esp+0x18,Vec3{1,0,0});before=guest;Preserved(c,MinorityShoulderMeleeAim);CHECK(guest==before);
    W(0xc0fc,0x20u);W(c.esp+0x18,Vec3{std::numeric_limits<float>::quiet_NaN(),0,0});before=guest;Preserved(c,MinorityShoulderMeleeAim);CHECK(guest==before);
    for (float yaw:{-3.f,-1.f,1.f,3.f}) {
        Setup(true);const float actual=TurnNative(yaw);std::printf("turn desired=%g actual=%g\n",yaw,actual);CHECK(Near(std::abs(actual),2*3.141592654f/60));
        Setup(true);CHECK(Near(TurnNative(yaw,false),yaw));
    }
    Setup(true);CHECK(Near(TurnNative(1,true,.1f,.5f),.1f));
    for (int mode=0;mode<10;++mode) {
        Setup(true);const auto e=Candidate(2,1.4f);const auto h=R<uint32_t>(e+0x134);
        if(mode==0)enabled=false;if(mode==1)camera_active=false;if(mode==2)W(hero+0x54,0x28000u);
        if(mode==3){W(hero+0xc,0x27000u);W(0x27008,0x28000u);}if(mode==4)W(body+0x30,0x19u);
        if(mode==5)W(state,0x28ce10u);if(mode==6)W(registry+0xa4+8,2u);if(mode==7)W(0x5110,0x7000u);
        if(mode==8)camera_heading={std::numeric_limits<float>::infinity(),0,0};
        if(mode==9){W(body+0xf8,0x29000u);W(0x2900c,8u);}
        CHECK(Command(h,1)==h);CHECK(Near(TurnNative(1.f),1.f));
    }
    std::puts("PASS: native candidate ranking/eligibility/cone, native command constructor and actual melee facing; hooks-off negative controls, direction, ownership and excluded actions");
    return 0;
}
