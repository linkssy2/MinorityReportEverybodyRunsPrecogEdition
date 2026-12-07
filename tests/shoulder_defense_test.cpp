#define MR_SHOULDER_TEST_NO_MAIN
#define MR_SHOULDER_DEFENSE_TEST
#include "shoulder_movement_test.cpp"
bool defense_hooks=true;
// Reload accounting is outside this movement fixture.
void MinorityWeaponReloadAccepted(X86Context&,uint8_t*){}
#include "../analysis/shoulder_defense_native_fixture.inc"
X86_FUNC(sub_0010C340){ctx.eax=UINT32_MAX;ctx.esp+=16;}
X86_FUNC(sub_0010BB30){ctx.esp+=16;}
X86_FUNC(sub_0001D300){CHECK(false);}
X86_FUNC(sub_0001D440){CHECK(false);}
X86_FUNC(sub_000C3D30){CHECK(false);}
constexpr uint32_t registry=0x110000,target=0x120000;
void Registered(){W(0x2db9f8,registry);W(registry+0xa0,hero);W(registry+0xa4,1u);W(hero+0x134,0x2000u);}
void CrouchSetup(){
    Setup();Registered();W(state+8,0x200eu);W(body+0x130,0x10u);W(0xc404,0x40000u);
    W(body,0xd004u);W(body+4,0u);W(body+0xc,1u);W(0xd004,body+4);W(0xd00c,0u);W(0xd010,3u);
}
void BlockSetup(){
    Setup();Registered();defense_hooks=true;W(body+0x30,0x24u);W(body+0xc4,state);
    W(state,0x28c920u);W(state+4,0x24u);W(state+8,0u);W(state+0xc,4u);
    W(state+0x14,0x2008u);W(registry+0xa8,target);W(registry+0xac,1u);W(target+0x134,0x2008u);
    W(target+0x54,target+0x14);W(target+0x14,1.f);W(target+0x28,1.f);W(target+0x3c,1.f);W(target+0x50,1.f);
    W(target+0x44,MoveVector{-1,0,0});W(0x286e5c,.1f);W(0x2df818,0u);
}
X86Context BlockContext(){auto c=Context();W(stack+4,state);W(stack+0x30,hero);W(stack+0x34,body);W(stack+0x38,1.f/60);return c;}
void BlockUpdate(float dt){
    auto c=Context();c.ecx=state;c.ebx=0x12345;c.esi=0x23456;c.edi=0x34567;c.ebp=0x45678;
    PushF(c,dt);Push(c,body);Push(c,hero);Push(c,0xf00d);sub_0010C4C0(c,guest.data());
    CHECK(c.esp==stack&&c.top==0&&c.fcw==0x27f&&c.eax==0x24&&c.ebx==0x12345&&c.esi==0x23456&&c.edi==0x34567&&c.ebp==0x45678);
}
void CrouchCases(){
    unsigned count=0;
    for(unsigned hz:{30u,60u})for(float yaw:{-2.8f,0.f,1.f})for(auto travel:std::array<MoveVector,4>{{{0,0,1},{0,0,-1},{1,0,0},{-1,0,0}}}){
        CrouchSetup();heading_x=std::sin(yaw);heading_z=std::cos(yaw);W(0xd100,travel);
        Directions(1.f/hz);const auto facing=R<MoveVector>(state+0x3c),movement=R<MoveVector>(state+0x2c);
        CHECK(Near(facing.x,heading_x)&&Near(facing.z,heading_z));CHECK(Near(movement.x,travel.x)&&Near(movement.z,travel.z));
        const float speed=R<float>(state+0x4c);const auto position=R<MoveVector>(hero+0x44);
        const auto before=guest;Turn(1.f/hz);const auto after=R<MoveVector>(hero+0x34);
        const float angle=std::atan2(after.x,after.z);CHECK(std::abs(angle)<=7.f/hz+.001f);
        if(std::abs(yaw)>.001f)CHECK(angle*yaw>0);
        CHECK(R<float>(state+0x4c)==speed&&!std::memcmp(&position,guest.data()+hero+0x44,sizeof(position)));
        guest=before;enabled=false;Turn(1.f/hz);CHECK(R<float>(hero+0x34)==0&&R<float>(hero+0x3c)==1);++count;
    }
    CrouchSetup();locked_heading=true;heading_x=0;heading_z=1;Directions();Turn();CHECK(R<float>(hero+0x34)>0);
    for(unsigned why=0;why<12;++why){
        CrouchSetup();auto c=Context();c.ebp=hero;c.edi=body;c.esi=state;W(stack+0x1c,1.f/60);
        switch(why){case 0:enabled=false;break;case 1:run_input_valid=false;break;case 2:heading_valid=false;break;
        case 3:W(state+8,0x200au);break;case 4:W(state+8,0x200cu);break;case 5:W(0xc404,0u);break;
        case 6:W(state+0x4c,0.f);break;case 7:W(state+0x64,int16_t(1));break;case 8:W(0xc80c,8u);break;
        case 9:W(0x5110,hero+4);break;case 10:W(stack+0x1c,0.f);break;case 11:c.eax=0x1234;break;}
        const auto cpu=c;const auto memory=guest;MinorityShoulderCrouchTurnPermission(c,guest.data());CHECK(!std::memcmp(&cpu,&c,sizeof(c))&&memory==guest);
    }
    CrouchSetup();auto c=Context();c.ebp=hero;c.edi=body;c.esi=state;W(stack+0x1c,1.f/60);const auto memory=guest;auto expected=c;expected.eax=1;
    MinorityShoulderCrouchTurnPermission(c,guest.data());CHECK(memory==guest&&!std::memcmp(&expected,&c,sizeof(c)));
    std::printf("PASS %u native crouch1102A0/10BA30/12DE80/1076B0 cases: no-A old behavior reproduced, camera/lock facing, travel/speed preserved,12 exclusions and EAX-only permission\n",count);
}
void BlockingCases(){
    unsigned count=0;
    for(unsigned hz:{30u,60u})for(float rate:{1.f,50.f})for(float yaw:{-3.f,-1.3f,0.f,.8f,3.f})for(bool target_present:{false,true}){
        BlockSetup();heading_x=std::sin(yaw);heading_z=std::cos(yaw);W(0xc63c,rate);locked_heading=true;
        if(!target_present)W(state+0x14,0u);const auto selected=R<uint32_t>(state+0x14);
        const auto position=R<MoveVector>(hero+0x44);BlockUpdate(1.f/hz);const auto f=R<MoveVector>(hero+0x34);
        const float angle=std::atan2(f.x,f.z);CHECK(std::abs(angle)<=2*std::min(rate,3.5f)/hz+.001f);
        if(std::abs(yaw)>.001f)CHECK(angle*yaw>0);CHECK(Near(R<float>(state+0x10),1.f/hz));
        CHECK(R<uint32_t>(state+0x14)==selected&&R<uint32_t>(state+8)==0&&R<uint32_t>(state+0xc)==0);
        CHECK(!std::memcmp(&position,guest.data()+hero+0x44,sizeof(position)));++count;
    }
    BlockSetup();heading_x=1;heading_z=0;defense_hooks=false;BlockUpdate(1.f/60);CHECK(R<float>(hero+0x34)<0);
    BlockSetup();heading_x=1;heading_z=0;W(state+0x14,0u);defense_hooks=false;BlockUpdate(1.f/60);CHECK(R<float>(hero+0x34)==0);
    BlockSetup();heading_x=1;heading_z=0;auto c=BlockContext();const auto cpu=c;const auto scratch=R<std::array<uint8_t,0x400>>(stack-0x400);
    CHECK(MinorityShoulderBlockFacing(c,guest.data()));
    CHECK(!std::memcmp(&cpu,&c,sizeof(c))&&(scratch==R<std::array<uint8_t,0x400>>(stack-0x400)));
    for(unsigned why=0;why<16;++why){
        BlockSetup();auto q=BlockContext();switch(why){case 0:enabled=false;break;case 1:run_input_valid=false;break;case 2:heading_valid=false;break;
        case 3:W(0x5110,hero+4);break;case 4:W(registry+0xa4,2u);break;case 5:W(body+0x30,0u);break;case 6:W(body+0xc4,state+4);break;
        case 7:W(state,0x28cc8cu);break;case 8:W(state+4,0u);break;case 9:W(state+8,1u);break;
        case 10:W(hero+0xc,0x150000u);W(0x150008,target);break;case 11:W(hero+0x54,target+0x14);break;
        case 12:W(0xc63c,-1.f);break;case 13:W(stack+0x38,0.f);break;case 14:heading_x=std::numeric_limits<float>::quiet_NaN();break;case 15:denied_page=(stack-0x400)&~4095u;break;}
        const auto before=q;const auto memory=guest;CHECK(!MinorityShoulderBlockFacing(q,guest.data()));CHECK(!std::memcmp(&before,&q,sizeof(q))&&memory==guest);
    }
    std::printf("PASS %u native block24 stable update/1076B0 cases: camera over retained lock, target/no-target, native timer/flags, lower-rate preservation,16 exclusions and CPU/scratch parity\n",count);
}
int main(){CrouchCases();BlockingCases();std::puts("LIMIT: native block transition/command leaves and collision during phase1 are controlled; visual skinning/foot contact require separate validation.");}

