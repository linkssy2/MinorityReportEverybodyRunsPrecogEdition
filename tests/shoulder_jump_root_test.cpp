#define MR_ROOT_TEST_NO_MAIN
#include "shoulder_run_root_test.cpp"
#include "shoulder_jump_fixture.h"
#include "../analysis/shoulder_jump_root_assets.inc"
void JumpRootSetup(unsigned which,bool blend){
    Setup(blend);JumpPair(tree,node,which<4?4:0);if(blend)W(tree+0x84,jump_clip2);
    CaptureJump();CHECK(jump_launch.hero==hero);W(state+0x14,which<4?0x84u:0x80u);
    W(state+0x10,which==2||which==3||which==6||which==9?2u:1u);W(tree+0x44,jump_name+64*which);
    const auto& a=jump_assets[which];
    for(auto group:std::array<std::array<uint32_t,6>,2>{{{track,channel,header,0x150000,tree+0x50,jump_clip},{track2,channel2,header2,0x152000,tree+0x98,jump_clip2}}}){
        const auto t=group[0],ch=group[1],hd=group[2],k=group[3],clock=group[4],clip=group[5];
        JumpMetadata(clip,a.constant);W(clip+0x10,a.duration);if(!a.constant)W(clip+0xac,a.duration);
        W(clock+8,a.duration);W(clock,a.duration*.3f);W(clock+16,4u);
        if(a.constant){W(t+8,0u);W(t+0x14,a.value);}else{
            W(ch+12,k);W(hd,a.count);W(hd+4,k);std::memcpy(guest.data()+k,a.keys,a.count*16);
        }
    }
}
void JumpRootParity(){
    unsigned cases=0;
    for(unsigned clip=0;clip<std::size(jump_assets);++clip)for(bool blend:{false,true})for(unsigned hz:{30u,60u})
    for(float yaw:{0.f,.8f,-2.4f})for(float launch:{0.f,1.5707963268f,3.1415926536f,-1.5707963268f}){
        JumpRootSetup(clip,blend);Matrix(hero+0x14,yaw,{2,3,4});jump_launch.forward={std::sin(launch),0,std::cos(launch)};
        const auto before=guest;native_hooks=false;const auto baseline=Step(1.f/hz);
        guest=before;native_hooks=true;const auto corrected=Step(1.f/hz);
        CHECK(corrected.rotation==baseline.rotation&&corrected.time==baseline.time);
        CHECK(corrected.single==unsigned(!blend)&&corrected.dual==unsigned(blend)&&corrected.dispatch==1);
        const float co=std::cos(launch-yaw),si=std::sin(launch-yaw);
        CHECK(Near(corrected.delta.x,co*baseline.delta.x+si*baseline.delta.z)&&Near(corrected.delta.z,-si*baseline.delta.x+co*baseline.delta.z));
        CHECK(Near(corrected.delta.y,baseline.delta.y)&&Near(std::hypot(corrected.delta.x,corrected.delta.z),std::hypot(baseline.delta.x,baseline.delta.z)));
        guest=before;native_hooks=false;Matrix(hero+0x14,launch,{2,3,4});const auto original_launch=Step(1.f/hz);
        CHECK(Near(corrected.delta.x,original_launch.delta.x)&&Near(corrected.delta.y,original_launch.delta.y)&&Near(corrected.delta.z,original_launch.delta.z));++cases;
    }
    std::printf("PASS %u native single/blended jump root cases across10 authored clips,30/60Hz,3 body headings and4 launch directions; unchanged clocks/rotation/Y/XZ magnitude, original-launch displacement and native accumulator/velocity consistency\n",cases);
}
void RetainedLaunch(){
    for(bool blend:{false,true})for(unsigned mode=0;mode<4;++mode){
        JumpRootSetup(3,blend);Matrix(hero+0x14,1.f,{2,3,4});jump_launch.forward={0,0,-1};
        const auto before=guest;const auto expected=Step(1.f/60);guest=before;
        if(mode==0)enabled=false;if(mode==1)focused=false;if(mode==2)++epoch;if(mode==3)view_valid=false;
        const auto actual=Step(1.f/60);CHECK(std::memcmp(&actual.delta,&expected.delta,sizeof(MoveVector))==0&&actual.rotation==expected.rotation&&actual.time==expected.time);
    }
    for(bool blend:{false,true})for(unsigned why=0;why<10;++why){
        JumpRootSetup(3,blend);Matrix(0x2e22d0);Matrix(0x2e23a0);Matrix(hero+0x14,0,{0,.2f,.15f});
        auto c=Context();c.esi=node;c.edi=tree+0x50;c.ebp=hero+0x14;c.ebx=1;W(c.esp+0x10,tree);
        switch(why){case 0:W(state+0x10,0xffffffffu);break;case 1:W(state+0x14,0u);break;case 2:W(jump_registry+0xa4,9u);break;
        case 3:W(body+0x30,0u);break;case 4:W(tree+0x44,0u);break;case 5:W(jump_clip+0xa4,std::array<int16_t,4>{0,32767,0,0});break;
        case 6:W(tree+0x84,jump_clip2);W(jump_clip2+0xa4,std::array<int16_t,4>{0,32767,0,0});break;
        case 7:c.esi=node2;W(node2+8,hero);break;case 8:c.ebx=0;break;case 9:W(tree+0x54,0.f);break;}
        const auto before=guest;const auto cpu=c;if(blend)MinorityShoulderRunRootBlend(c,guest.data());else MinorityShoulderRunRootSingle(c,guest.data());
        CHECK(guest==before&&std::memcmp(&cpu,&c,sizeof(c))==0);
    }
    std::puts("PASS captured launch persists through off/focus/epoch/unavailable view;20 stale/special/root ownership exclusions preserve complete guest+CPU");
}
int main(){LoadOriginal();JumpRootParity();RetainedLaunch();}
