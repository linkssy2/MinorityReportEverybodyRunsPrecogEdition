#include "../src/game/physics.cpp"
void MinorityEnemyAmmoDrop(X86Context&,uint8_t*);
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x1000000);
constexpr uint32_t entity=0x6000,hero=0x7000,body=0x8000,props=0x9000,physical=0xa000,component=0xb000;
constexpr uint32_t controller=0x16000,manager=0x18000,registry=0x20000,stack=0x38000;
constexpr uint32_t bone_start=0x40000,link_start=0x50000,world=0x60000,task=0x61000;
constexpr uint32_t entity_handle=0x2010,vt=0x62000,publish_vector=0x63000,solver_vector=0x64000;
bool enabled=true,allocation_failure=false,robot_hook_enabled=true;
uint32_t denied_page=UINT32_MAX,next_allocation=0x100000;
unsigned system_allocations=0,frees=0,death_notifications=0,shutdowns=0,pose_publications=0,rest_requests=0,log_rows=0,finite_writes=0;
template<class T>void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){CHECK(a+sizeof(T)<=guest.size());T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
namespace pc{bool PersistentPhysicsEnabled(){return enabled;}}
namespace mem{bool IsCommitted(uint32_t a){return a>=0x1000&&a<guest.size()&&a!=denied_page;}}
namespace logx{void Write(Level,const char*,...){++log_rows;}}
void x86_trap(X86Context&,uint32_t pc,const char* why){std::fprintf(stderr,"native trap %08x: %s\n",pc,why);std::exit(90);}
#include "../analysis/robot_ragdoll_native_fixture.inc"

uint32_t Allocate(uint32_t bytes){CHECK(bytes&&bytes<0x20000);uint32_t p=next_allocation;next_allocation=(next_allocation+bytes+15)&~15u;CHECK(next_allocation<guest.size());return p;}
X86_FUNC(sub_001F2F37){const auto bytes=R<uint32_t>(ctx.esp+4);if(bytes==0x353c){++system_allocations;ctx.eax=allocation_failure?0:Allocate(bytes);}else ctx.eax=Allocate(bytes);ctx.esp+=4;}
X86_FUNC(sub_00012F30){ctx.eax=Allocate(R<uint32_t>(ctx.esp+4));ctx.esp+=4;}
X86_FUNC(sub_001F2BCD){CHECK(R<uint32_t>(ctx.esp+4));++frees;ctx.esp+=4;}
X86_FUNC(sub_001F2BDB){CHECK(false);}
X86_FUNC(sub_001F3170){const auto ret=R<uint32_t>(ctx.esp);ctx.esp-=ctx.eax;W(ctx.esp,ret);ctx.esp+=4;}
X86_FUNC(sub_001F346C){X87_ST(0)=std::acos(std::clamp(X87_ST(0),-1.0,1.0));ctx.esp+=4;}
X86_FUNC(sub_000B49A0){CHECK(R<uint32_t>(ctx.esp+4)==0x14);ctx.eax=Allocate(0x14);ctx.esp+=12;}
X86_FUNC(sub_00029390){CHECK(ctx.ecx==entity);ctx.eax=controller;ctx.esp+=4;}
X86_FUNC(sub_0002D900){CHECK(ctx.ecx==entity);++death_notifications;ctx.esp+=4;}
X86_FUNC(sub_000C6250){CHECK(R<uint32_t>(ctx.esp+4)==entity);++shutdowns;ctx.esp+=8;}
X86_FUNC(sub_000BB5B0){CHECK(R<uint32_t>(ctx.esp+4)==entity);ctx.esp+=12;}
X86_FUNC(sub_001F3154){ctx.esp+=4;}
X86_FUNC(sub_00035C20){CHECK(ctx.ecx==entity||(ctx.ecx>=bone_start&&ctx.ecx<bone_start+36*0x200));ctx.esp+=4;}
X86_FUNC(sub_00139CE0){CHECK(R<uint32_t>(ctx.esp+4)==entity);++rest_requests;ctx.esp+=4;}
X86_FUNC(sub_00032FE0){CHECK(ctx.ecx==physical);ctx.esp+=4;}
X86_FUNC(sub_0013A7D0){++pose_publications;ctx.esp+=4;}
#define UNUSED(a) X86_FUNC(sub_##a){std::fprintf(stderr,"unexpected boundary " #a "\n");CHECK(false);}
UNUSED(0002A540) UNUSED(000BB630) UNUSED(000E2190) UNUSED(000F7C00) UNUSED(00106E50) UNUSED(00112BD0)
UNUSED(00139FC0) UNUSED(0013A960)
UNUSED(00035BE0)
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t target){
    if(RobotNativeDispatch(ctx,base,target))return;
    if(target==0x700001){CHECK(ctx.ecx==controller);ctx.eax=2;ctx.esp+=4;return;}
    if(target==0x700002){CHECK(ctx.ecx==entity);ctx.esp+=12;return;}
    std::fprintf(stderr,"unexpected virtual %08x ecx=%08x ret=%08x\n",target,ctx.ecx,R<uint32_t>(ctx.esp));CHECK(false);
}
X86Context Context(uint32_t object){X86Context c{};c.esp=stack;c.ecx=object;c.fcw=0x27f;c.ebx=0x12345678;c.esi=0x23456789;c.edi=0x3456789a;c.ebp=0x456789ab;W(stack,0xfffffff0u);return c;}
void Returned(const X86Context& c,unsigned n){CHECK(c.esp==stack+4+n*4&&c.ebx==0x12345678&&c.esi==0x23456789&&c.edi==0x3456789a&&c.ebp==0x456789ab&&c.top==0&&c.fcw==0x27f);}
uint32_t BoneAddress(unsigned i){return i?bone_start+i*0x200:entity;}
void Rig(){
    for(unsigned i=0;i<36;++i){const uint32_t node=BoneAddress(i),link=link_start+i*0x20;
        const uint32_t matrix=i?node+0x140:node+0x14;
        W(node+0xc,link);W(node+0x54,matrix);W(node+0x108,uint16_t(i?i-1:0xffff));W(node+0x5c,0xffffffffu);
        for(unsigned k=0;k<16;++k)W(node+0x14+k*4,robot_rest[i][k]);
        if(i){const uint32_t parent=BoneAddress(robot_parents[i]);W(link+8,parent);uint32_t p=R<uint32_t>(parent+0xc),first=R<uint32_t>(p+0xc);
            if(!first)W(p+0xc,node);else{uint32_t previous=first;while(R<uint32_t>(R<uint32_t>(previous+0xc)+0x10))previous=R<uint32_t>(R<uint32_t>(previous+0xc)+0x10);W(R<uint32_t>(previous+0xc)+0x10,node);}
            auto c=Context(node+0x14);W(stack+4,matrix);W(stack+8,R<uint32_t>(parent+0x54));sub_000B01F0(c,guest.data());Returned(c,2);
        }
        for(unsigned k=0;k<3;++k)if(std::fabs(R<float>(matrix+0x30+k*4)-robot_world_positions[i][k])>=0.00001f){
            std::fprintf(stderr,"rig node%u %s axis%u native%.8f expected%.8f\n",i,robot_names[i],k,R<float>(matrix+0x30+k*4),robot_world_positions[i][k]);CHECK(false);
        }
        for(unsigned k=0;k<10;++k)if(!std::strcmp(robot_names[i],robot_key_names[k])){W(node+0x5c,robot_keys[k]);W(component+0x508+k*4,node);}
    }
    for(unsigned k=0;k<10;++k)CHECK(R<uint32_t>(component+0x508+k*4));
}
void Setup(){
    std::fill(guest.begin(),guest.end(),0);LoadRobotConstants();enabled=true;allocation_failure=false;denied_page=UINT32_MAX;next_allocation=0x100000;
    system_allocations=frees=death_notifications=shutdowns=pose_publications=rest_requests=log_rows=finite_writes=0;robot_ragdoll::activation={};
    W(0x2df858,0x1000u);W(0x1000,3u);W(0x1010,0x2000u);W(0x2000,0x2896e4u);W(0x200c,3u);
    W(0x2dafe8,world);W(world+0x110,hero);W(0x2dbc08,0x3000u);W(0x3040,world);
    W(0x2db9f8,registry);W(registry+0xb0,entity);W(registry+0xb4,1u);W(entity+0x134,entity_handle);
    W(entity+0x140,props);W(props+8,0x424f5431u);W(props+0x28,2u);W(entity+0x154,-666.f);W(entity+0x130,body);W(body+0x30,1u);W(body+0x130,0x20u);
    W(entity+0xb8,component);W(component+4,entity);W(entity+0x68,physical);W(physical+8,0x4005u);W(entity+0x13c,controller);
    W(controller,vt);W(vt+8,0x700001u);W(controller+0x14,controller+0x18);W(controller+0x1c,controller+0x14);W(controller+8,0x400u);
    W(entity,vt+0x100);W(vt+0x168,0x700002u);W(0x2dae7c,manager);W(manager,1u);W(manager+4,manager+8);W(manager+12,manager+4);
    W(0x2df818,0u);W(0x2e1340,0u);W(0x2ae1bc,uint8_t(0));W(0x2e0e4c,0u);W(0x2e0e50,0u);
    W(0x2e24ac,publish_vector);W(0x2e24b0,publish_vector);W(0x2e24b4,publish_vector+64);
    W(0x2e25c0,solver_vector);W(0x2e25c4,solver_vector);W(0x2e25c8,solver_vector+64);
    W(task+0x12,uint8_t(1));Rig();
    // Original component history refresh, with the accepted last animation dt.
    auto history=Context(component);sub_0013A320(history,guest.data());Returned(history,0);W(component+0x530,1.f/60);
}
void Death(){auto c=Context(task);W(stack+4,entity);W(stack+8,1.f/60);W(stack+12,2.f);sub_000BBF10(c,guest.data());Returned(c,3);}
void Pulse(float dt=1.f/60){auto c=Context(0);W(stack+4,dt);sub_0013C0A0(c,guest.data());CHECK(c.esp==stack+4);}
X86Context Callback(){auto c=Context(manager);c.esi=entity;W(stack+4,manager);W(stack+8,0xbc183u);W(stack+0xc,entity_handle);return c;}
void Noop(){auto c=Callback();const auto old=c;const auto bytes=guest;MinorityRobotCorpsePhysics(c,guest.data());CHECK(std::memcmp(&c,&old,sizeof(c))==0&&guest==bytes&&system_allocations==0&&!robot_ragdoll::activation.base);}
void RegisteredPose(){W(entity+0x144,0x04000000u);}
int main(int argc,char** argv){
    robot_hook_enabled=!(argc>1&&std::strcmp(argv[1],"--omit-activation")==0);
    Setup();Death();CHECK(system_allocations==1&&R<uint32_t>(component+0x534)&&rest_requests==1);
    const auto system=R<uint32_t>(component+0x534);CHECK(R<uint32_t>(system+0x20)==entity&&R<uint8_t>(system+0x18)==1&&R<uint32_t>(system+0x30)==10);
    CHECK(R<uint32_t>(publish_vector)==system&&R<uint32_t>(solver_vector)==system);
    CHECK(R<uint32_t>(body+0x30)==1&&R<uint32_t>(body+0x54)==0&&R<float>(entity+0x154)==-666.f&&shutdowns==1);
    CHECK(R<uint32_t>(entity+0x144)&0x04000000);Pulse();CHECK(pose_publications==1);Pulse(.2f);CHECK(pose_publications==2);
    CHECK(R<uint32_t>(system+0x50)==9&&R<uint32_t>(system+0x60)==4&&R<uint32_t>(system+0x70)==5&&R<uint32_t>(system+0x80)==1);
    CHECK(R<uint32_t>(system+0x1198+0x1d74)==35);CHECK(finite_writes>2000);
    const auto sample_count=finite_writes;
    for(unsigned i=1;i<36;++i)for(float x:R<std::array<float,16>>(R<uint32_t>(BoneAddress(i)+0x54)))CHECK(std::isfinite(x));
    // Duplicate native registration retains one corpse and the same native system.
    const auto corpse=R<uint32_t>(manager+4),allocations=next_allocation;
    auto again=Context(manager);W(stack,0xbc183u);W(stack+4,entity_handle);W(stack+8,2.f);sub_00011910(again,guest.data());Returned(again,2);
    CHECK(R<uint32_t>(manager+4)==corpse&&next_allocation==allocations&&system_allocations==1&&R<uint32_t>(component+0x534)==system);
    auto destroy=Context(component);sub_0013C810(destroy,guest.data());Returned(destroy,0);
    CHECK(!R<uint32_t>(component+0x534)&&!R<uint32_t>(publish_vector)&&!R<uint32_t>(solver_vector)&&frees>0);
    const auto publications=pose_publications;Pulse();CHECK(pose_publications==publications);
    std::printf("PASS original BOT1 death-task/corpse registration ->141580/141530/13C990:10 bodies,35 rig nodes,native constraint arrays, %u finite float writes; both native pose blends, one-system dedup, original destruction/unregister.\n",sample_count);
    Setup();allocation_failure=true;const auto zero_page=R<std::array<uint8_t,4096>>(0);Death();
    CHECK(system_allocations==1&&!R<uint32_t>(component+0x534)&&!R<uint32_t>(publish_vector)&&!R<uint32_t>(solver_vector));
    CHECK((zero_page==R<std::array<uint8_t,4096>>(0)&&shutdowns==1&&R<uint32_t>(manager+4)!=manager+8&&R<float>(entity+0x154)==-666.f));
    CHECK(!robot_ragdoll::activation.base);
    Setup();enabled=false;Death();CHECK(system_allocations==0&&!R<uint32_t>(component+0x534)&&shutdowns==1);
    // Direct callback also preserves all CPU state, including x87 and flags.
    Setup();RegisteredPose();auto c=Callback();const auto old=c;MinorityRobotCorpsePhysics(c,guest.data());CHECK(std::memcmp(&old,&c,sizeof(c))==0&&system_allocations==1);
    for(unsigned exclusion=0;exclusion<26;++exclusion){
        Setup();RegisteredPose();
        switch(exclusion){
        case 0:enabled=false;break;case 1:W(0x200c,5u);break;case 2:W(0x3040,world+4);break;case 3:W(world+0x110,entity);break;
        case 4:W(registry+0xb4,2u);break;case 5:W(entity+0x134,0x2018u);break;case 6:W(props+8,0x424f5432u);break;case 7:W(props+0x28,1u);break;
        case 8:W(entity+0x154,1.f);break;case 9:W(entity+0x154,std::numeric_limits<float>::quiet_NaN());break;
        case 10:W(entity+0x144,0u);break;case 11:W(entity+0x144,0x0c000000u);break;case 12:W(body+0x30,8u);break;case 13:W(body+0x54,0xd000u);break;
        case 14:W(body+0x130,0u);break;case 15:W(component+4,hero);break;case 16:W(component+0x534,0xe000u);break;
        case 17:W(component+0x508,0u);break;case 18:W(R<uint32_t>(component+0x508)+0x5c,1u);break;
        case 19:W(link_start+0x20+8,hero);break;case 20:W(R<uint32_t>(R<uint32_t>(component+0x508)+0x54),std::numeric_limits<float>::infinity());break;
        case 21:W(component+0x530,0.f);break;case 22:W(component+0x530,-1.f);break;case 23:W(component+0x530,std::numeric_limits<float>::quiet_NaN());break;
        case 24:W(component+0x288,std::numeric_limits<float>::infinity());break;case 25:denied_page=(stack-0x3000)&~(mem::kPage-1);break;
        }Noop();
    }
    Setup();RegisteredPose();c=Callback();W(stack+8,0x1234u);const auto bytes=guest;MinorityRobotCorpsePhysics(c,guest.data());CHECK(guest==bytes&&system_allocations==0);
    Setup();c=Context(component);c.edi=component;c.eax=0;const auto cpu=c;const auto memory=guest;
    CHECK(!MinorityRobotPhysicsAllocationFailed(c,guest.data()));robot_ragdoll::activation={guest.data(),component};
    CHECK(MinorityRobotPhysicsAllocationFailed(c,guest.data()));c.edi+=4;CHECK(!MinorityRobotPhysicsAllocationFailed(c,guest.data()));c.edi=component;c.eax=1;CHECK(!MinorityRobotPhysicsAllocationFailed(c,guest.data()));
    c=cpu;CHECK(std::memcmp(&cpu,&c,sizeof(c))==0&&guest==memory);robot_ragdoll::activation={};
    std::puts("PASS scoped allocator failure preserves native corpse/AI/health without system or null writes; off/native/26 ownership-history-stack exclusions no-op; CPU preserved; outside activation original failure branch unchanged.");
    std::puts("LIMIT: original constructor and native pose publication execute; ready rest resource/matrix refresh, allocator, AI notification and world collision solver are controlled. Robot falling/contact still needs live acceptance.");
}
