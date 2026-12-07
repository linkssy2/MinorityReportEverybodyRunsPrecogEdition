#include "cpu/x86_context.h"
#include <string>
void ShoulderResolveAnimation(X86Context&, uint8_t*);
void ShoulderSelectAnimation(X86Context&, uint8_t*);
#define MR_SHOULDER_TEST_NO_MAIN
#define MR_SHOULDER_ANIMATION_TEST
#include "shoulder_movement_test.cpp"
#include "../analysis/shoulder_animation_native_fixture.inc"
#include "../analysis/shoulder_animation_pas_fixture.inc"

uint32_t selected_row=0;
unsigned random_calls=0;
unsigned animation_requests=0;
bool wrong_selector_scope=false, change_owner_after_select=false;
X86_FUNC(sub_000B5F70){++random_calls;ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_001D62A0){CHECK(false);}
X86_FUNC(sub_001F425E){double divisor=X87_ST(0);x87_pop(ctx);X87_ST(0)=std::fmod(X87_ST(0),divisor);ctx.esp+=4;}
void ShoulderSelectAnimation(X86Context& ctx,uint8_t* base){
    sub_00105B30(ctx,base);
}
void ShoulderResolveAnimation(X86Context& ctx,uint8_t* base){
    ++animation_requests;
    X86Context call=ctx;call.ecx=body;
    Push(call,0);Push(call,R<uint32_t>(ctx.esp+12));Push(call,hero);Push(call,wrong_selector_scope?0xfeed:0x1085bc);
    sub_00106F30(call,base);CHECK(call.esp==ctx.esp);selected_row=call.eax;
    if(change_owner_after_select){enabled=false;W(0x5110,0x16000u);}
}
void Prepare(PasFamily& family){
    Setup();LoadPasConstants();family.load();animation_query={};random_calls=animation_requests=0;selected_row=0;wrong_selector_scope=change_owner_after_select=false;
    W(body+0xf4,0x130000u);W(0x130010,1u);W(0x130014,0x100000u);
    W(state+8,0x2000u); // Native run flag -> request flag 10.
}
const char* SelectedName(PasFamily& family){
    if(!selected_row)return "<none>";
    auto id=R<uint16_t>(selected_row);CHECK(id<family.count);return family.names[id];
}
void CommitLocomotionFrame(){
    W(state+0xc,R<uint32_t>(state+8));W(state+0x10,R<uint32_t>(state+0x28));
    W(state+0x14,R<MoveVector>(state+0x2c));W(state+0x20,R<float>(state+0x4c));
    W(state+0x24,uint8_t(R<int32_t>(body+0x138)>0));W(state+0x6b,uint8_t(0));
    if(selected_row)W(body+0xf8,selected_row);
}
#ifndef MR_SHOULDER_ANIMATION_NO_MAIN
int main(){
    for(auto& family:families){
        Prepare(family);if(!R<uint16_t>(0x10000c)){std::printf("%s has no standalone locomotion rows; inheritance not modeled\n",family.name);continue;}
        for(auto direction:{MoveVector{1,0,0},MoveVector{-1,0,0},MoveVector{0,0,-1}}){
            Prepare(family);W(0xd100,direction);Directions();Animation();
            const char* name=SelectedName(family);
            std::printf("%s move=(%.0f,%.0f) chosen=%s random_calls=%u\n",family.name,direction.x,direction.z,name,random_calls);
            CHECK(selected_row!=0);CHECK(animation_query.base==nullptr);CHECK((R<uint32_t>(last_animation_query+0x88)&1)==0);
            CHECK(R<uint32_t>(state+8)==0x2000);CHECK(R<uint32_t>(0xc404)==0);
            if(!std::strcmp(family.name,"moseley.gz")) {
                std::string expected="benm_alert_strafe_";expected+=direction.x>0?"right":direction.x<0?"left":"back";CHECK(expected==name);
            } else {
                const char* suffix=direction.x>0?"R":direction.x<0?"L":"B";
                if(!std::strncmp(name,"JB_",3)) {std::string expected="JB_ARMED_QUICK_STRAFE_";expected+=suffix;CHECK(expected==name);}
                else CHECK(std::strstr(name,direction.x>0?"right":direction.x<0?"left":"backward"));
            }
        }
    }
    auto& family=families[0];Prepare(family);enabled=false;W(0xd100,MoveVector{1,0,0});Directions();Animation();
    std::printf("original %s chosen=%s\n",family.name,SelectedName(family));CHECK(selected_row);
    Prepare(family);W<uint16_t>(0x10000c,0);W(0xd100,MoveVector{1,0,0});Directions();Animation();
    CHECK(!selected_row);CHECK(animation_query.base==nullptr);CHECK((R<uint32_t>(last_animation_query+0x88)&1)==0);
    Prepare(family);std::memcpy(guest.data()+0x101000,guest.data()+0x101000+7*28,28);W<uint16_t>(0x10000c,1);
    W(0xd100,MoveVector{1,0,0});Directions();Animation();CHECK(selected_row==0x101000);
    CHECK(std::strcmp(SelectedName(family),"JB_CALM_RUN")==0);CHECK(random_calls==0);
    CHECK(Near(R<MoveVector>(state+0x3c).x,1));CHECK(Near(R<float>(state+0x48),R<float>(state+0x38)));
    Turn();CHECK(Near(std::atan2(R<MoveVector>(hero+0x34).x,R<MoveVector>(hero+0x34).z),7.f/60));
    for(unsigned i=0;i<30;++i){Directions();Animation();Turn();}
    CHECK(Near(R<MoveVector>(hero+0x34).x,1));CHECK(Near(R<MoveVector>(hero+0x34).z,0));
    for(auto& alternative:families){
        if(std::strcmp(alternative.name,"moseley.gz"))continue;
        Prepare(alternative);W(0xd100,MoveVector{1,0,0});Directions();Animation();Turn();
        CHECK(Near(R<MoveVector>(hero+0x34).z,1));
        Prepare(alternative);uint32_t fallback_row=0;
        for(unsigned row=0;row<R<uint16_t>(0x10000c);++row){
            auto address=0x101000+row*28;
            if(!std::strcmp(alternative.names[R<uint16_t>(address)],"benm_calm_walk")){
                fallback_row=address;
            }
        }
        CHECK(fallback_row);std::memcpy(guest.data()+0x101000,guest.data()+fallback_row,28);W<uint16_t>(0x10000c,1);
        W(0xd100,MoveVector{1,0,0});Directions();Animation();
        std::printf("restricted Moseley fallback chosen=%s\n",SelectedName(alternative));
        CHECK(std::strcmp(SelectedName(alternative),"benm_calm_walk")==0);
        CHECK(Near(R<MoveVector>(state+0x3c).x,1));CHECK(Near(R<float>(state+0x48),R<float>(state+0x38)));
        Turn();CHECK(Near(std::atan2(R<MoveVector>(hero+0x34).x,R<MoveVector>(hero+0x34).z),7.f/60));
        for(unsigned i=0;i<30;++i){Directions();Animation();Turn();}
        CHECK(Near(R<MoveVector>(hero+0x34).x,1));CHECK(Near(R<MoveVector>(hero+0x34).z,0));
    }
    for(auto& forward_family:families){
        Prepare(forward_family);if(!R<uint16_t>(0x10000c))continue;
        enabled=false;W(0xd100,MoveVector{0,0,1});Directions();Animation();
        const std::string original_forward=SelectedName(forward_family);
        Prepare(forward_family);
        run_held=true;
        W(0xd100,MoveVector{0,0,1});Directions();Animation();
        CHECK(selected_row);std::printf("%s forward chosen=%s\n",forward_family.name,SelectedName(forward_family));
        CHECK(original_forward==SelectedName(forward_family));CHECK(forward_run.run);
        for(unsigned i=0;i<60;++i){
            const float angle=(i%2?44.f:46.f)*3.14159265358979323846f/180.f;
            W(0xd100,MoveVector{std::sin(angle),0,std::cos(angle)});Directions();
            const auto speed=R<float>(state+0x4c);Animation();Turn();
            CHECK(selected_row);CHECK(Near(R<float>(state+0x4c),speed));
            CHECK(Near(R<MoveVector>(state+0x3c).z,std::cos(angle)));CHECK(animation_query.base==nullptr);
            CHECK(forward_run.run);CHECK(original_forward==SelectedName(forward_family));
        }
    }
    // Original unchanged-movement early-out must not retain the side clip after body catch-up.
    for(auto& turn_family:families){
        Prepare(turn_family);if(!R<uint16_t>(0x10000c))continue;
        W(0xd100,MoveVector{0,0,1});Directions();Animation();const std::string forward=SelectedName(turn_family);
        for(float dt:{1.f/30,1.f/60}){
            Prepare(turn_family);heading_x=1;heading_z=0;W(0xd100,MoveVector{1,0,0});
            Directions(dt);Animation(dt);const std::string side=SelectedName(turn_family);Turn(dt);CommitLocomotionFrame();
            CHECK(side!=forward);
            for(unsigned i=1;i<60;++i){Directions(dt);Animation(dt);Turn(dt);CommitLocomotionFrame();}
            CHECK(forward==SelectedName(turn_family));CHECK(animation_requests==2);
            const auto requests=animation_requests;
            for(unsigned i=0;i<60;++i){Directions(dt);Animation(dt);Turn(dt);CommitLocomotionFrame();}
            CHECK(animation_requests==requests); // Stable heading does not restart/requery every frame.
        }
    }
    Prepare(family);heading_x=1;heading_z=0;W(state+8,0x2004u);W(0xd100,MoveVector{1,0,0});
    for(unsigned i=0;i<60;++i){Directions();Animation();Turn();CommitLocomotionFrame();}
    CHECK(std::strcmp(SelectedName(family),"JB_ARMED_CRH_CREEP_F_SHOTGUN")==0);CHECK(animation_requests==3);
    // Omitted-cache negative control recreates the original stale side animation at aligned forward.
    Prepare(family);heading_x=1;heading_z=0;W(0xd100,MoveVector{1,0,0});
    for(unsigned i=0;i<60;++i){Directions();directional_selection={};Animation();Turn();CommitLocomotionFrame();}
    CHECK(std::strcmp(SelectedName(family),"JB_ARMED_QUICK_STRAFE_R")==0);CHECK(animation_requests==1);
    CHECK(Near(R<float>(state+0x38),0,.05f));
    for(unsigned exclusion=0;exclusion<12;++exclusion){
        Prepare(family);heading_x=1;heading_z=0;W(0xd100,MoveVector{1,0,0});Directions();Animation();CommitLocomotionFrame();
        W(state+0x38,0.f);auto c=Context();c.edi=state;W(stack+0x10c4,hero);W(stack+0x10c8,body);W(stack+0x10cc,1.f/60);
        switch(exclusion){
        case 0:enabled=false;break;case 1:run_input_valid=false;break;case 2:++run_epoch;break;
        case 3:W(hero+0x134,1u);break;case 4:W(body+0xf8,0xc800u);break;
        case 5:W(state+8,0x2002u);break;case 6:W(state+0x4c,0.f);break;
        case 7:W(0x5110,0x16000u);break;case 8:c.edi=state+4;break;
        case 9:W(stack+0x10cc,0.f);break;case 10:W(state+0x38,std::numeric_limits<float>::quiet_NaN());break;
        case 11:run_held=true;forward_run.run=true;break;
        }
        const auto before=guest;const auto cpu=c;MinorityShoulderAnimationRefresh(c,guest.data());
        CHECK(guest==before);CHECK(std::memcmp(&cpu,&c,sizeof(c))==0);
    }
    // Continuous look at a normal turning speed must not strand W on a slower catch-up clip.
    for(float dt:{1.f/30,1.f/60}){
        Prepare(family);run_held=true;unsigned run_frames=0;
        for(unsigned i=0;i<unsigned(2/dt);++i){
            const float yaw=(i+1)*dt;heading_x=std::sin(yaw);heading_z=std::cos(yaw);
            W(0xd100,MoveVector{heading_x,0,heading_z});Directions(dt);Animation(dt);Turn(dt);
            CHECK(forward_run.run);CHECK(std::strcmp(SelectedName(family),"JB_CALM_RUN")==0);++run_frames;
            CHECK(Near(R<MoveVector>(hero+0x34).x,heading_x));CommitLocomotionFrame();
        }
        std::printf("continuous W+look dt=%.6f original-run frames=%u\n",dt,run_frames);
    }
    // Run never changes gait while the native bounded turn catches a large input reversal.
    for(float yaw:{1.57079632679f,3.14159265359f}){
        Prepare(family);run_held=true;
        for(unsigned i=0;i<90;++i){
            const float target=(i<30?0.f:i<60?yaw:-yaw);
            W(0xd100,MoveVector{std::sin(target),0,std::cos(target)});
            Directions();Animation();Turn();
            CHECK(forward_run.run);CHECK(std::strcmp(SelectedName(family),"JB_CALM_RUN")==0);
            CommitLocomotionFrame();
        }
        CHECK(animation_requests>=2 && animation_requests<=3);
        std::printf("held Run direction reversal %.1f degrees: forward clip uninterrupted, native requests=%u\n",yaw*57.29578f,animation_requests);
    }
    // All eight directions retain the original unarmed forward clip for every standalone hero.
    for(auto& run_family:families){
        Prepare(run_family);if(!R<uint16_t>(0x10000c))continue;
        enabled=false;W(0xd100,MoveVector{0,0,1});Directions();Animation();
        const std::string original_forward=SelectedName(run_family);
        for(unsigned key=0;key<8;++key){
            Prepare(run_family);run_held=true;const float yaw=key*.78539816339f;
            W(0xd100,MoveVector{std::sin(yaw),0,std::cos(yaw)});Directions();Animation();
            CHECK(forward_run.run);CHECK(original_forward==SelectedName(run_family));
            CHECK(Near(R<MoveVector>(state+0x3c).x,std::sin(yaw)));
        }
    }
    Prepare(family);run_held=true;pending_heading=true;W(0xd100,MoveVector{0,0,1});Directions();Animation();
    CHECK(!forward_run.run);CHECK(Near(R<MoveVector>(state+0x3c).x,-1));
    Prepare(family);run_held=true;W(state+8,0x2002u);W(0xd100,MoveVector{0,0,1});Directions();Animation();CHECK(!forward_run.run);
    Prepare(family);run_held=true;W(state+8,0x2004u);W(0xd100,MoveVector{0,0,1});Directions();Animation();CHECK(!forward_run.run);
    Prepare(family);run_held=true;W<int16_t>(state+0x64,2);W(0x2e1630,1.57079632679f);W(0xd100,MoveVector{0,0,1});
    Directions();Animation();Turn();CHECK(!forward_run.run);CHECK(std::abs(R<MoveVector>(state+0x3c).x)>.5f);
    CHECK(std::strcmp(SelectedName(family),"JB_ARMED_QUICK_STRAFE_F_SHOTGUN")==0);
    Prepare(family);run_held=true;W(body+0x130,0x40u);heading_x=std::sin(.03f);heading_z=std::cos(.03f);
    W(0xd100,MoveVector{heading_x,0,heading_z});Directions();Animation();Turn();CHECK(!forward_run.run);
    CHECK(Near(R<MoveVector>(hero+0x34).z,1));
    Prepare(family);W(0xd100,MoveVector{0,0,1});Directions();Animation();CommitLocomotionFrame();
    CHECK(!forward_run.run);CHECK(std::strcmp(SelectedName(family),"JB_ARMED_QUICK_STRAFE_F_SHOTGUN")==0);
    run_held=true;Directions();Animation();CommitLocomotionFrame();CHECK(forward_run.run);
    CHECK(std::strcmp(SelectedName(family),"JB_CALM_RUN")==0);
    run_held=false;Directions();Animation();CommitLocomotionFrame();CHECK(!forward_run.run);
    CHECK(std::strcmp(SelectedName(family),"JB_ARMED_QUICK_STRAFE_F_SHOTGUN")==0);CHECK(animation_requests>=2 && animation_requests<=3);
    run_held=true;run_input_valid=false;Directions();Animation();CHECK(!forward_run.run);
    run_input_valid=true;++run_epoch;Directions();Animation();CHECK(forward_run.run && forward_run.epoch==run_epoch);
    Prepare(family);run_held=true;W(0xd100,MoveVector{0,0,1});Directions();run_input_valid=false;Animation();
    CHECK(std::strcmp(SelectedName(family),"JB_ARMED_QUICK_STRAFE_F_SHOTGUN")==0);
    Prepare(family);run_held=true;heading_x=std::sin(.03f);heading_z=std::cos(.03f);
    W(0xd100,MoveVector{heading_x,0,heading_z});W(body+0x30,1u);W(body+0x38,state);Directions();CHECK(!forward_run.run);
    Prepare(family);movement_command=false;Directions();Animation();
    CHECK(Near(R<float>(state+0x4c),0));CHECK(selected_row);CHECK(animation_query.base==nullptr);
    CHECK((R<uint32_t>(last_animation_query+0x88)&0x15)==0);
    Prepare(family);wrong_selector_scope=true;W(0xd100,MoveVector{1,0,0});Directions();Animation();
    CHECK(std::strcmp(SelectedName(family),"JB_CALM_RUN")==0);CHECK(animation_query.base==nullptr);
    Prepare(family);change_owner_after_select=true;W(0xd100,MoveVector{1,0,0});Directions();Animation();
    CHECK(std::strcmp(SelectedName(family),"JB_ARMED_QUICK_STRAFE_R")==0);CHECK(animation_query.base==nullptr);
    CHECK((R<uint32_t>(last_animation_query+0x88)&1)==0);
    Prepare(family);W(state+8,0x200au);W(0xd100,MoveVector{1,0,0});Directions();Animation();
    CHECK(std::strcmp(SelectedName(family),"JB_ARMED_QUICK_STRAFE_R")==0);CHECK(R<uint32_t>(state+8)==0x200a);
    Prepare(family);W(state+8,0x2004u);W(0xd100,MoveVector{1,0,0});Directions();Animation();
    CHECK(std::strstr(SelectedName(family),"CREEP_R"));CHECK(R<uint32_t>(state+8)==0x2004);
    std::puts("PASS: actual native PAS scoring/selection on authored hero rows, scoped presentation flags, missing-row fallback, query restoration and no weapon/state mutation.");
}
#endif

