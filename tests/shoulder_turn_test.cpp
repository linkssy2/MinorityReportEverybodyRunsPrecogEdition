#define MR_SHOULDER_TURN_TEST
#define MR_SHOULDER_POSE_NO_MAIN
#include "shoulder_pose_test.cpp"
#include "../analysis/shoulder_turn_native_fixture.inc"
unsigned trees_registered=0;
X86_FUNC(sub_000B0810){W(ctx.ecx,R<uint32_t>(R<uint32_t>(ctx.esp+4)));ctx.esp+=8;}
X86_FUNC(sub_000B0890){ctx.esp+=4;}
X86_FUNC(sub_00130280){W(ctx.ecx+0x74,0x161100u);W(ctx.ecx+0x78,0x161100u);ctx.esp+=4;}
X86_FUNC(sub_00130860){W(0x161100,0x161200u);W(ctx.ecx+0x78,0x161104u);ctx.eax=1;ctx.esp+=16;}
X86_FUNC(sub_000318E0){CHECK(false);}
X86_FUNC(sub_000B1150){CHECK(false);}
X86_FUNC(sub_000B0FB0){CHECK(false);}
X86_FUNC(sub_001D6280){CHECK(false);}
X86_FUNC(sub_0012FE80){ctx.esp+=4;}
X86_FUNC(sub_000213B0){const auto tree=R<uint32_t>(ctx.esp+4);W(tree+4,uint16_t(R<uint16_t>(tree+4)|0x10));++trees_registered;ctx.esp+=8;}
constexpr uint32_t turn_tree=0x160000;
void TurnSetup(unsigned index){
    PoseSetup(0);animation_query={};turn_sample={};turn_playback={};shoulder_pose::turn_variants={};allocation_next=0x210000;allocations=0;trees_registered=0;
    const auto& d=turn_pose_data::clips[index];NativeLoad(d);W(turn_tree+0x48,0x180000u);
    std::strcpy((char*)guest.data()+0x143004,d.name);W(state+0x4c,0.f);W(state+8,0x2002u);W(body+0x130,0u);
    W(turn_tree+0x50,.2f);W(turn_tree+0x58,d.duration);W(turn_tree+0x5c,.8f);W(turn_tree+0x60,0x200u);W(turn_tree+0x64,int16_t(-1));
    W(0x141010,1u);W(0x141014,0x141100u);W(0x141100,0u);W(0x14110c,int16_t(4));W(0x141110,0x141200u);
    const char* names[]={"JB_ARMED_QUICK_STRAFE_F_SHOTGUN","JB_ARMED_QUICK_STRAFE_L","JB_ARMED_QUICK_STRAFE_R","JB_ARMED_QUICK_STRAFE_B"};
    for(unsigned i=0;i<4;++i){W(0x141200+i*0x1c,uint16_t(i+1));W(0x142004+i*4,0x146000+i*80);std::strcpy((char*)guest.data()+0x146004+i*80,names[i]);}
    if(index>=32){W(body+0x30,0x24u);W(body+0xc4,state);W(state,0x28c920u);W(state+4,0x24u);W(state+8,0u);}
}
void Pivot(bool block,float dt=1.f/60){
    if(!block){W(state+0x3c,MoveVector{heading_x,0,heading_z});Turn(dt);return;}
    auto c=Context();W(stack+4,state);W(stack+0x30,hero);W(stack+0x34,body);W(stack+0x38,dt);
    CHECK(MinorityShoulderBlockFacing(c,guest.data()));MinorityShoulderBlockTurnPose(c,guest.data());
}
void Tick(float dt){auto c=Context();c.ecx=turn_tree+0x50;PushF(c,dt);Push(c,0xf00d);sub_0010F7E0(c,guest.data());CHECK(c.esp==stack&&c.top==0);}
void Quiet(bool block){auto c=Context();if(block){W(stack+4,state);W(stack+0x30,hero);W(stack+0x34,body);W(stack+0x38,1.f/60);MinorityShoulderBlockTurnPose(c,guest.data());}
    else{c.ebp=hero;c.edi=body;W(stack+0x1c,1.f/60);MinorityShoulderNormalTurnPose(c,guest.data());}}
void Stop(bool block){for(unsigned i=0;i<8;++i)Quiet(block);}
void CacheCases(){
    for(unsigned i=0;i<36;++i){TurnSetup(i);const auto& d=turn_pose_data::clips[i];
        NativeLoad(d,true);const std::vector<uint8_t> expected(guest.begin()+0x180000,guest.begin()+0x180000+d.size);
        std::array<uint32_t,64> ids{};for(unsigned n=0;n<d.bones;++n)ids[n]=n?100+n:UINT32_MAX;
        std::vector<uint8_t> relocated(d.data,d.data+d.size);shoulder_pose::Relocate(relocated.data(),0x180000,d.bones,ids);CHECK(relocated==expected);
        NativeLoad(d);const auto before=guest;auto p=shoulder_pose::TurnClip(guest.data(),0x180000,d.name,d.direction);CHECK(p&&shoulder_pose::TurnOwned(guest.data(),p));
        CHECK(!std::memcmp(before.data()+0x180000,guest.data()+0x180000,d.original_size));CHECK(R<float>(p+16)==d.duration);
        for(unsigned n=0;n<d.bones;++n)CHECK(!R<uint32_t>(p+0x30+n*0x38+44)&&!R<uint32_t>(p+0x30+n*0x38+48));
        CHECK(shoulder_pose::TurnClip(guest.data(),0x180000,d.name,d.direction)==p&&allocations==1);
        W(0x180100,uint8_t(R<uint8_t>(0x180100)^1));CHECK(!shoulder_pose::TurnClip(guest.data(),0x180000,d.name,d.direction));NativeLoad(d);
        for(unsigned n=1;n<d.bones;++n)W(0x180030+n*0x38,200+n);
        CHECK(!shoulder_pose::TurnClip(guest.data(),0x180000,d.name,d.direction));auto c=Context();MinorityShoulderUnarmedWorldEnded(c,guest.data());
        CHECK(!shoulder_pose::TurnOwned(guest.data(),p));CHECK(shoulder_pose::TurnClip(guest.data(),0x180000,d.name,d.direction)==p&&allocations==1);
    }
    std::puts("PASS36 full-source turn variants: original12F7D0 relocation parity, 16KB retail comparison, zero private event pointers, immutable cache, changed dictionary rejection and safe teardown reuse");
}
void Connected(){
    for(unsigned hz:{30u,60u})for(unsigned i=0;i<36;++i){
        TurnSetup(i);const auto& d=turn_pose_data::clips[i];const bool block=i>=32;const float phase=d.duration;
        W(turn_tree+0x50,phase);heading_x=float(d.direction);heading_z=0;const auto original=guest;Pivot(block,1.f/hz);
        const auto variant=R<uint32_t>(turn_tree+0x48);CHECK(shoulder_pose::TurnOwned(guest.data(),variant));CHECK(turn_playback.direction==d.direction);
        CHECK(R<float>(turn_tree+0x50)==0&&R<float>(turn_tree+0x5c)==1&&(R<uint32_t>(turn_tree+0x60)&4)&&R<int16_t>(turn_tree+0x64)==-1);
        CHECK(trees_registered==1&&allocations==1&&!R<uint32_t>(turn_tree+0x84));
        for(unsigned frame=0;frame<unsigned((d.duration+.2f)*hz);++frame)Tick(1.f/hz);
        CHECK(R<float>(turn_tree+0x50)<d.duration);const auto clock=R<std::array<uint8_t,24>>(turn_tree+0x50);
        Pivot(block,1.f/hz);CHECK(R<uint32_t>(turn_tree+0x48)==variant&&trees_registered==1&&(clock==R<std::array<uint8_t,24>>(turn_tree+0x50)));
        heading_x=-heading_x;Pivot(block,1.f/hz);CHECK(shoulder_pose::TurnOwned(guest.data(),R<uint32_t>(turn_tree+0x48))&&R<uint32_t>(turn_tree+0x48)!=variant&&trees_registered==2);
        Stop(block);CHECK(R<uint32_t>(turn_tree+0x48)==0x180000&&R<float>(turn_tree+0x50)==phase&&R<float>(turn_tree+0x5c)==.8f&&R<uint32_t>(turn_tree+0x60)==0x200&&trees_registered==3);
        CHECK(!std::memcmp(original.data()+0x180000,guest.data()+0x180000,d.original_size));
    }
    std::puts("PASS72 original native turn→2B9C0→1354D0→131470 and clock cases: completed idle/block starts pivot, loops, no same-direction reload, reverses, restores exact original phase/rate/repeats;30/60Hz");
}
void Guards(){
    for(unsigned why=0;why<8;++why){TurnSetup(0);heading_x=1;heading_z=0;Pivot(false);CHECK(turn_playback.variant);
        switch(why){case 0:enabled=false;break;case 1:run_input_valid=false;break;case 2:heading_valid=false;break;case 3:run_held=true;break;
        case 4:W(state+0x4c,1.f);break;case 5:pending_heading=true;break;case 6:W(turn_tree+0x84,0x190000u);break;case 7:W(state+0x64,int16_t(1));break;}
        Quiet(false);CHECK(!turn_playback.variant&&R<uint32_t>(turn_tree+0x48)==0x180000&&R<float>(turn_tree+0x50)==.2f&&R<float>(turn_tree+0x5c)==.8f&&R<uint32_t>(turn_tree+0x60)==0x200);
    }
    for(unsigned why=0;why<11;++why){TurnSetup(0);heading_x=1;heading_z=0;
        switch(why){case 0:W(0x14110c,int16_t(3));break;case 1:W(0x180100,uint8_t(R<uint8_t>(0x180100)^1));break;
        case 2:W(turn_tree+0x60,0x202u);break;case 3:W(turn_tree+0x84,0x190000u);break;case 4:W(0x5110,hero+4);break;
        case 5:W(turn_tree+0x50,std::numeric_limits<float>::quiet_NaN());break;case 6:allocate=false;break;
        case 7:std::strcpy((char*)guest.data()+0x143004,"UNKNOWN");break;case 8:W(state+0x4c,1.f);break;
        case 9:pending_heading=true;break;case 10:run_input_valid=false;break;}
        Pivot(false);CHECK(!turn_playback.variant&&R<uint32_t>(turn_tree+0x48)==0x180000&&trees_registered==0);
    }
    TurnSetup(0);heading_x=1;heading_z=0;Pivot(false);const auto variant=turn_playback.variant;
    for(unsigned f=0;f<20;++f){Quiet(false);CHECK(R<uint32_t>(turn_tree+0x48)==variant);heading_x=std::sin(.3f+f*.03f);heading_z=std::cos(.3f+f*.03f);Pivot(false);}
    CHECK(trees_registered==1);Stop(false);CHECK(trees_registered==2);
    TurnSetup(0);heading_x=1;heading_z=0;Pivot(false);const auto saved=turn_playback;auto c=Context();TurnPose(c,guest.data(),hero+4,body,state,false);
    CHECK(!std::memcmp(&saved,&turn_playback,sizeof(saved)));
    // An authored same-name playback must replace the private clip even when the
    // native scripted-row early exit bypasses the normal post-turn callback.
    W(0xc80c,8u);pas_hook=false;CHECK(!NativeRequired());pas_hook=true;CHECK(NativeRequired());Playback();CHECK(R<uint32_t>(turn_tree+0x48)==0x180000);const auto playback_clock=R<std::array<uint8_t,24>>(turn_tree+0x50);
    Quiet(false);CHECK(!turn_playback.variant&&(playback_clock==R<std::array<uint8_t,24>>(turn_tree+0x50)));
    TurnSetup(0);heading_x=1;heading_z=0;Pivot(false);W(turn_tree+0x48,0x190000u);W(turn_tree+0x50,.9f);Quiet(false);
    CHECK(!turn_playback.variant&&R<uint32_t>(turn_tree+0x48)==0x190000&&R<float>(turn_tree+0x50)==.9f);
    TurnSetup(0);heading_x=1;heading_z=0;Pivot(false);W(body+0x30,2u);Quiet(false);CHECK(!turn_playback.variant&&trees_registered==1);
    TurnSetup(0);heading_x=1;heading_z=0;Pivot(false);auto reset=Context();MinorityShoulderUnarmedWorldEnded(reset,guest.data());Quiet(false);CHECK(!turn_playback.variant&&trees_registered==1);
    std::puts("PASS8 immediate eligibility restorations,11 entry exclusions, intermittent mouse gesture continuity, NPC no-clear, native same-name/script handoff, different clip/state/world teardown authority");
}
void Nicki(){
    for(const auto& d:nicki_pose_data::clips)for(bool armed:{false,true}){
        TurnSetup(0);shoulder_pose::nicki_turn_variants={};NativeLoad(d);
        std::strcpy((char*)guest.data()+0x143004,d.name);W(turn_tree+0x58,d.duration);
        W(0x14110c,int16_t(0)); // Nicki does not have John's directional family.
        W(R<uint32_t>(hero+0x13c)+4,armed?0x40000u:0u);
        heading_x=float(d.direction);heading_z=0;Pivot(false);
        const auto variant=R<uint32_t>(turn_tree+0x48);
        CHECK(variant!=0x180000&&shoulder_pose::TurnOwned(guest.data(),variant));
        CHECK(turn_playback.direction==d.direction&&trees_registered==1);
        Stop(false);CHECK(R<uint32_t>(turn_tree+0x48)==0x180000);
        auto c=Context();MinorityShoulderUnarmedWorldEnded(c,guest.data());CHECK(!shoulder_pose::TurnOwned(guest.data(),variant));
    }
    std::puts("PASS16 Nicki original idle/pivot/load/restore cases, including 21KB retail idle and native family exclusion");
}
int main(){CacheCases();Connected();Guards();Nicki();std::puts("LIMIT: name dictionary, node-wrapper creation, animation-world registration and final skin rendering are controlled; native clock/cache/constructor and quaternion turn execute unchanged.");}
