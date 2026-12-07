#define main ExistingCameraRegressionMain
#include "camera_test.cpp"
#undef main

bool mode_hook=true;
uint32_t dispatched=0;
unsigned chase_calls=0,mode_two_resets=0;
bool alternative_enable=true,native_button=true;
#include "../analysis/armed_camera_native_fixture.inc"
X86_FUNC(sub_00043AE0){ctx.eax=alternative_enable;ctx.esp+=4;}
X86_FUNC(sub_0004FED0){ctx.eax=native_button;ctx.esp+=12;}
X86_FUNC(sub_000416B0){++mode_two_resets;ctx.esp+=4;}
X86_FUNC(sub_000424D0){
    CHECK(ctx.ecx==0x3000);++chase_calls;dispatched=0x47772;
    auto camera=Context();camera.fcw=0x27f;camera.top=0;
    MinorityShoulderPosition(camera,base);
    if(orbit.positioned){
        const Vec3 corrected=R<Vec3>(0x8010);W(0x3044,corrected);
        PublishStage(camera);MinorityShoulderLook(camera,base);
        auto look=Context();look.esp=0x19000;look.ecx=0x3000;look.fcw=0x27f;look.top=0;
        look.esp-=4;W(look.esp,0x3214u);look.esp-=4;W(look.esp,0xfffffff0u);
        sub_0003DE00(look,base);CHECK(look.esp==0x19000&&look.top==0);
        MinorityShoulderLookDone(camera,base);
    }
    ctx.esp+=8;
}
void ArmedSetup(unsigned command=0x21){
    Setup();LoadNativeConstants();LoadModeConstants();mode_hook=true;dispatched=chase_calls=mode_two_resets=0;
    alternative_enable=native_button=true;sample.epoch=4;sample.serial=9;
    W(0x6134,0x2008u);W(0x3174,0x2008u);W(0x2db9f8,0x20000u);W(0x200a8,0x6000u);W(0x200ac,1u);
    W(0x6054,0x6014u);W(0x6014,1.f);W(0x6028,1.f);W(0x603c,1.f);W(0x6050,1.f);
    W(0x6130,0x7000u);W(0x613c,0x9000u);W(0x9004,0x021d0000u);
    W(0x333c,8u);W(0x3334,4u);W(0x322c,1u);W(0x32cc,0x10u);
    W(0x9014,0xa004u);W(0xa004,0x9018u);W(0xa00c,command);
    W(0x9004+(command/32)*4,R<uint32_t>(0x9004+(command/32)*4)|(1u<<(command%32)));
    W(0x9008,R<uint32_t>(0x9008)&~1u); // No type32 request in this fixture.
}
X86Context Select(){
    X86Context c{};c.esp=0x18000;c.ecx=0x3000;c.fcw=0x27f;c.ebx=0x123;c.ebp=0x234;c.esi=0x345;c.edi=0x456;
    c.esp-=4;W(c.esp,1.f/60);c.esp-=4;W(c.esp,0xfffffff0u);sub_00043C50(c,guest.data());
    CHECK(c.esp==0x18000&&c.top==0&&c.ebx==0x123&&c.ebp==0x234&&c.esi==0x345&&c.edi==0x456);
    return c;
}
void Dispatch(){auto c=Context();c.esp=0x1a000;c.fcw=0x27f;c.top=0;W(c.esp+0x10,0x3000u);W(c.esp+0x6c4,1.f/60);NativeModeDispatch(c,guest.data());CHECK(c.esp==0x1a000&&c.top==0);}
void Volume(){W(0x32d0,0xd000u);W(0x32d4,0xd08cu);W(0xd000,1u);W(0xd060,0xd100u);W(0xd064,0xd10cu);}
int main(){
    for(unsigned command:{0u,0x21u}){
        ArmedSetup(command);mode_hook=false;Select();CHECK(R<uint32_t>(0x3338)==8);Dispatch();CHECK(dispatched==0x44d04&&!chase_calls&&!reticle_rows);
        ArmedSetup(command);auto check=Context();check.esp=0x17000;check.eax=0x3000;W(check.esp+0x10,0x3000u);W(0x3338,6u);const auto before_hook=guest;const auto cpu=check;
        CHECK(MinorityShoulderArmedCamera(check,guest.data()));CHECK(guest==before_hook&&!std::memcmp(&check,&cpu,sizeof(cpu)));
        Select();CHECK(R<uint32_t>(0x3338)==4);Dispatch();
        CHECK(chase_calls==1&&reticle_rows==1&&orbit.aim_valid&&!restore.base);
        CHECK(R<uint32_t>(0x3330)==6&&R<uint32_t>(0x333c)==8&&R<uint32_t>(0x9014)==0xa004u&&R<uint32_t>(0xa00c)==command);
    }
    for(unsigned transition:{0u,1u,2u}){
        ArmedSetup();if(transition==2){auto c=Context();c.esp=0x1b000;c.ecx=0x3000;c.fcw=0x27f;c.top=0;c.esp-=4;W(c.esp,1.f);c.esp-=4;W(c.esp,0xfffffff0u);sub_0003E6A0(c,guest.data());CHECK(c.esp==0x1b000&&R<uint32_t>(0x322c)==2);}else W(0x322c,transition);
        Select();CHECK(R<uint32_t>(0x3338)==4);Dispatch();CHECK(chase_calls==1);
        if(transition==2){CHECK(!reticle_rows&&!orbit.positioned);W(0x322c,1u);Select();Dispatch();CHECK(reticle_rows==1);}
        else CHECK(reticle_rows==1);
    }
    ArmedSetup();W(0x3334,2u);Select();CHECK(R<uint32_t>(0x3338)==4&&mode_two_resets==1);
    for(unsigned guard=0;guard<15;++guard){
        ArmedSetup();switch(guard){
            case 0:enabled=false;break;case 1:W(0x200c,5u);break;case 2:W(0x2016,uint8_t(2));break;
            case 3:W(0x2dbe84,.1f);break;case 4:W(0x322c,3u);break;case 5:W(0x32cc,0x12u);break;
            case 6:W(0x4050,0x3500u);break;case 7:W(0x5114,0x3500u);break;case 8:W(0x4040,0x5500u);break;
            case 9:W(0x6134,0x4008u);break;case 10:W(0x300c,0xc000u);W(0xc008,0x6500u);break;
            case 11:W(0x3000,0x286f11u);break;case 12:W(0x333c,7u);break;
            case 13:W(0x3330,8u);break;case 14:denied_page=0x3000;break;}
        const auto seed=guest;mode_hook=false;auto original=Select();auto expected=guest;
        guest=seed;mode_hook=true;auto actual=Select();CHECK(guest==expected&&!std::memcmp(&actual,&original,sizeof(actual)));
    }
    for(unsigned native_case=0;native_case<5;++native_case){
        ArmedSetup();switch(native_case){
            case 0:W(0x9004,R<uint32_t>(0x9004)&~0x40000u);break;
            case 1:W(0x9008,0u);break;case 2:Volume();break;
            case 3:W(0x7030,0x2au);break;case 4:W(0x4089,uint8_t(0x20));break;}
        const auto seed=guest;mode_hook=false;auto original=Select();auto expected=guest;
        guest=seed;mode_hook=true;auto actual=Select();CHECK(guest==expected&&!std::memcmp(&actual,&original,sizeof(actual)));
        CHECK(R<uint32_t>(0x3338)==(native_case==2?0u:native_case==3?9u:4u));
    }
    std::puts("PASS original43C50 armed type0/type21 selection, exact mode8-versus-mode4 dispatch, hook-off negative control, original transition2 recovery, prior-mode2 reset,15 owner exclusions and5 native fallback paths.");
    std::puts("PASS production camera publication restores armed reticle; CPU/guest parity on native fallbacks; no input, weapon command or camera-request mutation.");
    std::puts("LIMIT: normal chase collision result/resource setup and transition completion controlled; original selector/dispatch/handle/query/transition-creation/look-at execute. No live acceptance.");
}
