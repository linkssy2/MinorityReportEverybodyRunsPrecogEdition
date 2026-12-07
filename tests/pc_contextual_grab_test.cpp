#define MR_PC_GRAB_INTEGRATION
#include "shoulder_lock_test.cpp"
#include "../src/game/pc_crouch.cpp"

pc::GameplayActions grab_host{};
bool obstructed=false;
namespace pc {
bool WeaponWheelRequested(){return false;}
void PublishWeaponWheel(const WheelInventory&){}
 bool GameplayActionSnapshot(GameplayActions& result){result=grab_host;return input_active;} }
#include "../analysis/pc_crouch_native_fixture.inc"
#include "../analysis/pc_block_native_fixture.inc"
#include "../analysis/pc_contextual_grab_native_fixture.inc"
X86_FUNC(sub_00147B30){ctx.eax=unsigned(obstructed);ctx.esp+=4;}

void GrabSetup(){
    LockSetup();LoadGrabConstants();action_edges={};grab_diagnostic={};shoulder_lock::grab_query={};grab_host={};grab_host.epoch=input_epoch;obstructed=false;
    deep_lock_candidates=true;W(controller+0x44,1u);W(0x2e1698,0x24000u);
    W(0x2df858,0x2c000u);W(0x2c000,3u);W(0x2c010,0x2c100u);W(0x2c10c,3u);
    for(unsigned i=0;i<16;++i)W(0xc010+i*4,presets[0][i]);
    W(0x2a028,2u);W(hero,0x2d000u);W(0x2d188,0x123456u);Frame();Update();
    W(0x50114,0x26004u);W<uint16_t>(0x50108,1);W(0x26004,0u);
}
uint32_t GrabEnemy(uint16_t slot,uint32_t native_state,float health=100.f,uint32_t flags=0,float yaw=0,float distance=1.f){
    const auto entity=Enemy(slot,yaw,distance),target_body=R<uint32_t>(entity+0x130),target_controller=0x78000u+slot*0x100;
    W(target_body+0x30,native_state);W(target_body+0x80,0x7c000u+slot*0x100);W(entity+0x154,health);
    W(entity+0x13c,target_controller);W(target_controller+4,flags);W(target_controller,0x2d200u);W(0x2d210,0x123457u);return entity;
}
void GrabInput(bool held,uint32_t physical=0){
    grab_host.grab=held;W(0xc000,physical);W(0xc008,physical);W(0xc100,0u);W(0xc104,0u);
    auto c=Context();c.ecx=0xc000;W(c.esp,0xf00du);sub_00050060(c,guest.data());CHECK(c.esp==0x18004);
}
X86Context GrabContext(){
    auto c=Context();c.esi=hero;c.ebp=controller;c.edi=0x2b100;
    W(c.esp+0x14,0xc000u);W(c.esp+0x18,0u);W(c.esp+0x60,0x2b000u);return c;
}
uint32_t GrabRequest(){
    const auto owner_before=shoulder_lock::owner;const auto goal=Goal();const auto snapshots=lock_snapshot_calls;
    auto c=GrabContext();NativeBlockDecision(c,guest.data());CHECK(c.top==0&&c.fcw==0x27f);
    CHECK(!std::memcmp(&owner_before,&shoulder_lock::owner,sizeof(owner_before))&&Goal()==goal&&snapshots==lock_snapshot_calls);
    CHECK(!shoulder_lock::grab_query.base&&!MinorityShoulderLockQuery(guest.data())&&!MinorityShoulderLockQuery(nullptr));
    return R<uint32_t>(0x2600c)==0x12?R<uint32_t>(0x26014):0;
}
void EligibleCases(){
    for(unsigned variant=0;variant<5;++variant){
        GrabSetup();const auto e=GrabEnemy(2,variant==0?0x16:variant==1?0xc:0,variant==2||variant==4?0.f:100.f,variant==3?0x4000000u:0u);
        if(variant==4)W(e+0x144,0xc800000u); // Registered frozen corpse remains native wake eligible.
        uint32_t resolved=0;CHECK(shoulder_lock::GrabEligible(guest.data(),hero,R<uint32_t>(e+0x134),resolved));
        GrabInput(true);const auto requested=GrabRequest();std::printf("variant=%u requested=%x expected=%x query_refresh=%u eligibility_calls=%u type=%u held=%x pressed=%x\n",variant,requested,R<uint32_t>(e+0x134),lock_origin_refreshes,eligible_calls,R<uint32_t>(0x2600c),R<uint32_t>(0xc0fc),R<uint32_t>(0xc100));CHECK(requested==R<uint32_t>(e+0x134));
        const auto queries=lock_origin_refreshes;GrabInput(true);CHECK(GrabRequest()==R<uint32_t>(e+0x134)&&lock_origin_refreshes==queries);
    }
    // BBFF9 accepts death body state8; BC0CD waits settled20, then11910
    // registers corpse04000000 without replacing body+30. Frozen adds08000000.
    for(bool frozen:{false,true}){
        GrabSetup();const auto e=GrabEnemy(2,8,0.f);W(e+0x144,frozen?0x0c800000u:0x04800000u);
        W(R<uint32_t>(e+0x130)+0x130,0x20u);GrabInput(true);CHECK(GrabRequest()==R<uint32_t>(e+0x134));
    }
    // EE380 is the native state1E/substate3 exclusion, not a dead-health filter.
    for(unsigned substate:{2u,3u}){
        GrabSetup();const auto e=GrabEnemy(2,0x1e,0.f);W(R<uint32_t>(e+0x130)+0xac,0x7f000u);W(0x7f008,substate);
        GrabInput(true);CHECK(GrabRequest()==(substate==3?0:R<uint32_t>(e+0x134)));
    }
    GrabSetup();GrabEnemy(2,0);GrabInput(true);CHECK(!GrabRequest()&&R<uint32_t>(0x2600c)!=0x12);
    GrabSetup();GrabEnemy(2,0x16);obstructed=true;GrabInput(true);CHECK(!GrabRequest()&&R<uint32_t>(0x2600c)==0x12);
    for(float distance:{3.999f,4.f,4.001f}){
        GrabSetup();const auto e=GrabEnemy(2,0x16,100,0,0,distance);GrabInput(true);CHECK(GrabRequest()==(distance<4?R<uint32_t>(e+0x134):0));
    }
    GrabSetup();GrabEnemy(2,0x16,100,0,3.14159265f);GrabInput(true);CHECK(!GrabRequest());
}
void LockPriority(){
    GrabSetup();const auto chosen=GrabEnemy(2,0x16,100,0,0,2.f);Press();CHECK(Locked()==R<uint32_t>(chosen+0x134));
    GrabEnemy(3,0x16,100,0,0,.7f);GrabInput(true);CHECK(GrabRequest()==R<uint32_t>(chosen+0x134));
    GrabSetup();const auto ineligible=GrabEnemy(2,0);Press();CHECK(Locked()==R<uint32_t>(ineligible+0x134));
    const auto dead=GrabEnemy(3,0,0,0,.2f,1.f);GrabInput(true);CHECK(GrabRequest()==R<uint32_t>(dead+0x134));
    CHECK(Locked()==R<uint32_t>(ineligible+0x134));
}
void QueryGuards(){
    for(unsigned variant=0;variant<9;++variant){
        GrabSetup();const auto e=GrabEnemy(2,0x16);GrabInput(true);
        if(variant==0)enabled=false;if(variant==1)camera_active=false;if(variant==2)input_active=false;
        if(variant==3)++grab_host.epoch;if(variant==4)W(registry+0xb4,2u);
        if(variant==5)W(R<uint32_t>(e+0x130)+0x30,0x13u);
        if(variant==6){W(e+0xc,0x2e000u);W(0x2e008,hero);}
        if(variant==7)W(0xc10c,8u);if(variant==8)W(e+0x154,std::numeric_limits<float>::quiet_NaN());
        CHECK(!GrabRequest());
    }
    GrabSetup();GrabEnemy(2,0x16);GrabInput(true,1u<<presets[0][3]);const auto queries=lock_origin_refreshes;
    CHECK(!GrabRequest()&&lock_origin_refreshes==queries); // Physical source keeps native shared route.
    GrabSetup();const auto e=GrabEnemy(2,0x16);GrabInput(true);auto c=GrabContext();c.eax=1;MinorityPcBlockPress(c,guest.data());
    const auto cpu=c;std::array<uint8_t,0x2000> scratch{};std::memcpy(scratch.data(),guest.data()+c.esp-scratch.size(),scratch.size());
    CHECK(MinorityPcGrabTarget(c,guest.data()));auto expected=cpu;expected.ebx=R<uint32_t>(e+0x134);
    CHECK(!std::memcmp(&expected,&c,sizeof(c))&&!std::memcmp(scratch.data(),guest.data()+c.esp-scratch.size(),scratch.size()));
    const auto count=lock_origin_refreshes;CHECK(!MinorityPcGrabTarget(c,guest.data())&&lock_origin_refreshes==count);
    // Original35E00, immediately after5832B, rejects a generation changed after selection.
    W(registry+0xb4,2u);c=Context();c.ecx=controller;W(c.esp,0x5447au);W(c.esp+4,hero);
    action_edges.decision_stack=c.esp+8;sub_00058310(c,guest.data());CHECK(R<uint32_t>(0x2600c)==0x12&&!R<uint32_t>(0x26014));
    // No match and unavailable scratch both restore caller/lock/input ownership.
    for(unsigned variant=0;variant<3;++variant){
        GrabSetup();if(variant)GrabEnemy(2,0x16);if(variant==1)denied=0x16000;
        c=Context();const auto before=c;const auto memory=guest;const auto owner_before=shoulder_lock::owner;
        uint32_t selected=99;CHECK(!MinorityShoulderGrabTarget(c,variant==2?nullptr:guest.data(),hero,controller,input_epoch,selected)&&!selected);
        CHECK(!std::memcmp(&before,&c,sizeof(c))&&!std::memcmp(&owner_before,&shoulder_lock::owner,sizeof(owner_before)));
        CHECK(!std::memcmp(memory.data()+0x16000,guest.data()+0x16000,0x2000)&&!shoulder_lock::grab_query.base);
    }
}
int main(){EligibleCases();LockPriority();QueryGuards();std::puts("PASS original50060->54040->5A3F0->58310 contextual grab; dead/frozen/downed/flag1A eligibility, native cone/range/obstruction, held/source/owner guards, lock and scratch isolation, stale generation; native carry lifecycle is separate fixture");}
