#define MR_SHOULDER_LOCK_INTEGRATION
#define main ShoulderCombatRegressionMain
#include "shoulder_combat_test.cpp"
#undef main
#include "../src/game/shoulder_lock.cpp"

uint64_t lock_press=0;
unsigned visibility_calls=0;
unsigned lock_snapshot_calls=0;
namespace pc {
bool LockOnSnapshot(uint64_t& serial,uint64_t& epoch){++lock_snapshot_calls;serial=lock_press;epoch=input_epoch;return input_active;}
}
bool MinorityShoulderLockVisible(X86Context&,uint8_t*,uint32_t h,uint32_t target){CHECK(h==hero);++visibility_calls;return !R<uint32_t>(target+0x15c);}
#include "../analysis/shoulder_lock_native_fixture.inc"
X86_FUNC(sub_000C48C0){ctx.eax=0x60000;ctx.esp+=16;} // Native target-region lookup boundary.
#ifndef MR_PC_GRAB_INTEGRATION
X86_FUNC(sub_001171F0){ctx.eax=0;ctx.esp+=8;}
#endif
X86_FUNC(sub_000E5E20){CHECK(false);} // Alert state is absent in these controlled target-lifecycle cases.

void LockSetup(){
    Setup();shoulder_lock::owner={};shoulder_lock::melee_query=false;lock_press=0;lock_distance_hook=lock_membership_hook=true;deep_lock_candidates=false;visibility_calls=lock_origin_refreshes=0;
    W(0xc0fc,0u);W(0xc100,0u);
    W(controller+4,0u);W(controller+0x14,controller+0x18);W(controller+0x18,0u);W(controller+0x1c,controller+0x14);
    W(0x2e195c,0x52000u);W(0x52000,0x52020u);W(0x52004,0x52024u);W(0x52020,0x52100u);
    W(0x52100,0x38u);W(0x5210c,0x56000u);W(0x52110,0x57000u);W(0x52114,0x56004u);W<uint16_t>(0x52108,16);
    for(unsigned i=0;i<16;++i)W(0x56004+i*0x40,i==15?0u:0x56044+i*0x40);
    W(0x28c6b4,0.f);W(0x285f68,-1.f);
}
uint32_t Enemy(uint16_t slot,float yaw=0,float distance=2.f){
    const auto e=Candidate(slot,yaw,distance);W(e+0x130,0x70000u+slot*0x100);W(e+0x154,100.f);return e;
}
void Frame(){auto c=Context();c.ebp=controller;c.esi=hero;const auto cpu=c,before=Context();(void)before;const auto memory=guest;MinorityShoulderLockFrame(c,guest.data());CHECK(guest==memory&&!std::memcmp(&c,&cpu,sizeof(c)));}
void Update(){
    auto c=Context();c.ecx=controller;W(c.esp,0xf00du);W(c.esp+4,hero);W(c.esp+8,0x27000u);W(0x27000,Vec3{0,0,1});
    sub_0005A860(c,guest.data());CHECK(c.esp==0x1800c&&c.top==0);
}
uint32_t Goal(){auto c=Context();c.ecx=controller+4;W(c.esp,0xf00du);W(c.esp+4,0u);sub_000F7BA0(c,guest.data());CHECK(c.esp==0x18008);return c.eax;}
uint32_t Locked(){uint32_t h=0;return MinorityShoulderLockTarget(guest.data(),hero,h)?h:0;}
void Press(){++lock_press;Frame();Update();}
void Lifecycle(){
    LockSetup();const auto first=Enemy(2,.3f,1.7f),second=Enemy(3,-.4f,2.2f);const auto h=R<uint32_t>(first+0x134);
    Frame();Update();CHECK(!Locked()&&!Goal()&&eligible_calls==0);CHECK(Command(h,1)==0);
    Press();CHECK(Locked()==h);const auto goal=Goal();CHECK(goal&&R<uint32_t>(goal+0x10)==h);CHECK(eligible_calls==2);
    CHECK(R<uint32_t>(goal)==0x28c6e0&&R<uint32_t>(goal+0xc)==0);
    CHECK(Command(R<uint32_t>(second+0x134),1)==h); // Explicit selection overrides native nearest.
    Identity(first,{1,0,1});Identity(second,{0,0,.2f});Frame();Update();
    CHECK(Locked()==h&&Goal()==goal&&eligible_calls==2);
    CHECK(Near(R<Vec3>(goal+0x14).x,1)&&Near(R<Vec3>(goal+0x14).z,1));
    float x=0,z=0;CHECK(MinorityShoulderLockHeading(guest.data(),hero,x,z));CHECK(Near(x,.70710678f)&&Near(z,.70710678f));
    // Movement's actual production hook adopts the selected enemy only below Run/pending priority.
    auto c=Context();c.ebp=hero;c.esi=state;W(c.esp+0x30,body);W(c.esp+0x34,1.f/60);W(state+0x3c,Vec3{});
    MinorityShoulderLocomotionFacing(c,guest.data());CHECK(Near(R<Vec3>(state+0x3c).x,.70710678f));
    Press();CHECK(!Locked()&&!Goal()&&eligible_calls==2);CHECK(Command(h,1)==0);
    Frame();Update();CHECK(!Locked()&&!Goal()&&eligible_calls==2);
    // Two presses between native updates cancel each other; held input cannot repeat-toggle.
    lock_press+=2;Frame();Update();CHECK(!Locked()&&eligible_calls==2);
    Press();CHECK(Locked()==R<uint32_t>(second+0x134));const auto count=eligible_calls;
    for(unsigned i=0;i<3;++i){Frame();Update();CHECK(Locked()!=0&&eligible_calls==count);}
}
void CandidateChecks(){
    LockSetup();const auto side=Enemy(2,1.5f,.5f);Enemy(3,0,2.f);Frame();Press();CHECK(Locked()==R<uint32_t>(side+0x134)&&Goal());
    LockSetup();Enemy(2,0,4.1f);Frame();Press();CHECK(!Locked()&&!Goal());
    LockSetup();const auto dead=Enemy(2,0,.5f);W(dead+0x154,0.f);const auto living=Enemy(3,.3f);Frame();Press();CHECK(Locked()==R<uint32_t>(living+0x134));
    LockSetup();const auto wrong=Enemy(2,0,.5f);W(wrong+0x150,1u);const auto valid=Enemy(3,.2f);Frame();Press();CHECK(Locked()==R<uint32_t>(valid+0x134));
    LockSetup();const auto excluded=Enemy(2,0,.5f);W(excluded+0x158,1u);const auto valid2=Enemy(3,.2f);Frame();Press();CHECK(Locked()==R<uint32_t>(valid2+0x134));
    LockSetup();Enemy(2);lock_press=5;Frame();Update();CHECK(!Locked()&&eligible_calls==0); // New owner primes stale input.
    LockSetup();Enemy(2);W(controller+4,0x40000u);Frame();Press();CHECK(!Locked()&&!Goal());
}
void ArmedFreeAim(){
    LockSetup();const auto enemy=Enemy(2);const auto handle=R<uint32_t>(enemy+0x134);
    Frame();Press();CHECK(Locked()==handle);
    W(controller+4,0x40000u);
    CHECK(!Locked()); // Drawing clears a retained lock even before the next input frame.
    MinorityLockView view{};CHECK(MinorityShoulderLockView(guest.data(),hero,controller,view));
    CHECK(view.mode==MinorityLockMode::Free&&!view.target);
    MinorityShoulderLockCommit(guest.data(),hero,handle);CHECK(!Locked());
    for(int i=0;i<3;++i){Press();CHECK(!Locked()&&!Goal());}
    ++lock_press;CHECK(!Locked()); // A getter also consumes armed input before holstering.
    W(controller+4,0u);Frame();Update();CHECK(!Locked()&&!Goal());
    Press();CHECK(Locked()==handle);
    W(controller+4,0x40000u);enabled=false;
    CHECK(!MinorityShoulderLockView(guest.data(),hero,controller,view));
    enabled=true;
}
void Invalidations(){
    for(unsigned mode=0;mode<8;++mode){
        LockSetup();const auto target=Enemy(2);Frame();Press();CHECK(Locked()!=0);
        if(mode==0)W(target+0x154,0.f);
        if(mode==1)W(target+0x144,0x8800000u);
        if(mode==2)W(registry+0xa4+16,2u);
        if(mode==3)input_active=false;
        if(mode==4)++input_epoch;
        if(mode==5)W(target+0x154,std::numeric_limits<float>::quiet_NaN());
        if(mode==6)W(target+0x144,0u);
        if(mode==7)W(target+0x130,0u);
        Frame();Update();CHECK(!Locked()&&!Goal());
        input_active=true;Frame();Update();CHECK(!Locked()); // No automatic replacement after loss.
    }
    for(unsigned mode=0;mode<5;++mode){
        LockSetup();Enemy(2);Frame();Press();CHECK(Locked()!=0);
        if(mode==0)enabled=false;if(mode==1)camera_active=false;
        if(mode==2){W(hero+0xc,0x28000u);W(0x28008,0x29000u);}
        if(mode==3){W(body+0xf8,0x29000u);W(0x2900c,8u);}
        if(mode==4)W(0x5110,0x7000u);
        Frame();CHECK(!Locked());
    }
    LockSetup();Enemy(2);Frame();Press();const auto selected=Locked();
    auto npc=Context();npc.esi=0x36000;npc.ebp=0x37000;MinorityShoulderLockFrame(npc,guest.data());CHECK(Locked()==selected);
}
void Nearest(){
    for(float yaw:{-3.14159265f,-2.f,-1.f,0.f,1.f,2.f,3.14159265f}){
        LockSetup();const auto near=Enemy(2,yaw,1.f);Enemy(3,0,2.f);Frame();Press();CHECK(Locked()==R<uint32_t>(near+0x134));
        LockSetup();Enemy(3,0,2.f);const auto reversed=Enemy(2,yaw,1.f);Frame();Press();CHECK(Locked()==R<uint32_t>(reversed+0x134));
    }
    // Distance is three-dimensional, as in the original range gate.
    LockSetup();const auto high=Enemy(2,0,.1f),level=Enemy(3,2.f,1.5f);W(high+0x48,3.f);Frame();Press();CHECK(Locked()==R<uint32_t>(level+0x134));
    // Original class weighting penalizes this nearer candidate by 0.2. Only the
    // scoped final-distance hook removes that weighting; eligibility still runs.
    for(bool score:{false,true}){
        LockSetup();lock_distance_hook=score;const auto near=Enemy(2,0,1.f),far=Enemy(3,0,1.001f);
        W(near+0x140,0x28000u);W(far+0x140,0x28100u);W(0x28008,0u);W(0x28108,1u);
        Frame();Press();std::printf("distance-score=%u selected=%x near=%x far=%x\n",unsigned(score),Locked(),R<uint32_t>(near+0x134),R<uint32_t>(far+0x134));
        CHECK(Locked()==R<uint32_t>((score?near:far)+0x134));
    }
    for(bool score:{false,true}){
        LockSetup();const auto far=Enemy(3,0,2.f);Frame();Press();CHECK(Locked()==R<uint32_t>(far+0x134));
        Press();const auto near=Enemy(2,2.f,1.f);W(controller+4,R<uint32_t>(controller+4)|1u);lock_distance_hook=score;
        Press();CHECK(Locked()==R<uint32_t>(near+0x134)); // Private query has no stale current-target bonus, even without final-score replacement.
    }
    // The new seam edits only ST0, and is inert outside the scoped query.
    LockSetup();const auto enemy=Enemy(2);Frame();++lock_press;Frame();auto c=Context();c.ebp=hero;c.esi=enemy;c.top=3;c.st[3]=99;
    W(c.esp+0x14,2.f);auto expected=c;const auto bytes=guest;MinorityShoulderLockDistance(c,guest.data());CHECK(!std::memcmp(&c,&expected,sizeof(c))&&guest==bytes);
    shoulder_lock::melee_query=true;MinorityShoulderLockDistance(c,guest.data());expected.st[3]=1./3;CHECK(!std::memcmp(&c,&expected,sizeof(c))&&guest==bytes);shoulder_lock::melee_query=false;
}
void BehindPreparation(){
    LockSetup();const auto behind=Enemy(2,3.14159265f,1.f);Frame();Press();CHECK(Locked()==R<uint32_t>(behind+0x134));
    W(0xc0fc,0x20u);Command(Locked(),1);Queue();CHECK(Transition()==UINT32_MAX&&pending.base);ClearQueue();W(0xc0fc,0u);
    unsigned frames=0;
    while(pending.base&&frames++<40){
        W(0x2f0360,1000u+frames*16);Prepare();if(!pending.base)break;
        const auto before=R<Vec3>(hero+0x34);NativePreparationStep();const auto after=R<Vec3>(hero+0x34);
        const float angle=std::atan2(before.z*after.x-before.x*after.z,before.x*after.x+before.z*after.z);
        CHECK(std::abs(angle)<=7.f/60.f+.0001f);
    }
    CHECK(frames>=24&&frames<=27&&!pending.base&&Transition()==0x15);CHECK(R<uint32_t>(0x26014)==Locked());ClearQueue();
}
void ScratchAndNegative(){
    LockSetup();Enemy(2);Frame();++lock_press;Frame();
    auto c=Context();c.ecx=controller;W(c.esp+0x28,hero);W(c.esp+0x10,controller);
    std::array<uint8_t,0x2000> scratch{};std::memcpy(scratch.data(),guest.data()+c.esp-scratch.size(),scratch.size());
    auto cpu=c;CHECK(MinorityShoulderLockMelee(c,guest.data()));cpu.eax=c.eax;
    CHECK(!std::memcmp(&cpu,&c,sizeof(c))&&!std::memcmp(scratch.data(),guest.data()+c.esp-scratch.size(),scratch.size()));
    CHECK(c.eax!=0);
    LockSetup();Enemy(2);Frame();W(controller+4,0x20u);native_hooks=false;Update();CHECK(Goal()!=0&&eligible_calls==1);
    LockSetup();Enemy(2);Frame();W(controller+4,0x20u);Update();CHECK(!Goal()&&eligible_calls==0);
}
void OriginalCloseCandidates(){
    auto membership=[](uint16_t slot){
        deep_lock_candidates=true;W(controller+0x44,1u);W(0x2e1698,0x24000u);
        W(0x24080+4*(slot/32),uint32_t(1)<<(slot%32));
    };
    for(float distance:{0.f,.01f,.1f,.5f,.7f,1.f,3.999f,4.f,4.001f}){
        LockSetup();const auto e=Enemy(2,0,distance);membership(2);Frame();Press();
        std::printf("native-close distance=%.4f selected=%x expected=%x\n",distance,Locked(),distance<4?R<uint32_t>(e+0x134):0);
        CHECK(Locked()==(distance<4?R<uint32_t>(e+0x134):0));
    }
    // The original bit iterator crosses words and permits the final registry slot.
    // Candidate() allocates by slot, so retain slot2's entity and register it at each tested slot.
    for(uint16_t slot:{uint16_t(0),uint16_t(31),uint16_t(32),uint16_t(511),uint16_t(1023)}){
        LockSetup();const auto e=Enemy(2,0,.7f);const auto h=Register(e,slot);membership(slot);Frame();Press();CHECK(Locked()==h);
    }
    for(bool override_membership:{false,true}){
        LockSetup();const auto e=Enemy(2,0,.7f);membership(3);lock_membership_hook=override_membership;Frame();Press();
        CHECK(Locked()==(override_membership?R<uint32_t>(e+0x134):0)); // Empty automatic cache reproduces old missed lock.
    }
    for(uint32_t index=0;index<48;++index){
        LockSetup();const auto e=Enemy(2,0,.7f);W(R<uint32_t>(e+0x130)+0x30,index);membership(2);Frame();Press();
        std::printf("native-state index=%u selected=%x\n",index,Locked());
        CHECK(Locked()==(index<46?R<uint32_t>(e+0x134):0));
        if(index<46){W(R<uint32_t>(e+0x130)+0x30,(index+1)%46);Frame();Update();CHECK(Locked()==R<uint32_t>(e+0x134));}
    }
    LockSetup();const auto sentinel=Enemy(2,0,.7f);W(R<uint32_t>(sentinel+0x130)+0x30,UINT32_MAX);membership(2);Frame();Press();CHECK(!Locked());
    for(uint32_t mode:{0u,2u,3u,4u}){
        LockSetup();const auto e=Enemy(2,0,.7f),eb=R<uint32_t>(e+0x130);W(eb+0x30,30u);W(eb+0xac,0x78000u);W(0x78008,mode);
        membership(2);Frame();Press();CHECK(Locked()==(mode==3?0:R<uint32_t>(e+0x134)));
    }
    std::puts("PASS original E5250/ECA90 lookup, 27710 bit iterator, EE380 exclusion; private manual membership, empty-cache negative control, zero/near/range boundary and all46 state slots");
}
void ManualMembership(){
    LockSetup();deep_lock_candidates=true;W(0x2e1698,0x24000u);Identity(hero,{5,0,8});
    const auto offset=Enemy(2);Identity(offset,{5,0,8.7f});W(hero+0xc,0x7a000u);W(hero+0x64,uint8_t(0));
    Frame();Press();CHECK(Locked()==R<uint32_t>(offset+0x134)&&lock_origin_refreshes==1&&R<uint8_t>(hero+0x64)==1);
    // Shoulder ownership excludes a separate hero world-matrix cache; do not
    // fabricate that unsupported case as a valid manual-lock owner.
    LockSetup();Enemy(2);W(hero+0x54,0x79000u);W(0x79030,Vec3{0,0,20});W(hero+0xc,0x7a000u);
    Frame();++lock_press;Frame();CHECK(!Locked()&&!lock_origin_refreshes);
    // Original35C20 refreshes a detached cached world matrix from local pose
    // during the selector's first pass. Registry enumeration must not reject
    // using that stale pre-query distance.
    LockSetup();deep_lock_candidates=true;W(0x2e1698,0x24000u);const auto dirty=Enemy(2,0,.7f);
    W(dirty+0x54,0x79000u);W(0x79030,Vec3{0,0,20});W(dirty+0xc,0x7a000u);W(dirty+0x64,uint8_t(0));
    Frame();Press();CHECK(Locked()==R<uint32_t>(dirty+0x134)&&Near(R<Vec3>(0x79030).z,.7f));
    for(float distance:{4.5f,5.001f,24.f}){
        LockSetup();deep_lock_candidates=true;W(0x2e1698,0x24000u);Enemy(2,0,distance);Frame();Press();
        CHECK(!Locked()&&visibility_calls==(distance<=5?1u:0u));
    }
    for(uint32_t cached_slot:{0u,1u,UINT32_MAX}){
        LockSetup();deep_lock_candidates=true;W(0x2e1698,0x24000u);W(controller+0x44,cached_slot);
        const auto near=Enemy(2,3.14159265f,.7f),far=Enemy(3,0,2.f);W(near+0x15c,1u);
        const auto cache=R<std::array<uint8_t,256>>(0x24000);
        Frame();Press();CHECK(Locked()==R<uint32_t>(far+0x134)&&visibility_calls==2);
        CHECK((R<std::array<uint8_t,256>>(0x24000)==cache&&R<uint32_t>(controller+0x44)==cached_slot));
        Press();CHECK(!Locked());
        W(far+0x154,0.f);Press();CHECK(!Locked());
        W(near+0x15c,0u);Press();CHECK(Locked()==R<uint32_t>(near+0x134));W(near+0x154,0.f);Frame();CHECK(!Locked());
    }
    LockSetup();deep_lock_candidates=true;W(0x2e1698,0x24000u);Enemy(2,0,.7f);W(registry+0xa4+16,2u);Frame();Press();CHECK(!Locked()&&visibility_calls==0);
    LockSetup();deep_lock_candidates=true;W(0x2e1698,0x24000u);Enemy(2);Frame();Press();CHECK(Locked());input_active=false;Frame();CHECK(!Locked());
    auto c=Context();c.eax=123;c.ebp=hero;c.esi=controller;const auto before=c;const auto bytes=guest;MinorityShoulderLockMembership(c,guest.data());CHECK(!std::memcmp(&c,&before,sizeof(c))&&guest==bytes);
    std::puts("PASS absent/-1 automatic sensor cache, all-direction closest visible enemy, unchanged cache, stale/dead rejection, explicit release, failed-query and focus-loss behavior");
}
void CandidateDiagnostics(){
    if(!shoulder_lock::TraceEnabled())return;
    LockSetup();const auto e=Enemy(2,0,.7f);Frame();++lock_press;Frame();
    auto c=Context();c.ebp=hero;c.esi=e;const auto cpu=c;const auto bytes=guest;
    shoulder_lock::melee_query=true;shoulder_lock::candidate_rows=0;const auto before=lock_candidate_logs;
    for(unsigned i=0;i<50;++i)CHECK(!MinorityShoulderLockCandidate(c,guest.data()));
    CHECK(lock_candidate_logs-before<=32&&!std::memcmp(&c,&cpu,sizeof(c))&&guest==bytes);
    for(unsigned query=0;query<20;++query){shoulder_lock::candidate_rows=0;for(unsigned i=0;i<50;++i)CHECK(!MinorityShoulderLockCandidate(c,guest.data()));}
    CHECK(lock_candidate_logs==256&&!std::memcmp(&c,&cpu,sizeof(c))&&guest==bytes);shoulder_lock::melee_query=false;
    std::puts("PASS enabled diagnostics preserve CPU/guest bytes and obey32/query +256/session candidate budgets");
}
void ViewGapDiagnostics(){
    LockSetup();Enemy(2);Frame();Press();const auto target=Locked();CHECK(target);
    shoulder_lock::view_gap={};lock_view_logs.clear();
    W(0x2dbd1c,0x29000u);W(0x29000,0x286f10u);W(0x29330,6u);W(0x29338,4u);W(0x292cc,0x800u);
    W(0x2df858,0x2a000u);W(0x2a000,3u);W(0x2a010,0x2b000u);W(0x2b000,0x2896e4u);W(0x2b00c,3u);
    camera_active=false;
    auto observe=[&](bool expected){
        const auto bytes=guest;const auto before=shoulder_lock::owner;const auto cpu=Context();auto c=cpu;
        const auto queries=lock_heading_queries,snapshots=lock_snapshot_calls;
        uint32_t handle=123;CHECK(MinorityShoulderLockTarget(guest.data(),hero,handle)==expected);
        CHECK(handle==(expected?target:0)&&guest==bytes&&!std::memcmp(&before,&shoulder_lock::owner,sizeof(before))&&!std::memcmp(&c,&cpu,sizeof(c)));
        CHECK(lock_heading_queries-queries==(R<uint32_t>(body+0xf8)?0u:1u));
        CHECK(lock_snapshot_calls-snapshots==(expected?1u:0u));
    };
    if(!shoulder_lock::TraceEnabled()){
        MinorityLockView view{};const auto start=lock_page_queries;
        CHECK(!MinorityShoulderLockView(guest.data(),hero,controller,view));const auto native_reads=lock_page_queries-start;
        const auto before=lock_page_queries;observe(false);CHECK(lock_page_queries-before==native_reads);
        camera_active=true;observe(true);CHECK(lock_view_logs.empty()&&!shoulder_lock::view_gap.rows);
        std::puts("PASS disabled getter diagnostics add no reads, view/input queries, target changes or guest/CPU changes");return;
    }
    observe(false);CHECK(lock_view_logs.size()==1&&lock_view_logs.back().find("state=unavailable")!=std::string::npos);
    CHECK(lock_view_logs.back().find("requested=6 mode=4")!=std::string::npos&&lock_view_logs.back().find("flow_state=3")!=std::string::npos);
    for(unsigned i=0;i<100;++i)observe(false);CHECK(lock_view_logs.size()==1);
    // The periodic sample is deterministic without sleeping or changing a native clock.
    shoulder_lock::view_gap.next={};observe(false);CHECK(lock_view_logs.size()==2);
    W(0x29338,2u);observe(false);CHECK(lock_view_logs.size()==3);
    camera_active=true;observe(true);CHECK(lock_view_logs.size()==4&&lock_view_logs.back().find("state=restored")!=std::string::npos);
    observe(true);CHECK(lock_view_logs.size()==4);
    // Invalid/overflowing pointers remain read-only and are identified by the read-validity mask.
    W(body+0xf8,0xfffffffcu);observe(false);CHECK(lock_view_logs.size()==5&&lock_view_logs.back().find("action=FFFFFFFC action_flags=00000000")!=std::string::npos);
    W(body+0xf8,0x2c000u);W(0x2c00c,8u);observe(false);CHECK(lock_view_logs.size()==6&&lock_view_logs.back().find("action_flags=00000008")!=std::string::npos);
    W(hero+0xc,0xfffffffcu);observe(false);CHECK(lock_view_logs.size()==7&&lock_view_logs.back().find("link=FFFFFFFC parent=00000000")!=std::string::npos);
    // An NPC query cannot consume or clear the player's failure/recovery history.
    const auto rows=lock_view_logs.size();uint32_t handle=1;CHECK(!MinorityShoulderLockTarget(guest.data(),0x36000,handle));CHECK(lock_view_logs.size()==rows&&shoulder_lock::view_gap.failed);
    W(hero+0xc,0u);W(body+0xf8,0u);observe(true);CHECK(lock_view_logs.back().find("state=restored")!=std::string::npos);
    camera_active=false;
    for(unsigned i=0;i<200;++i){W(0x29338,i);observe(false);}
    CHECK(lock_view_logs.size()==96&&shoulder_lock::view_gap.rows==96);
    camera_active=true;observe(true);CHECK(lock_view_logs.size()==96);
    std::puts("PASS getter failure/recovery fields, cached epoch, changed-state/one-second sampling, invalid pointers, NPC isolation, 96-row cap and unchanged guest/CPU/input/view calls");
}
#ifndef MR_PC_GRAB_INTEGRATION
int main(){Lifecycle();CandidateChecks();ArmedFreeAim();Invalidations();Nearest();BehindPreparation();ScratchAndNegative();OriginalCloseCandidates();ManualMembership();CandidateDiagnostics();ViewGapDiagnostics();
    std::puts("PASS actual native melee eligibility/range/nearest-distance/goal allocation-refresh-clear; behind/side/reversed-order/vertical distance, omitted-score class-bias control, explicit toggle/free attacks, retained target, dead/eligibility rejection, input/owner invalidation, armed-positive scope, movement facing, scratch and omitted-hook negative control");}
#endif
