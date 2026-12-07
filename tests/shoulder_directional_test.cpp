#define MR_ROOT_TEST_NO_MAIN
#define MR_ROOT_TEST_EXTERNAL_POSE
#include "shoulder_run_root_test.cpp"
#include "shoulder_jump_fixture.h"
#include "../generated/private/unarmed_locomotion_data.h"
#include "../analysis/shoulder_directional_assets.inc"
#include "../analysis/shoulder_root_id_native_fixture.inc"
constexpr uint32_t gait_name=0x143000,gait_clip=0x145000,gait_keys=0x150000;
bool private_gait=false,private_armed=false;
// Resource ownership is controlled here; shoulder_pose_test separately exercises
// the actual loaded asset comparison, relocation, cache and eight-way ownership.
namespace shoulder_pose {
uint32_t Clip(uint8_t*,uint32_t,const char*,bool){return 0;}
bool Owned(uint8_t* b,uint32_t c){return b==guest.data()&&private_gait&&c==gait_clip;}
bool Matches(uint8_t* b,uint32_t c,bool armed){return Owned(b,c)&&armed==private_armed;}
bool Active(uint8_t*){return private_gait;}
uint32_t TurnClip(uint8_t*,uint32_t,const char*,int){return 0;}
bool TurnOwned(uint8_t*,uint32_t){return false;} uint32_t CrouchClip(uint8_t*,uint32_t,const char*){return 0;} bool CrouchOwned(uint8_t*,uint32_t){return false;}
}
float Target(unsigned which,unsigned kind){return 5.758424675f*(kind&&which==3?.8f:1.f);}
void GaitSetup(unsigned which,bool blend=false,unsigned kind=0){
    Setup(blend);run_held=false;keyboard_move=true;forward_run={};jump_launch={};
    private_gait=kind!=0;private_armed=kind==2;
    W(controller+4,private_armed?0x40000u:0u);W(state+8,private_armed?0x200au:0x2002u);
    W(0x2db9f8,jump_registry);W(jump_registry+0xa0,hero);W(jump_registry+0xa4,8u);
    const auto& a=directional_assets[which];
    std::memcpy(guest.data()+gait_name+4,a.name,std::strlen(a.name)+1);W(tree+0x44,gait_name);
    W(body+0x100,0u);W(body+0xf4,jump_database);W(jump_database+12,jump_names);W(jump_names,gait_name);W(row,uint16_t(0));
    W(tree+0x48,gait_clip);W(tree+0x84,blend?gait_clip:0u);JumpMetadata(gait_clip);
    W(gait_clip+0x30,std::array<uint8_t,32>{});
    auto load=Context();load.eax=gait_clip+0x30;load.esi=gait_clip+0x30;
    NativeLoadedRootId(load,guest.data());CHECK(R<uint32_t>(gait_clip+0x30)==UINT32_MAX);
    W(gait_clip+0x10,a.duration);W(gait_clip+0xac,a.duration);W(gait_clip+0x68,header);
    W(header,2u);W(header+4,gait_keys);std::memcpy(guest.data()+gait_keys,a.keys,32);
    W(channel+12,gait_keys);W(channel2+12,gait_keys);W(header2,2u);W(header2+4,gait_keys);
    if(private_gait){
        const auto& d=shoulder_pose_data::clips[which+(private_armed?4:0)];
        const auto u=[&](uint32_t at){uint32_t value;std::memcpy(&value,d.data+at,4);return value;};
        const auto root_track=u(0x58),root_channel=u(root_track+8);
        CHECK(u(root_track+4)==1&&u(root_channel)==2&&d.duration==a.duration);
        std::memcpy(guest.data()+gait_keys,d.data+root_channel+8,32);
    }
    W(tree+0x58,a.duration);W(tree+0xa0,a.duration);
    W(state+0x2c,MoveVector{0,0,1});
}
void ClockContract(){
    for(unsigned kind=0;kind<3;++kind)for(unsigned which=0;which<4;++which)for(uint32_t caller:{0x130dd5u,0x130df6u}){
        GaitSetup(which,true,kind);auto c=Context();c.ecx=tree+(caller==0x130dd5?0x50:0x98);c.top=3;c.st[3]=1.f/60;c.st[2]=123.25;
        c.eax=123;c.edx=456;c.cf=c.of=1;W(stack,caller);W(stack+4,1.f/60);const auto before=guest;const auto cpu=c;
        MinorityShoulderDirectionalClock(c,guest.data());float pace=0;CHECK(DirectionalGait(guest.data(),tree,pace));
        CHECK(Near(float(c.st[3]),float(cpu.st[3]*pace),.0000001f));auto expected=cpu;expected.st[3]=c.st[3];CHECK(std::memcmp(&c,&expected,sizeof(c))==0&&guest==before);
        c=Context();c.ecx=tree+0x50;PushF(c,1.f/60);Push(c,0x130dd5);sub_0010F7E0(c,guest.data());
        CHECK(c.esp==stack&&c.top==0&&R<float>(tree+0x54)==1.f/60&&R<float>(tree+0x5c)==1.f);
        CHECK(Near(R<float>(tree+0x50),pace/60,.0000001f));
        if(kind)CHECK(pace==(which==3?.8f:1.f));
    }
}
void NativeTravel(){
    unsigned cases=0;
    for(unsigned kind=0;kind<3;++kind)for(unsigned which=0;which<4;++which)for(bool blend:{false,true})for(unsigned hz:{30u,60u})for(float yaw:{0.f,.6f,-2.4f})for(unsigned key=0;key<8;++key){
        GaitSetup(which,blend,kind);const float target=Target(which,kind),angle=float(key)*.7853981633974483f;const MoveVector travel{std::sin(angle),0,std::cos(angle)};
        Matrix(hero+0x14,yaw,{2,3,4});W(state+0x2c,travel);const auto r=Step(1.f/hz);
        CHECK(Near(r.delta.x,travel.x*target/hz)&&Near(r.delta.z,travel.z*target/hz)&&Near(r.delta.y,0));
        CHECK(Near(r.velocity.x,travel.x*target,.001f)&&Near(r.velocity.z,travel.z*target,.001f));
        CHECK(R<float>(tree+0x54)==1.f/hz&&R<float>(tree+0x5c)==1.f);
        CHECK(r.single==unsigned(!blend)&&r.dual==unsigned(blend)&&r.dispatch==1);++cases;
    }
    std::printf("PASS %u native gait clock/root/delta/velocity cases: retail plus private armed/unarmed,30/60Hz,3headings,8directions,single/sameclipblend; only private backward=4.60674\n",cases);
}
void WrapsAndTransitions(){
    for(unsigned kind=0;kind<3;++kind)for(unsigned which=0;which<4;++which)for(unsigned hz:{30u,60u}){
        GaitSetup(which,false,kind);const float target=Target(which,kind);float distance=0;unsigned wraps=0;float previous=0;
        for(unsigned i=0;i<hz*4;++i){
            const float angle=float((i/(hz/4))%8)*.7853981633974483f;Matrix(hero+0x14,float(i)*.07f,R<MoveVector>(hero+0x44));
            W(state+0x2c,MoveVector{std::sin(angle),0,std::cos(angle)});const auto r=Step(1.f/hz);
            const float d=std::hypot(r.delta.x,r.delta.z);distance+=d;CHECK(Near(d,target/hz));
            CHECK(Near(r.delta.x,std::sin(angle)*d)&&Near(r.delta.z,std::cos(angle)*d));
            if(r.time<previous)++wraps;previous=r.time;
        }
        CHECK(wraps>=4&&Near(distance,4*target,.001f));
        if(kind&&which==3){CHECK(wraps==4);CHECK(Near(previous,.533333333f,.00002f));}
    }
    for(unsigned kind=0;kind<3;++kind)for(unsigned which=1;which<4;++which){
        GaitSetup(which,false,kind);W(hero+0x10,3u);W(tree+0x60,0x8804u);W(node+0x1c,std::array<float,4>{1,0,0,0});W(node+0x2c,MoveVector{2,3,4});W(node+0x38,0.f);W(node+0x3c,.12f);
        for(unsigned i=0;i<10;++i){
            W(state+0x2c,MoveVector{i<5?1.f:-1.f,0,0});const auto before=guest;float pace=0;CHECK(DirectionalGait(guest.data(),tree,pace));
            native_hooks=false;W(tree+0x5c,pace);const auto baseline=Step(1.f/60);const auto fade=R<float>(node+0x38);
            guest=before;native_hooks=true;const auto corrected=Step(1.f/60);
            CHECK(corrected.rotation==baseline.rotation&&corrected.time==baseline.time&&R<float>(node+0x38)==fade);
            CHECK(Near(std::hypot(corrected.delta.x,corrected.delta.z),std::hypot(baseline.delta.x,baseline.delta.z))&&Near(corrected.delta.y,baseline.delta.y));
            CHECK(Near(corrected.delta.z,0));
        }
    }
    std::puts("PASS4-second native loopwrap distance at30/60, privateback cycle0.833333s, immediate direction changes and preserved native0.12s fade/pose/Y/magnitude");
}
void GuardCases(){
    GaitSetup(3);CHECK(JumpIdentityRoot(guest.data(),gait_clip));
    W(gait_clip+0x30,0u);CHECK(!JumpIdentityRoot(guest.data(),gait_clip));
    W(gait_clip+0x30,3u);CHECK(!JumpIdentityRoot(guest.data(),gait_clip));
    std::puts("PASS native loader converts empty root to -1; actual loaded root accepted, raw/unrelated node IDs rejected (old blank-name guard would reject every loaded gait)");
    for(unsigned kind=0;kind<3;++kind)for(unsigned why=0;why<23;++why){
        GaitSetup(3,false,kind);switch(why){
        case 0:enabled=false;break;case 1:keyboard_move=false;break;case 2:run_held=true;break;case 3:focused=false;break;
        case 4:pending=true;break;case 5:W(body+0x30,4u);break;case 6:W(body+0x30,0x12u);break;case 7:W(body+0x30,1u);break;
        case 8:W(state+8,0x2004u);break;case 9:W(state+0x64,int16_t(1));break;case 10:W(body+0x130,0x40u);break;
        case 11:W(state+0x4c,0.f);break;case 12:W(jump_registry+0xa4,9u);break;case 13:W(gait_name+4,uint8_t('X'));break;
        case 14:W(tree+0x84,gait_clip+0x100);break;case 15:W(header,3u);break;case 16:W(body+0x100,1u);break;
        case 17:W(state+0x2c,MoveVector{});break;case 18:view_valid=false;break;case 19:W(0x5110,hero+0x100);break;
        case 20:W(gait_clip+0xa4,std::array<int16_t,4>{0,32767,0,0});break;case 21:W(hero+0xc,0x154000u);W(0x154008,hero+0x100);break;
        case 22:W(row+0xc,8u);break;}
        auto c=Context();c.ecx=tree+0x50;c.st[0]=1.f/60;W(stack,0x130dd5u);W(stack+4,1.f/60);const auto before=guest;const auto cpu=c;
        MinorityShoulderDirectionalClock(c,guest.data());CHECK(before==guest&&std::memcmp(&cpu,&c,sizeof(c))==0);
        Matrix(0x2e22d0);Matrix(hero+0x14,0,{.1f,.2f,.3f});c=Context();c.esi=node;c.edi=tree+0x50;c.ebp=hero+0x14;c.ebx=1;
        const auto pose=guest;const auto posecpu=c;DirectionalRootPose(c,guest.data(),tree,0x2e22d0);CHECK(pose==guest&&std::memcmp(&posecpu,&c,sizeof(c))==0);
    }
    GaitSetup(3);native_hooks=false;const auto native=Step(1.f/60);CHECK(Near(std::hypot(native.delta.x,native.delta.z),2.710835614f/60));
    GaitSetup(3);const auto enhanced=Step(1.f/60);CHECK(enhanced.delta.z>0&&Near(enhanced.velocity.z,5.758424675f,.001f)&&native.delta.z<0);
    for(bool other_tree:{false,true}){
        GaitSetup(3);auto c=Context();c.ecx=tree+0x50+(other_tree?0x200:0);c.st[0]=1.f/60;
        W(stack,other_tree?0x130dd5u:0x130dd6u);W(stack+4,1.f/60);const auto before=guest;const auto cpu=c;
        MinorityShoulderDirectionalClock(c,guest.data());CHECK(before==guest&&std::memcmp(&cpu,&c,sizeof(c))==0);
    }
    GaitSetup(3);W(state+8,0x200au);W(controller+4,0x40000u);const auto armed=Step(1.f/60);CHECK(Near(armed.velocity.z,5.758424675f,.001f));
    std::puts("PASS23shared clock/root exclusions for retail/privatearmed/privateunarmed plus unrelated caller/tree, exact no-op guest/CPU, nativepad/off/pause/attacks/carry/jump and omitted-hook negative; proven armed lower gait accepted");
}
void CrouchTravel(){
    for(bool armed:{false,true})for(bool blend:{false,true})for(unsigned hz:{30u,60u})for(unsigned key=0;key<8;++key){
        GaitSetup(4,blend);W(controller+4,armed?0x21d8040u:0x2008000u);W(state+8,0x600eu);W(gait_clip+0x14,59u);
        const float angle=key*.7853981633974483f;const MoveVector travel{std::sin(angle),0,std::cos(angle)};
        Matrix(hero+0x14,.7f,{2,3,4});W(state+0x2c,travel);
        const auto initial=guest;native_hooks=false;const auto baseline=Step(1.f/hz);
        guest=initial;native_hooks=true;const auto result=Step(1.f/hz);
        const float distance=std::hypot(baseline.delta.x,baseline.delta.z);
        CHECK(Near(result.delta.x,travel.x*distance)&&Near(result.delta.z,travel.z*distance));
        CHECK(result.time==baseline.time&&result.rotation==baseline.rotation&&Near(result.delta.y,baseline.delta.y));
        CHECK(Near(result.velocity.x,travel.x*distance*hz,.001f)&&Near(result.velocity.z,travel.z*distance*hz,.001f));
    }
    GaitSetup(4);W(controller+4,0x40000u);W(state+8,0x600eu);W(gait_clip+0x14,59u);
    float pace=0;CHECK(DirectionalGait(guest.data(),tree,pace,true)&&pace==1);
    CHECK(!DirectionalGait(guest.data(),tree,pace));
    W(gait_clip+0x14,58u);CHECK(!DirectionalGait(guest.data(),tree,pace,true));
    W(gait_clip+0x14,59u);W(gait_keys+28,2.f);CHECK(!DirectionalGait(guest.data(),tree,pace,true));
    std::puts("PASS64 original Nicki crouch root cases: captured armed/unarmed controller flags,eight directions,30/60Hz,single/blend; original clock/Y/rotation/distance retained; wrong shape excluded");
}
void NickiTravel(){
    unsigned cases=0;
    for(unsigned which=5;which<9;++which)for(bool armed:{false,true})for(bool blend:{false,true})for(unsigned hz:{30u,60u})for(unsigned key=0;key<8;++key){
        GaitSetup(which,blend);W(controller+4,armed?0x40000u:0u);W(state+8,armed?0x200au:0x2002u);W(gait_clip+0x14,64u);
        const float angle=float(key)*.7853981633974483f;const MoveVector travel{std::sin(angle),0,std::cos(angle)};
        W(state+0x2c,travel);const auto before=guest;keyboard_move=false;const auto baseline=Step(1.f/hz);guest=before;keyboard_move=true;
        const auto result=Step(1.f/hz);const float distance=std::hypot(baseline.delta.x,baseline.delta.z);
        CHECK(distance>0&&Near(result.delta.x,travel.x*distance)&&Near(result.delta.z,travel.z*distance));
        CHECK(result.time==baseline.time&&result.rotation==baseline.rotation&&Near(result.delta.y,baseline.delta.y));++cases;
    }
    std::printf("PASS %u Nicki cardinal/diagonal native root cases, armed/unarmed,30/60Hz,single/blend; authored speed retained\n",cases);
}
int main(){LoadOriginal();ClockContract();NativeTravel();WrapsAndTransitions();GuardCases();CrouchTravel();NickiTravel();}
