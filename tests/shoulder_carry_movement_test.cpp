#define MR_SHOULDER_TEST_NO_MAIN
#include "shoulder_movement_test.cpp"
#include "shoulder_carry_fixture.h"
bool carry_hooks=true;
#include "../analysis/shoulder_carry_native_fixture.inc"
constexpr uint32_t carry_tree=0x10000,carry_node=0x10200;
void CarrySetup(){Setup();CarryPair(carry_tree,carry_node);carry_hooks=true;}
void CarryTurn(float dt){
    auto c=Context();c.ecx=state;c.ebx=0x123456;c.ebp=0x234567;c.esi=0x345678;c.edi=0x456789;
    PushF(c,dt);Push(c,body);Push(c,hero);Push(c,0xf00d);W(0x2df818,1u);
    CarryFacingNative(c,guest.data());
    CHECK(c.esp==stack&&c.top==0&&c.eax==0x12&&c.ebx==0x123456&&c.ebp==0x234567&&c.esi==0x345678&&c.edi==0x456789);
}
void NativeFacing(){
    for(unsigned hz:{30u,60u})for(float yaw:{0.f,.8f,-2.8f})for(float view:{0.f,1.5707963268f,3.1415926536f,-1.2f}){
        CarrySetup();heading_x=std::sin(view);heading_z=std::cos(view);
        W(hero+0x14,MoveVector{std::cos(yaw),0,-std::sin(yaw)});W(hero+0x34,MoveVector{std::sin(yaw),0,std::cos(yaw)});
        const auto old=guest;CarryTurn(1.f/hz);const auto corrected=R<std::array<float,16>>(hero+0x14);
        CHECK(R<MoveVector>(state+0x20).z==-1&&R<float>(carry_target+0x154)==-20);
        guest=old;carry_hooks=false;W(state+0x20,MoveVector{heading_x,0,heading_z});CarryTurn(1.f/hz);
        CHECK((R<std::array<float,16>>(hero+0x14)==corrected)); // Exact original4rate facing, no retiming.
        const float step=std::remainder(std::atan2(corrected[8],corrected[10])-yaw,6.28318530718f);
        CHECK(std::abs(step)<=8.f/hz+.001f);
    }
    CarrySetup();CarryTurn(1.f/60);CHECK(Near(R<float>(hero+0x3c),1));
    CarrySetup();carry_hooks=false;CarryTurn(1.f/60);CHECK(!Near(R<float>(hero+0x3c),1));
}
void SharedGuard(unsigned why){
    CarrySetup();heading_x=1;heading_z=0;
    switch(why){
    case 0:enabled=false;break;case 1:run_input_valid=false;break;case 2:heading_valid=false;break;
    case 3:W(0x5110,hero+0x100);break;case 4:W(carry_registry+0xa4,9u);break;
    case 5:W(carry_registry+0xac,9u);break;case 6:W(state+8,2u);break;case 7:W(state+8,5u);break;
    case 8:W(state+0x34,1u);break;case 9:W(state+0x6c,0u);break;case 10:W(carry_state+0xc,0u);break;
    case 11:W(carry_state+0x10,0x20001u);break;case 12:W(carry_body+0x30,8u);break;
    case 13:W(hero+0xc,0x118000u);W(0x118008,carry_target);break;
    case 14:W(state+4,0x13u);break;
    case 15:W(hero+0x54,0x118000u);break;case 16:W(hero+0x108,int16_t(0));break;
    case 17:W(carry_tree+8,carry_target);break;case 18:W(carry_tree+4,uint16_t(0x1000));break;
    case 19:W(carry_tree+0x58,.5f);break;case 20:W(carry_name+4,uint8_t('X'));break;
    case 21:W(carry_tree+0x84,0x9900u);break;case 22:W(carry_node+8,carry_target);break;
    case 23:W(carry_tree+0x78,0x9100u);break;case 24:W(state+0x20,MoveVector{});break;
    case 25:W(state+0x20,MoveVector{1,std::numeric_limits<float>::quiet_NaN(),0});break;
    case 26:W(state,0x28cfbcu);break;case 27:W(carry_state,0x28d020u);break;
    case 28:denied_page=carry_registry;break;case 29:W(0x9000,0u);break;
    }
    auto c=Context();c.ecx=body;W(stack,hero);W(stack+4,state+0x20);W(stack+8,1.f/60);W(stack+12,4.f);
    const auto before=guest;const auto cpu=c;MinorityShoulderCarryFacing(c,guest.data());
    CHECK(before==guest&&std::memcmp(&cpu,&c,sizeof(c))==0);
    c.esi=camera;W(stack+8,camera);const auto basis=guest;MinorityShoulderMovementBasis(c,guest.data());CHECK(basis==guest);
}
void ExactWritesAndInput(){
    CarrySetup();heading_x=1;heading_z=0;auto c=Context();c.ecx=body;
    W(stack,hero);W(stack+4,state+0x20);W(stack+8,1.f/60);W(stack+12,4.f);
    const auto before=guest;const auto cpu=c;MinorityShoulderCarryFacing(c,guest.data());
    CHECK(std::memcmp(&cpu,&c,sizeof(c))==0&&R<uint32_t>(stack+4)==stack+0x2c);
    auto expected=before;const MoveVector facing{1,0,0};std::memcpy(expected.data()+stack+0x2c,&facing,sizeof(facing));
    const uint32_t pointer=stack+0x2c;std::memcpy(expected.data()+stack+4,&pointer,4);CHECK(expected==guest);
    for(float view:{0.f,1.5707963268f,-.8f})for(auto v:std::array<std::array<float,2>,4>{{{0,-127},{0,127},{127,0},{-127,0}}}){
        CarrySetup();heading_x=std::sin(view);heading_z=std::cos(view);const auto input=Input(v[0],v[1]);
        const float x=(v[0]*heading_z-v[1]*heading_x)/127,z=(-v[0]*heading_x-v[1]*heading_z)/127;
        CHECK(Near(input.x,x)&&Near(input.z,z));
    }
    CarrySetup();heading_x=1;heading_z=0;W(0x9000,0u);const auto first=Input(0,-127);
    W(0x9000,carry_tree);const auto next=Input(0,-127);CHECK(Near(first.z,1)&&Near(next.x,1)&&Near(next.z,0));
    CarrySetup();W(carry_target+0xc,0x118000u);W(0x118008,hero);heading_x=1;heading_z=0;
    CHECK(Near(Input(0,-127).x,1));CarryTurn(1.f/60);CHECK(R<float>(hero+0x34)>0);
}
int main(){NativeFacing();for(unsigned i=0;i<30;++i)SharedGuard(i);ExactWritesAndInput();
    std::puts("PASS stable carry native11FA32 prologue/call/epilogue + original1076B0 at30/60Hz, exact native4rate, 30 shared exclusions, CPU/allowed-stack preservation, native input forward/back/side and pre-clip fallback; attachment/lifecycle remain separate fixtures");}
