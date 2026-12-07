#define MR_SHOULDER_POSE_TEST
#define MR_SHOULDER_TEST_NO_MAIN
#include "shoulder_movement_test.cpp"
#include "../src/game/shoulder_pose.cpp"
uint32_t allocation_next=0x210000;bool allocate=true;unsigned allocations=0,constructed=0,decoded=0;
bool pas_hook=true,pas_reload=false;
bool partial_name=false;
namespace mem {uint32_t AllocSystem(uint32_t size,uint32_t){if(!allocate)return 0;auto p=allocation_next;allocation_next+=(size+15)&~15u;CHECK(allocation_next<0x280000);++allocations;return p;}}
#include "../analysis/shoulder_pose_native_fixture.inc"
X86_FUNC(sub_001D62A0){CHECK(false);}
X86_FUNC(sub_000A8D90){decoded=(ctx.ecx-0x180030)/0x38;W(0x170000,uint8_t(decoded||partial_name?'x':0));ctx.eax=0x170000;ctx.esp+=4;}
X86_FUNC(sub_0002F980){ctx.eax=100+decoded;ctx.esp+=8;}
X86_FUNC(sub_001F2F37){CHECK(false);}
X86_FUNC(sub_000B04E0){auto a=R<uint32_t>(R<uint32_t>(ctx.esp+4)),b=R<uint32_t>(R<uint32_t>(ctx.esp+8));ctx.eax=!std::strcmp((char*)base+a+4,(char*)base+b+4);ctx.esp+=4;}
#ifndef MR_SHOULDER_TURN_TEST
X86_FUNC(sub_0010F790){ctx.eax=0;ctx.esp+=4;}
#endif
X86_FUNC(sub_0012FFA0){ctx.esp+=4;}
X86_FUNC(sub_00133510){CHECK(false);}
X86_FUNC(sub_00029060){CHECK(false);}
X86_FUNC(sub_0001EF40){ctx.esp+=8;}
void Construct(X86Context& c,uint8_t*,bool existing){
    CHECK(R<uint32_t>(c.esp+4)==(existing?0x160000u:hero));++constructed;
    W(0x160000,0x161000u);W(0x161000,0xdead0003u);W(0x160004,uint16_t(0x10));W(0x160008,hero);
    W(0x160044,R<uint32_t>(R<uint32_t>(c.esp+8)));W(0x160048,R<uint32_t>(c.esp+12));
    W(0x160084,0u);W(0x160088,0.f); // Native131470 single playback replaces secondary ownership.
    W(0x160050,R<float>(c.esp+20));W(0x160058,R<float>(R<uint32_t>(c.esp+12)+16));c.eax=0x160000;c.esp+=32;
}
X86_FUNC(sub_00135450){Construct(ctx,base,false);}
#ifndef MR_SHOULDER_TURN_TEST
X86_FUNC(sub_001354D0){Construct(ctx,base,true);}
#endif
template<class Data>void NativeLoad(const Data& d,bool derived=false){
    partial_name=d.bones==47;
    std::memcpy(guest.data()+0x180000,derived?d.data:d.original,derived?d.size:d.original_size);
    W(0x2b47e8,R<uint32_t>(0x180000));auto c=Context();Push(c,0);Push(c,0x180000);Push(c,0xf00d);sub_0012F7D0(c,guest.data());CHECK(c.esp==stack-8);
}
void PoseSetup(unsigned index){
    Setup();pose_keyboard_move=true;shoulder_pose::variants={};shoulder_pose::crouch_variants={};allocation_next=0x210000;allocations=constructed=0;allocate=true;animation_query={};
    W(0xc404,shoulder_pose_data::clips[index].armed?0x40000u:0u);W(state+8,shoulder_pose_data::clips[index].armed?0x200au:0x2002u);
    W(hero+0x134,0x2008u);W(0x2db9f8,0x140000u);W(0x1400a8,hero);W(0x1400ac,1u);
    W(body+0xf4,0x141000u);W(0x14100c,0x142000u);W(0x142000,0x143000u);W(0xc800,uint16_t(0));
    std::strcpy((char*)guest.data()+0x143004,shoulder_pose_data::clips[index].name);W(0x144000,0x143000u);
    W(hero+0xa0,0x145000u);W(0x145000,0x160000u);W(0x160008,hero);W(0x160044,0x143000u);
    W(0x160000,0x161000u);W(0x161000,0xdead0003u);W(0x160004,uint16_t(0x10));
    NativeLoad(shoulder_pose_data::clips[index]);W(0x160048,0x180000u);
    animation_query.base=guest.data();animation_query.hero=hero;animation_query.body=body;animation_query.state=state;animation_query.row=0xc800;animation_query.changed=true;
}
void Playback(uint32_t slot=0,uint32_t caller=0x2ccf2){
    auto c=Context();c.ecx=hero;Push(c,0xffffffff);Push(c,0);PushF(c,.2f);Push(c,0x180000);Push(c,0x144000);Push(c,slot);Push(c,caller);
    sub_0002B9C0(c,guest.data());CHECK(c.esp==stack&&c.ecx==hero);
}
bool Required(){auto c=Context();c.esi=body;c.ebp=0;W(body+0x100,0u);W(c.esp+0x34,hero);W(c.esp+0x38,0u);W(c.esp+0x14,0xc800u);auto before=c;bool v=MinorityShoulderUnarmedPlaybackRequired(c,guest.data());CHECK(!std::memcmp(&c,&before,sizeof(c)));return v;}
bool NativeRequired(){auto c=Context();c.esi=body;c.ebp=0;W(body+0x100,0u);W(body+0x104,0xffffffffu);W(c.esp+0x10,body);W(c.esp+0x18,0xffffffffu);W(c.esp+0x34,hero);W(c.esp+0x38,0u);W(c.esp+0x14,0xc800u);W(c.esp+0x44,0.f);NativePasCache(c,guest.data());CHECK(c.esp==stack&&c.top==0);return pas_reload;}
void ReloadCache(){
    Setup();shoulder_pose::reload_variants={};allocation_next=0x210000;allocations=0;allocate=true;
    std::array<uint32_t,15> saved{};
    for(unsigned i=0;i<15;++i){const auto& d=reload_pose_data::clips[i];
        NativeLoad(d,true);const std::vector<uint8_t> expected(guest.begin()+0x180000,guest.begin()+0x180000+d.size);
        std::array<uint32_t,64> ids{};for(unsigned n=0;n<47;++n)ids[n]=100+n;
        std::vector<uint8_t> local(d.data,d.data+d.size);shoulder_pose::Relocate(local.data(),0x180000,47,ids);CHECK(local==expected);
        NativeLoad(d);const auto before=guest;auto clip=shoulder_pose::ReloadClip(guest.data(),0x180000,d.name,d.rig);CHECK(clip);
        saved[i]=clip;CHECK(shoulder_pose::ReloadOwned(guest.data(),clip)&&!shoulder_pose::Owned(guest.data(),clip));
        CHECK(R<uint32_t>(clip+0x30)==100&&R<float>(clip+0x10)==1.15f);
        CHECK(!std::memcmp(guest.data()+0x180000,before.data()+0x180000,d.original_size));
        std::memcpy(local.data(),d.data,d.size);shoulder_pose::Relocate(local.data(),clip,47,ids);CHECK(!std::memcmp(local.data(),guest.data()+clip,d.size));
        for(unsigned n=0;n<47;++n)CHECK(!R<uint32_t>(clip+0x30+n*0x38+44)&&!R<uint32_t>(clip+0x30+n*0x38+48));
        const auto count=allocations;CHECK(shoulder_pose::ReloadClip(guest.data(),0x180000,d.name,d.rig)==clip&&allocations==count);
        W(0x180030,UINT32_MAX);CHECK(!shoulder_pose::ReloadClip(guest.data(),0x180000,d.name,d.rig));NativeLoad(d);
        W(0x180400,uint8_t(R<uint8_t>(0x180400)^1));CHECK(!shoulder_pose::ReloadClip(guest.data(),0x180000,d.name,d.rig));
    }
    CHECK(allocations==15&&!shoulder_pose::ReloadClip(guest.data(),0x180000,"UNKNOWN"));
    const auto& d=reload_pose_data::clips[0];NativeLoad(d);for(unsigned n=0;n<47;++n)W(0x180030+n*0x38,200+n);
    CHECK(!shoulder_pose::ReloadClip(guest.data(),0x180000,d.name,d.rig));auto c=Context();MinorityShoulderUnarmedWorldEnded(c,guest.data());
    for(auto clip:saved)CHECK(!shoulder_pose::ReloadOwned(guest.data(),clip));
    CHECK(shoulder_pose::ReloadClip(guest.data(),0x180000,d.name,d.rig)==saved[0]&&allocations==15&&R<uint32_t>(saved[0]+0x30)==200);
    std::puts("PASS15 manual reload caches across John, Nikki and Moseley: actual native partial-SPINE relocation, full retail identity, duration1.15, no signal tracks, separate gait ownership, immutable reuse and world-ended dictionary reset");
}
void CrouchSetup(unsigned index){
    PoseSetup(4);shoulder_pose::crouch_variants={};W(state+8,0xe01eu);
    const auto& d=crouch_pose_data::clips[index];NativeLoad(d);W(0x160048,0x180000u);
    std::strcpy((char*)guest.data()+0x143004,d.name);
    W(0x141010,1u);W(0x141014,0x141100u);W(0x141100,0u);W(0x14110c,int16_t(4));W(0x141110,0x141200u);
    const char* names[]={"JB_ARMED_QUICK_STRAFE_F_SHOTGUN","JB_ARMED_QUICK_STRAFE_L","JB_ARMED_QUICK_STRAFE_R","JB_ARMED_QUICK_STRAFE_B"};
    for(unsigned i=0;i<4;++i){W(0x141200+i*0x1c,uint16_t(i+1));W(0x142004+i*4,0x146000+i*80);std::strcpy((char*)guest.data()+0x146004+i*80,names[i]);}
}
void CrouchCache(){
    for(unsigned i=0;i<16;++i){CrouchSetup(i);const auto& d=crouch_pose_data::clips[i];
        NativeLoad(d,true);const std::vector<uint8_t> expected(guest.begin()+0x180000,guest.begin()+0x180000+d.size);
        std::array<uint32_t,64> ids{};for(unsigned n=0;n<d.bones;++n)ids[n]=n?100+n:UINT32_MAX;
        std::vector<uint8_t> local(d.data,d.data+d.size);shoulder_pose::Relocate(local.data(),0x180000,d.bones,ids);CHECK(local==expected);
        NativeLoad(d);const auto original=guest;pas_hook=false;CHECK(!NativeRequired());pas_hook=true;CHECK(NativeRequired());Playback();
        const auto variant=R<uint32_t>(0x160048);CHECK(shoulder_pose::CrouchOwned(guest.data(),variant)&&!shoulder_pose::Owned(guest.data(),variant));
        CHECK(!std::memcmp(original.data()+0x180000,guest.data()+0x180000,d.original_size));CHECK(R<float>(variant+16)==d.duration);
        CHECK(!Required());Playback();CHECK(constructed==1&&allocations==1);
        float pace=0;CHECK(!DirectionalGait(guest.data(),0x160000,pace));
        W(0x180400,uint8_t(R<uint8_t>(0x180400)^1));CHECK(!shoulder_pose::CrouchClip(guest.data(),0x180000,d.name));NativeLoad(d);
        for(unsigned n=1;n<d.bones;++n)W(0x180030+n*0x38,200+n);
        CHECK(!shoulder_pose::CrouchClip(guest.data(),0x180000,d.name));auto c=Context();MinorityShoulderUnarmedWorldEnded(c,guest.data());
        CHECK(!shoulder_pose::CrouchOwned(guest.data(),variant));CHECK(shoulder_pose::CrouchClip(guest.data(),0x180000,d.name)==variant&&allocations==1);
    }
    for(unsigned guard=0;guard<15;++guard){CrouchSetup(0);switch(guard){
        case 0:enabled=false;break;case 1:run_held=true;break;case 2:run_input_valid=false;break;case 3:pose_keyboard_move=false;break;
        case 4:W(state+8,0xe01au);break;case 5:W(0xc404,0u);break;case 6:pending_heading=true;break;
        case 7:W(body+0x30,0x12u);break;case 8:W(state+0x64,int16_t(1));break;case 9:W(body+0x130,0x40u);break;
        case 10:W(0xc80c,8u);break;case 11:W(state+0x4c,0.f);break;case 12:W(0x14110c,int16_t(1));break;
        case 13:allocate=false;break;case 14:W(0x1400ac,2u);break;}
        CHECK(!Required());Playback();CHECK(!constructed&&R<uint32_t>(0x160048)==0x180000);
    }
    for(unsigned exit=0;exit<9;++exit){CrouchSetup(3);Playback();const auto selected=R<uint32_t>(0x160048);auto facing=Context();facing.ebp=hero;facing.esi=state;
        switch(exit){case 0:pose_keyboard_move=false;break;case 1:run_input_valid=false;break;case 2:enabled=false;break;case 3:run_held=true;break;
        case 4:W(state+0x64,int16_t(1));break;case 5:pending_heading=true;break;case 6:++run_epoch;run_input_valid=false;break;
        case 7:W(state+8,0xe01au);break;case 8:W(0xc404,0u);break;}
        W(state+0x6b,uint8_t(0));MinorityShoulderLocomotionFacing(facing,guest.data());CHECK(R<uint8_t>(state+0x6b)==1);
        CHECK(NativeRequired());Playback();CHECK(R<uint32_t>(0x160048)==0x180000&&constructed==2);
        pose_keyboard_move=true;run_input_valid=enabled=true;run_held=pending_heading=false;W(state+0x64,int16_t(0));W(state+8,0xe01eu);W(0xc404,0x40000u);
        W(state+0x6b,uint8_t(0));MinorityShoulderLocomotionFacing(facing,guest.data());CHECK(R<uint8_t>(state+0x6b)==1);
        CHECK(NativeRequired());Playback();CHECK(R<uint32_t>(0x160048)==selected&&constructed==3&&allocations==1);
    }
    CrouchSetup(0);Playback();W(0xc80c,8u);CHECK(NativeRequired());Playback();CHECK(R<uint32_t>(0x160048)==0x180000);
    std::puts("PASS16 crouch native relocation/cache/lifetime cases,15 admission exclusions,9 eligibility exit/resume cases, scripted same-ID restoration; exact retail lower/clock ownership stays separate from standing pace.");
}
#ifndef MR_SHOULDER_POSE_NO_MAIN
int main(){
    ReloadCache();
    CrouchCache();
    for(unsigned i=0;i<8;++i){
        PoseSetup(i);const auto& d=shoulder_pose_data::clips[i];std::array<uint32_t,64> ids{};
        for(uint32_t n=0;n<d.bones;++n)ids[n]=n?100+n:UINT32_MAX;
        NativeLoad(d,true);std::vector<uint8_t> expected(guest.begin()+0x180000,guest.begin()+0x180000+d.size);
        std::vector<uint8_t> actual(d.data,d.data+d.size);shoulder_pose::Relocate(actual.data(),0x180000,d.bones,ids);CHECK(actual==expected);
        NativeLoad(d);const auto original=guest;pas_hook=false;CHECK(!NativeRequired());pas_hook=true;CHECK(NativeRequired());CHECK(Required());CHECK(allocations==1);Playback();auto variant=R<uint32_t>(0x160048);CHECK(shoulder_pose::Owned(guest.data(),variant));CHECK(constructed==1);CHECK(Near(R<float>(0x160050),.2f));
        CHECK(!std::memcmp(guest.data()+0x180000,original.data()+0x180000,d.original_size));
        CHECK(shoulder_pose::Matches(guest.data(),variant,d.armed)&&!shoulder_pose::Matches(guest.data(),variant,!d.armed));
        float pace=0;CHECK(DirectionalGait(guest.data(),0x160000,pace)&&pace==(i%4==3?.8f:1.f));
        CHECK(!Required());Playback();CHECK(constructed==1&&allocations==1);
        W(0xc404,d.armed?0u:0x40000u);CHECK(Required());W(0x160084,variant);Playback();CHECK(constructed==2&&shoulder_pose::Matches(guest.data(),R<uint32_t>(0x160048),!d.armed)&&!R<uint32_t>(0x160084));
        W(0xc404,d.armed?0x40000u:0u);CHECK(Required());Playback();CHECK(constructed==3&&R<uint32_t>(0x160048)==variant&&allocations==2);enabled=false;CHECK(Required());Playback();CHECK(constructed==4&&R<uint32_t>(0x160048)==0x180000);
        enabled=true;CHECK(Required());Playback();CHECK(constructed==5);run_held=true;CHECK(Required());Playback();CHECK(constructed==6&&R<uint32_t>(0x160048)==0x180000);
        std::printf("clip%u native relocation bytes=%u, original/derived/armed/off/Run cache transitions, private pace=%.1f PASS\n",i,d.size,pace);
    }
    for(unsigned guard=0;guard<18;++guard){PoseSetup(0);switch(guard){
        case 0:enabled=false;break;case 1:run_held=true;break;case 2:run_input_valid=false;break;case 3:pose_keyboard_move=false;break;
        case 4:W(state+8,4u);break;case 5:pending_heading=true;break;case 6:W(body+0x30,0x12u);break;case 7:W(0x1400ac,2u);break;
        case 8:W(0x5110,hero+0x1000);break;case 9:W(0x180060,999u);break;case 10:W(0x180400,uint8_t(1^R<uint8_t>(0x180400)));break;
        case 11:allocate=false;break;case 12:animation_query={};break;case 13:W(state+0x64,int16_t(1));break;
        case 14:W(body+0x130,0x40u);break;case 15:W(0xc80c,8u);break;case 16:W(state+0x4c,0.f);break;case 17:++run_epoch;run_input_valid=false;break;}
        CHECK(!Required());Playback();CHECK(!constructed&&R<uint32_t>(0x160048)==0x180000);
    }
    for(bool armed:{false,true})for(unsigned exit=0;exit<7;++exit){
        PoseSetup(armed?5:1);Playback();const auto selected=R<uint32_t>(0x160048);auto facing=Context();facing.ebp=hero;facing.esi=state;
        switch(exit){case 0:pose_keyboard_move=false;break;case 1:run_input_valid=false;break;case 2:enabled=false;break;
        case 3:run_held=true;break;case 4:W(state+0x64,int16_t(1));break;case 5:pending_heading=true;break;
        case 6:++run_epoch;run_input_valid=false;pose_keyboard_move=false;break;}
        W(state+0x6b,uint8_t(0));MinorityShoulderLocomotionFacing(facing,guest.data());CHECK(R<uint8_t>(state+0x6b)==1);
        CHECK(NativeRequired());Playback();CHECK(R<uint32_t>(0x160048)==0x180000&&constructed==2);
        pose_keyboard_move=true;run_input_valid=enabled=true;run_held=pending_heading=false;W(state+0x64,int16_t(0));
        W(state+0x6b,uint8_t(0));MinorityShoulderLocomotionFacing(facing,guest.data());CHECK(R<uint8_t>(state+0x6b)==1);
        CHECK(NativeRequired());Playback();CHECK(R<uint32_t>(0x160048)==selected&&constructed==3&&allocations==1);
    }
    PoseSetup(1);Playback();const auto left=R<uint32_t>(0x160048);const auto& right=shoulder_pose_data::clips[2];NativeLoad(right);
    std::strcpy((char*)guest.data()+0x143104,right.name);W(0x142000,0x143100u);W(0x144000,0x143100u);
    const auto right_variant=shoulder_pose::Clip(guest.data(),0x180000,right.name);W(0x160084,right_variant);float blend_pace=0;
    CHECK(!DirectionalGait(guest.data(),0x160000,blend_pace));Playback();CHECK(R<uint32_t>(0x160048)==right_variant&&right_variant!=left&&!R<uint32_t>(0x160084));
    CHECK(DirectionalGait(guest.data(),0x160000,blend_pace)&&blend_pace==1.f);
    PoseSetup(0);Playback();const auto p=R<uint32_t>(0x160048);W(0x180068,444u);CHECK(!shoulder_pose::Clip(guest.data(),0x180000,shoulder_pose_data::clips[0].name));CHECK(shoulder_pose::Owned(guest.data(),p));
    PoseSetup(0);auto facing=Context();facing.ebp=hero;facing.esi=state;W(state+0x6b,uint8_t(0));MinorityShoulderLocomotionFacing(facing,guest.data());CHECK(R<uint8_t>(state+0x6b)==1);
    Playback();W(state+0x6b,uint8_t(0));MinorityShoulderLocomotionFacing(facing,guest.data());CHECK(!R<uint8_t>(state+0x6b));
    enabled=false;MinorityShoulderLocomotionFacing(facing,guest.data());CHECK(R<uint8_t>(state+0x6b)==1);Playback();enabled=true;
    W(state+0x6b,uint8_t(0));MinorityShoulderLocomotionFacing(facing,guest.data());CHECK(R<uint8_t>(state+0x6b)==1);
    PoseSetup(0);std::array<uint32_t,8> saved{};
    for(unsigned i=0;i<8;++i){const auto& d=shoulder_pose_data::clips[i];NativeLoad(d);saved[i]=shoulder_pose::Clip(guest.data(),0x180000,d.name,d.armed);CHECK(saved[i]);}
    CHECK(allocations==8);
    const auto before_world=guest;const auto before_cpu=facing;MinorityShoulderUnarmedWorldEnded(facing,guest.data());CHECK(guest==before_world&&!std::memcmp(&facing,&before_cpu,sizeof(facing)));
    for(unsigned i=0;i<8;++i){const auto& d=shoulder_pose_data::clips[i];CHECK(!shoulder_pose::Owned(guest.data(),saved[i]));NativeLoad(d);
        for(uint32_t n=1;n<d.bones;++n)W(0x180030+n*0x38,200+n);
        CHECK(shoulder_pose::Clip(guest.data(),0x180000,d.name,d.armed)==saved[i]&&allocations==8);
        CHECK(R<uint32_t>(saved[i]+0x68)==201u&&shoulder_pose::Matches(guest.data(),saved[i],d.armed));
    }
    std::puts("PASS eight variants: actual12F7D0 relocation parity; actual2B9C0 cache reload/retention; actual108816 cache branch/negative control;18 native-fallback guards, immutable originals, bounded allocation, stale-rig rejection, toggle refresh.");
    std::puts("PASS14 owned eligibility exit/resume cases; changed-input epoch; cross-direction/mode reload clears secondary;8buffers reused only after world teardown with changed dictionary IDs.");
    std::puts("LIMIT: name decoding/dictionary, resource lookup, tree construction, rendering and full108530 surrounding dispatch are controlled boundaries; forced bit40 is admission-only (native scripted producer performs its own playback).");
}
#endif

