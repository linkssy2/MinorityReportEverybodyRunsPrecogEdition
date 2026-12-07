#include "../src/game/shoulder_lock_aim.cpp"
#include <algorithm>
#include <cstdio>
#include <limits>
#include <vector>
using shoulder_lock_aim::Vector;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t hero=0x6000,controller=0xa000,registry=0x10000,input=0xb000,weapon=0xc000;
bool native_hooks=true,owner_valid=true,allocation_failure=false;
MinorityLockView view{MinorityLockMode::Free,hero,controller,0,0,1};
unsigned queries=0,free_emits=0,target_emits=0,commits=0,visibility_checks=0;
uint32_t blocked_target=0,emitted_target=0;
uint32_t dirty_target=0;unsigned max_native_candidates=0,previsibility_checks=0;
namespace mem{bool IsCommitted(uint32_t a){return a>=0x1000&&a<0x400000;}}
namespace logx{void Write(Level,const char*,...){}}
bool MinorityShoulderLockView(uint8_t*,uint32_t h,uint32_t c,MinorityLockView& out){out=view;return owner_valid&&h==hero&&c==controller;}
void MinorityShoulderLockCommit(uint8_t*,uint32_t h,uint32_t target){CHECK(h==hero);++commits;view.target=target;view.mode=target?MinorityLockMode::Locked:MinorityLockMode::Free;}
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
bool MinorityShoulderLockVisibleFrom(X86Context& c,uint8_t*,uint32_t h,uint32_t t,uint32_t origin){
    CHECK(h==hero&&origin==c.esp+0xbc);++previsibility_checks;
    max_native_candidates=std::max(max_native_candidates,R<unsigned>(c.esp+0x28));
    return t!=blocked_target;
}
#include "../analysis/shoulder_lock_aim_native_fixture.inc"
X86_FUNC(sub_0001EF00){x87_push(ctx,1.0);ctx.esp+=4;}
X86_FUNC(sub_000293D0){ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_0002A8E0){CHECK(ctx.ecx==hero&&R<uint32_t>(ctx.esp+4)==1);ctx.eax=weapon;ctx.esp+=8;}
X86_FUNC(sub_0002AB30){uint32_t out=R<uint32_t>(ctx.esp+4);W(out,R<Vector>(R<uint32_t>(ctx.ecx+0x54)+0x30));ctx.eax=out;ctx.esp+=8;}
X86_FUNC(sub_0002DEF0){ctx.eax=R<uint32_t>(ctx.esp+4)!=hero;ctx.esp+=8;}
X86_FUNC(sub_00035C20){if(ctx.ecx==dirty_target){W(dirty_target+0x44,Vector{0,0,1});dirty_target=0;}ctx.esp+=4;}
X86_FUNC(sub_0003E950){uint32_t out=R<uint32_t>(ctx.esp+4);W(out,Vector{-1,0,0});ctx.eax=out;ctx.esp+=12;}
X86_FUNC(sub_000503C0){W(R<uint32_t>(ctx.esp+4),std::array<float,2>{127,0});ctx.esp+=12;}
X86_FUNC(sub_000573E0){CHECK(R<uint32_t>(ctx.esp+4)==hero);++target_emits;emitted_target=R<uint32_t>(ctx.esp+8);CHECK(emitted_target||!native_hooks);ctx.esp+=12;}
X86_FUNC(sub_00057730){CHECK(R<uint32_t>(ctx.esp+4)==hero);++free_emits;ctx.esp+=8;}
X86_FUNC(sub_000596B0){CHECK(false);}
X86_FUNC(sub_000C48C0){ctx.eax=0xabcdef;ctx.esp+=16;}
X86_FUNC(sub_000DA270){uint32_t out=R<uint32_t>(ctx.esp+4);W(out,Vector{});ctx.eax=out;ctx.esp+=4;}
X86_FUNC(sub_000E5600){ctx.eax=weapon;ctx.esp+=4;}
X86_FUNC(sub_00153EC0){++visibility_checks;if(native_hooks)CHECK(R<uint32_t>(ctx.esp+0x34)==1);ctx.eax=ctx.esi==blocked_target;ctx.esp+=12;}
X86_FUNC(sub_001F2740){ctx.esp+=4;}
X86_FUNC(sub_001F2F25){CHECK(allocation_failure);ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_001F346C){X87_ST(0)=std::acos(std::clamp(X87_ST(0),-1.0,1.0));ctx.esp+=4;}
void x86_icall(X86Context& c,uint8_t* b,uint32_t address){
    switch(address){
    case 0xf7ba0:sub_000F7BA0(c,b);return;case 0x11270:sub_00011270(c,b);return;
    case 0xf6ca0:sub_000F6CA0(c,b);return;case 0x56310:sub_00056310(c,b);return;
    case 0x599a0:++queries;sub_000599A0(c,b);return;
    case 0x35c20:sub_00035C20(c,b);return;
    default:std::fprintf(stderr,"unexpectedcall%x\n",address);CHECK(false);
    }
}
void Entity(uint32_t entity,unsigned slot,Vector pos){
    uint32_t handle=0x2000+slot*8;W(entity+0x134,handle);W(registry+0xa0+slot*8,entity);W(registry+0xa4+slot*8,1u);
    W(entity+0x54,entity+0x14);W(entity+0x44,pos);W(entity+0x34,Vector{0,0,-1});
    W(entity+0x130,entity+0x1000);W(entity+0x144,0x800000u);W(entity+0x154,100.f);
    W(entity+0x140,entity+0x2000);W(entity+0x2000+0x38,1.f);
}
void Candidates(std::initializer_list<uint32_t> list){
    for(uint32_t e:{0x30000u,0x34000u,0x38000u})W(e+0x144,std::find(list.begin(),list.end(),e)==list.end()?0u:0x800000u);
    uint32_t node=0x20000;W(controller+0x1b8,list.size()?node:controller+0x1bc);W(controller+0x1bc,0u);
    for(uint32_t e:list){W(node,node+0x10);W(node+8,R<uint32_t>(e+0x134));node+=0x10;}W(node,0u);
}
void Setup(){
    std::fill(guest.begin(),guest.end(),0);LoadNativeConstants();shoulder_lock_aim::scope={};
    native_hooks=owner_valid=true;allocation_failure=false;view={MinorityLockMode::Free,hero,controller,0,0,1};
    queries=free_emits=target_emits=commits=visibility_checks=0;blocked_target=emitted_target=dirty_target=0;max_native_candidates=previsibility_checks=0;
    W(0x2db9f8,registry);W(0x2dc084,input);W(0x2dc0bc,1.5707963f);W(0x2dc0c4,3.1415926f);
    Entity(hero,1,{0,0,0});Entity(0x30000,2,{0,0,10});Entity(0x34000,3,{0,0,-3});Entity(0x38000,4,{4,0,8});
    W(hero+0x13c,controller);W(hero+0x140,0x9000u);W(0x9110,100.f);W(weapon+0x54,weapon+0x14);W(weapon+0x44,Vector{0,1,0});
    W(controller+4,0x40000u);W(controller+0x14,controller+0x18);W(controller+0x18,0u);W(controller+0x1c,controller+0x14);
    W(0x2e1754,0x40000u);W(0x40020,1u);W(0x40024,2u); // Native group2 contains target0 and free-aim21.
    W(0x2e195c,0x50000u);W(0x50000,0x50020u);W(0x50004,0x50024u);W(0x50020,0x50100u);
    W(0x50100,0x44u);W(0x50108,uint16_t(32));W(0x50114,0x60004u);
    for(unsigned i=0;i<32;++i)W(0x60004+i*0x100,i==31?0u:0x60104+i*0x100);
    Candidates({0x34000,0x30000,0x38000});
}
X86Context Context(){X86Context c{};c.esp=0x18000;c.fcw=0x27f;c.ebx=0x12345678;c.esi=0x23456789;c.edi=0x34567890;c.ebp=0x45678901;return c;}
void Step(){auto c=Context();const auto before=c;c.ecx=controller;W(c.esp,0xfffffff0u);W(c.esp+4,hero);W(c.esp+8,0x19000u);W(0x19000,Vector{});
    sub_0005B060(c,guest.data());CHECK(c.esp==before.esp+12);CHECK(c.ebx==before.ebx&&c.esi==before.esi&&c.edi==before.edi&&c.ebp==before.ebp);CHECK(!shoulder_lock_aim::scope.base);}
uint32_t Goal(uint32_t type){auto c=Context();c.ecx=controller+4;W(c.esp,0xfffffff0u);W(c.esp+4,type);sub_000F7BA0(c,guest.data());return c.eax;}
void Modes(){
    Setup();Step();CHECK(free_emits==1&&target_emits==0&&queries==0);CHECK(Goal(0x21)&&!Goal(0));
    const auto available=R<uint16_t>(0x50108);Step();CHECK(free_emits==2&&R<uint16_t>(0x50108)==available&&queries==0);
    view.mode=MinorityLockMode::Acquire;Step();CHECK(queries==1&&commits==1&&view.target==R<uint32_t>(0x34134));CHECK(target_emits==1&&emitted_target==0x34000&&!Goal(0x21));
    W(0x34044,Vector{5,0,-4});Step();CHECK(queries==1&&target_emits==2&&emitted_target==0x34000);CHECK(R<Vector>(Goal(0)+0x14).z==-4);
    view.mode=MinorityLockMode::Free;view.target=0;Step();CHECK(!Goal(0)&&Goal(0x21)&&free_emits==3&&queries==1);
}
void Acquisition(){
    for(unsigned mode=0;mode<3;++mode){Setup();view.mode=MinorityLockMode::Acquire;view.x=1;view.z=0;W(0x30044,Vector{10,0,0});W(0x38044,Vector{8,0,2});
        if(mode==1)W(controller+0xc,0x2000000u);if(mode==2)W(input+0x130,uint8_t(1));
        Step();CHECK(view.target==R<uint32_t>(0x34134));CHECK(target_emits==1&&visibility_checks>0);}
    Setup();view.mode=MinorityLockMode::Acquire;blocked_target=0x34000;Step();CHECK(view.target==R<uint32_t>(0x38134));
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x34000});Step();CHECK(view.target==R<uint32_t>(0x34134)&&target_emits==1);
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x30000});W(0x30154,0.f);Step();CHECK(!view.target&&free_emits==1);
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x30000});W(registry+0xa4+2*8,2u);Step();CHECK(!view.target&&free_emits==1);
    Setup();view={MinorityLockMode::Locked,hero,controller,R<uint32_t>(0x30134),0,1};blocked_target=0x30000;Step();CHECK(!Goal(0)&&free_emits==1&&queries==1&&view.target);
    blocked_target=0;Step();CHECK(Goal(0)&&target_emits==1&&emitted_target==0x30000&&queries==2);
    Setup();view.mode=MinorityLockMode::Acquire;W(0x34044,Vector{0,20,-3});Step();CHECK(view.target==R<uint32_t>(0x38134)); // Actual3D distance, not horizontal only.
    Setup();view.mode=MinorityLockMode::Acquire;W(0x30044,Vector{0,0,10});W(0x34044,Vector{0,0,-10});W(0x38044,Vector{10,0,0});Step();CHECK(view.target==R<uint32_t>(0x30134)); // Equal distances keep registry order.
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x30000});W(0x30044,Vector{0,0,101});Step();CHECK(!view.target&&free_emits==1); // Original positive distance-score boundary.
    Setup();view.mode=MinorityLockMode::Acquire;W(0x30044,Vector{0,0,2});W(0x30154,1.f);W(0x32038,.001f);Step();CHECK(view.target==R<uint32_t>(0x30134)); // Health/tuning score cannot favor a farther live enemy.
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x30000});W(0x9110,std::numeric_limits<float>::quiet_NaN());Step();CHECK(!view.target&&free_emits==1);
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x30000});W(0x30044,Vector{std::numeric_limits<float>::infinity(),0,0});Step();CHECK(!view.target&&free_emits==1);
}
void BodyStates(){
    // Body+30 is a native enum indexing 46 state slots, not a 32-bit action mask.
    for(uint32_t state=0;state<0x2e;++state){
        Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x34000});W(0x35030,state);
        Step();CHECK(view.target==R<uint32_t>(0x34134)&&target_emits==1&&visibility_checks>0);
        W(0x35030,(state+1)%0x2e);Step();CHECK(target_emits==2&&queries==1&&view.target==R<uint32_t>(0x34134));
    }
    for(uint32_t state:{0x2eu,0xffffffffu}){
        Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x34000});W(0x35030,state);
        Step();CHECK(!view.target&&free_emits==1&&!target_emits&&!visibility_checks);
    }
}
void PrivateEnumeration(){
    Setup();view.mode=MinorityLockMode::Acquire;W(controller+0x44,UINT32_MAX);W(controller+0x1b8,controller+0x1bc);
    const auto cache=std::vector<uint8_t>(guest.begin()+controller,guest.begin()+controller+0x200);
    Step();CHECK(view.target==R<uint32_t>(0x34134)&&queries==1&&target_emits==1);
    CHECK(R<uint32_t>(controller+0x44)==UINT32_MAX&&R<uint32_t>(controller+0x1b8)==controller+0x1bc);
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({0x30000});dirty_target=0x30000;W(0x30044,Vector{0,0,300});Step();CHECK(view.target==R<uint32_t>(0x30134)&&!dirty_target);
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({});
    for(unsigned slot=10;slot<210;++slot)Entity(0x80000+(slot-10)*0x3000,slot,{0,0,float(220-slot)*.1f});
    blocked_target=0x80000+199*0x3000;Step();CHECK(view.target==R<uint32_t>(blocked_target-0x3000+0x134)&&max_native_candidates<=1&&previsibility_checks>=199);
    Setup();view.mode=MinorityLockMode::Acquire;Candidates({});
    for(unsigned slot=0;slot<1024;++slot){
        if(slot==1)continue;const uint32_t e=0x80000+slot*0x200,h=0x2000+slot*8;
        W(registry+0xa0+slot*8,e);W(registry+0xa4+slot*8,1u);W(e+0x134,h);
        W(e+0x54,e+0x14);W(e+0x44,Vector{0,0,float(1024-slot)*.05f});
        W(e+0x130,0x70000u);W(e+0x140,0x71000u);W(e+0x144,0x800000u);W(e+0x154,100.f);
    }
    W(0x71038,1.f);blocked_target=0x80000+1023*0x200;Step();
    CHECK(view.target==R<uint32_t>(blocked_target-0x200+0x134)&&max_native_candidates<=1&&previsibility_checks==1023);
    Setup();view.mode=MinorityLockMode::Acquire;W(0x34144,0x4800000u);Step();CHECK(view.target==R<uint32_t>(0x38134)); // Native special-target flag requires its original exception.
}
void FailureAndScope(){
    Setup();allocation_failure=true;W(0x50114,0u);auto low=std::vector<uint8_t>(guest.begin(),guest.begin()+0x1000);Step();CHECK(!Goal(0)&&!Goal(0x21)&&!free_emits&&!target_emits);CHECK(std::equal(low.begin(),low.end(),guest.begin()));
    Setup();view.mode=MinorityLockMode::Acquire;allocation_failure=true;W(0x50114,0u);Step();CHECK(!Goal(0)&&!Goal(0x21)&&!view.target);
    Setup();auto c=Context();c.esp=0x18000;W(c.esp+0x30,hero);W(c.esp+0x14,controller);
    std::fill(guest.begin()+c.esp-0x6000,guest.begin()+c.esp,0xa5);const auto scratch=std::vector<uint8_t>(guest.begin()+c.esp-0x6000,guest.begin()+c.esp);auto before=c;
    CHECK(MinorityShoulderLockFirearm(c,guest.data()));before.edi=0;before.esi=controller;CHECK(!std::memcmp(&before,&c,sizeof(c)));
    CHECK(std::equal(scratch.begin(),scratch.end(),guest.begin()+c.esp-0x6000));CHECK(!shoulder_lock_aim::scope.base);
    for(unsigned n=0;n<3;++n){Setup();c=Context();W(c.esp+0x30,n==1?0x30000:hero);W(c.esp+0x14,controller);if(n==0)owner_valid=false;if(n==2)view.mode=MinorityLockMode::Native;
        const auto bytes=guest;before=c;CHECK(!MinorityShoulderLockFirearm(c,guest.data()));CHECK(guest==bytes&&!std::memcmp(&before,&c,sizeof(c)));}
    Setup();c=Context();c.edi=hero;c.esi=0x34000;W(c.esp+0x34,controller);const auto bytes=guest;before=c;
    CHECK(!MinorityShoulderLockGunCandidate(c,guest.data()));MinorityShoulderLockGunDistance(c,guest.data());MinorityShoulderLockGunList(c,guest.data());CHECK(!MinorityShoulderLockGunReady(c,guest.data()));CHECK(!MinorityShoulderLockFreeAllocation(c,guest.data()));CHECK(guest==bytes&&!std::memcmp(&before,&c,sizeof(c)));
    shoulder_lock_aim::scope={guest.data(),0xffff0000u,0xffffffffu,view};c.esp=0xfffffff0u;before=c;
    MinorityShoulderLockGunDistance(c,guest.data());CHECK(guest==bytes&&!std::memcmp(&before,&c,sizeof(c)));shoulder_lock_aim::scope={};
    Setup();native_hooks=false;Step();CHECK(Goal(0)&&target_emits==1&&!free_emits&&!commits); // Original omitted-hook route automatically targets.
}
int main(){Modes();Acquisition();BodyStates();PrivateEnumeration();FailureAndScope();std::puts("PASS actual native firearm routing/acquisition/goal allocation/refresh/free transition; independent registry enumeration with unavailable awareness cache, >96 candidates and blocked closest, dirty transform, native special target flags; all46 states, nearest3D visibility/stable registry ties/range/health, manual retention, allocation failure, 24KB stack/CPU guards");}
