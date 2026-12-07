unsigned jump_turn_calls=0;
#define MR_SHOULDER_JUMP_TEST
#define MR_SHOULDER_TEST_NO_MAIN
#include "shoulder_movement_test.cpp"
#include "shoulder_jump_fixture.h"
bool jump_hooks=true;
#include "../analysis/shoulder_jump_native_fixture.inc"
constexpr uint32_t jump_tree=0x10000,jump_node=0x10200;
void JumpSetup(uint16_t flags=4){Setup();JumpPair(jump_tree,jump_node,flags);jump_hooks=true;jump_turn_calls=0;W(0x9004,0u);}
void Init(){auto c=Context();c.ebx=hero;c.esi=state;c.edi=jump_command;c.ebp=state+0x14;W(stack+0x68,hero);JumpInitNative(c,guest.data());CHECK(c.esp==stack&&c.top==0);}
X86Context FacingContext(float dt){auto c=Context();c.ecx=state;W(stack+0x44,hero);W(stack+0x48,body);W(stack+0x4c,dt);return c;}
void NativeFacing(){
    for(uint16_t flags:{0,4})for(unsigned hz:{30u,60u})for(float yaw:{0.f,.7f,-2.8f})for(float view:{0.f,1.5707963268f,3.1415926536f,-1.2f}){
        JumpSetup(flags);Init();heading_x=std::sin(view);heading_z=std::cos(view);
        W(hero+0x14,MoveVector{std::cos(yaw),0,-std::sin(yaw)});W(hero+0x34,MoveVector{std::sin(yaw),0,std::cos(yaw)});
        auto c=FacingContext(1.f/hz);const auto cpu=c;const auto old=R<MoveVector>(state+0x4c);const auto before=guest;
        MinorityShoulderJumpFacing(c,guest.data());const auto corrected=R<std::array<float,16>>(hero+0x14);
        CHECK(jump_turn_calls==1&&std::memcmp(&cpu,&c,sizeof(c))==0);CHECK(std::memcmp(&old,guest.data()+state+0x4c,sizeof(old))==0);
        CHECK(std::equal(before.begin()+stack-0x400,before.begin()+stack,guest.begin()+stack-0x400));
        const float step=std::remainder(std::atan2(corrected[8],corrected[10])-yaw,6.28318530718f);CHECK(std::abs(step)<=7.f/hz+.001f);
        guest=before;c=Context();c.ecx=body;W(0xe100,MoveVector{heading_x,0,heading_z});PushF(c,3.5f);PushF(c,1.f/hz);Push(c,0xe100);Push(c,hero);Push(c,0xf00d);sub_001076B0(c,guest.data());
        CHECK((R<std::array<float,16>>(hero+0x14)==corrected)&&c.esp==stack);
    }
    JumpSetup();Init();heading_x=1;heading_z=0;auto c=FacingContext(1.f/60);W(stack,0x12345678u);W(0x2df818,1u);
    JumpReturnNative(c,guest.data());CHECK(c.esp==stack+0x50&&c.eax==4&&c.edi==0x12345678&&jump_turn_calls==1&&R<uint32_t>(0x2df818)==0);
}
void InitialNative(){
    for(uint16_t flags:{0,4})for(bool armed:{false,true}){
        JumpSetup(flags);W(0xc404,armed?0x40000u:0u);W(0x9004,armed?0x40000u:0u);const auto before=guest;
        Init();CHECK(jump_launch.hero==hero&&R<float>(hero+0x3c)==1.f);const auto state_after=R<std::array<uint8_t,0x60>>(state);
        CHECK(Near(jump_launch.forward.z,flags==4&&!armed?-1.f:1.f));
        CHECK(R<float>(state+0x4c)==1.2f&&R<float>(state+0x50)==0&&R<float>(state+0x54)==-3.4f);
        guest=before;jump_hooks=false;Init();CHECK((R<std::array<uint8_t,0x60>>(state)==state_after));
        CHECK(R<float>(hero+0x3c)==(flags==4&&!armed?-1.f:1.f));
    }
}
void LifetimeAndInput(){
    JumpSetup();Init();const auto saved=jump_launch;auto c=CaptureJump();c.ebx=hero+0x100;MinorityShoulderJumpCapture(c,guest.data());CHECK(jump_launch.hero==saved.hero&&jump_launch.command==saved.command);
    for(unsigned mode=0;mode<3;++mode){
        JumpSetup();Init();heading_x=1;heading_z=0;if(mode==0)enabled=false;if(mode==1)run_input_valid=false;if(mode==2)++run_epoch;
        auto f=FacingContext(1.f/60);MinorityShoulderJumpFacing(f,guest.data());CHECK(jump_turn_calls==unsigned(mode==2));
        uint32_t tree=0,node=0;CHECK(JumpCurrent(guest.data(),hero,tree,node));
        enabled=run_input_valid=true;++run_epoch;MinorityShoulderJumpFacing(f,guest.data());CHECK(jump_turn_calls==unsigned(mode==2)+1);
        enabled=false;CaptureJump();CHECK(!jump_launch.hero);
    }
    for(float view:{0.f,1.5707963268f,-.8f})for(auto v:std::array<std::array<float,2>,4>{{{0,-127},{0,127},{127,0},{-127,0}}}){
        JumpSetup();Init();heading_x=std::sin(view);heading_z=std::cos(view);const auto input=Input(v[0],v[1]);
        CHECK(Near(input.x,(v[0]*heading_z-v[1]*heading_x)/127)&&Near(input.z,(-v[0]*heading_x-v[1]*heading_z)/127));
    }
}
void Guards(){
    for(unsigned why=0;why<20;++why){
        JumpSetup();Init();
        switch(why){case 0:W(jump_command+0x1c,uint16_t(1));break;case 1:W(jump_command+0x1c,uint16_t(8));break;
        case 2:W(jump_command+0x20,8u);break;case 3:W(jump_command+0x24,1u);break;case 4:W(body,body+4);break;
        case 5:W(jump_registry+0xa4,9u);break;case 6:W(body+0x30,0u);break;case 7:W(jump_command,0x28751cu);break;
        case 8:W(jump_groups+12,int16_t(0));break;case 9:W(jump_name+4,uint8_t('X'));break;
        case 10:W(jump_clip+0xa4,std::array<int16_t,4>{0,32767,0,0});break;case 11:W(jump_tree+0x84,jump_clip2);W(jump_clip2+0x80,std::array<int16_t,4>{0,32767,0,0});break;
        case 12:enabled=false;break;case 13:run_input_valid=false;break;case 14:heading_valid=false;break;
        case 15:W(hero+0xc,0x148000u);W(0x148008,hero+0x100);break;case 16:W(jump_node+8,hero+0x100);break;
        case 17:W(jump_command+0x10,MoveVector{});break;case 18:W(jump_tree+4,uint16_t(0));break;case 19:W(jump_clip+0x30,uint8_t('B'));break;}
        const auto c=CaptureJump();CHECK(!jump_launch.hero&&!MinorityShoulderJumpSnap(const_cast<X86Context&>(c),guest.data()));
    }
    for(uint32_t flag:{1u,2u,8u,0x40u,0x800u,0x10000u,0x40000u,0x80000u}){
        JumpSetup();Init();W(state+0x14,0x80u|flag);auto c=FacingContext(1.f/60);const auto before=guest;MinorityShoulderJumpFacing(c,guest.data());CHECK(guest==before&&jump_turn_calls==0);
    }
    JumpSetup();Init();W(state+0x10,0xffffffffu);uint32_t t=0,n=0;CHECK(!JumpCurrent(guest.data(),hero,t,n));
    JumpSetup();W(jump_tree+0x84,jump_clip2);Init();CHECK(jump_launch.hero==hero); // Valid constant outgoing secondary.
}
int main(){InitialNative();NativeFacing();LifetimeAndInput();Guards();std::puts("PASS ordinary jump native init snap/velocity continuation, native1076B0 at30/60Hz and return tail, stationary/moving armed/unarmed, CPU/scratch, fresh input and launch lifetime, 20 capture and8 special-state exclusions. Full lifecycle/air collision remain separate boundaries.");}
