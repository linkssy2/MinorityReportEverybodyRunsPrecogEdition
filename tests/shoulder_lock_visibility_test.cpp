#include "../src/game/shoulder_lock_visibility.cpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
using shoulder_lock_visibility::Point;
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t hero=0x6000,target=0x8000,prop=0xa000,world=0xc000,region=0xd000;
constexpr uint32_t region_data=0xe000,objects=0xf000,table=0x20000,collider=0x21000;
bool world_blocked=false,prop_blocked=false,uncommitted=false;
unsigned world_queries=0,entity_queries=0;
Point expected_origin{1,1.5f,2};
namespace mem{bool IsCommitted(uint32_t a){return !uncommitted&&a>=0x1000&&a<0x400000;}}
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
#include "../analysis/shoulder_lock_visibility_native_fixture.inc"
X86_FUNC(sub_00035C20){ctx.esp+=4;}
X86_FUNC(sub_0002A8E0){CHECK(false);}
X86_FUNC(sub_00030F20){CHECK(false);}
X86_FUNC(sub_00035E00){CHECK(false);}
X86_FUNC(sub_00153830){
    CHECK(R<uint32_t>(ctx.esp+4)==region_data);
    W(ctx.ecx,0u);W(ctx.ecx+4,0u);W(ctx.ecx+8,objects+12);W(ctx.ecx+12,objects);
    ctx.esp+=16;
}
X86_FUNC(sub_00185560){
    CHECK(ctx.ecx==world+0x800);++world_queries;
    auto a=R<Point>(R<uint32_t>(ctx.esp+4)),b=R<Point>(R<uint32_t>(ctx.esp+8));
    CHECK(a.x==expected_origin.x&&a.y==expected_origin.y&&a.z==expected_origin.z);CHECK(b.x==3.f&&b.y==1.4f&&b.z==2.f);
    ctx.eax=world_blocked;ctx.esp+=20;
}
X86_FUNC(sub_00146180){
    ++entity_queries;CHECK(R<uint32_t>(ctx.esp+12)==prop);
    CHECK(R<uint32_t>(ctx.esp+24)==0&&R<uint32_t>(ctx.esp+28)==0);
    ctx.eax=prop_blocked;ctx.esp+=4; // Original cdecl caller releases its seven arguments.
}
void x86_icall(X86Context& c,uint8_t* b,uint32_t address){
    switch(address){
    case 0x2ab30:sub_0002AB30(c,b);return;case 0x5b800:sub_0005B800(c,b);return;
    case 0x153ec0:sub_00153EC0(c,b);return;case 0x153810:sub_00153810(c,b);return;
    case 0x600100:CHECK(c.ecx==hero);c.eax=region;c.esp+=4;return;
    case 0x600104:c.eax=collider;c.esp+=4;return;
    case 0x600108:c.eax=2;c.esp+=4;return;
    default:std::fprintf(stderr,"call%x\n",address);CHECK(false);
    }
}
void Setup(){
    std::fill(guest.begin(),guest.end(),0);LoadVisibilityConstants();
    world_blocked=prop_blocked=uncommitted=false;world_queries=entity_queries=0;expected_origin={1,1.5f,2};
    W(0x2dafe8,world);W(world+0x10c,world+0x800);W(table+0x188,0x600100u);W(table+0xa4,0x600104u);
    W(collider,collider+0x100);W(collider+0x134,0x600108u);
    for(uint32_t e:{hero,target,prop}){W(e,table);W(e+0x54,e+0x14);W(e+0x5c,5u);W(e+0x134,e==hero?8u:e==target?16u:24u);}
    W(hero+0x44,Point{1,1.5f,2});W(target+0x44,Point{3,1.4f,2});
    W(region,region+0x100);W(region+0x100,region+0x100);W(region+4,region_data);W(region_data+0x138,1u);
    W(objects,hero);W(objects+4,target);W(objects+8,prop);
}
bool Visible(uint32_t original_from=0){
    X86Context c{};c.esp=0x18000;c.fcw=0x27f;c.eax=0x12345678;c.ebp=0xfedcba98;c.cf=c.zf=1;
    std::fill(guest.begin()+c.esp-0x2100,guest.begin()+c.esp+0x100,0xa5);
    const auto scratch=std::vector<uint8_t>(guest.begin()+c.esp-0x2100,guest.begin()+c.esp+0x100);const auto before=c;
    bool result=original_from?MinorityShoulderLockVisibleFrom(c,guest.data(),hero,target,original_from):MinorityShoulderLockVisible(c,guest.data(),hero,target);
    CHECK(!std::memcmp(&c,&before,sizeof(c)));CHECK(std::equal(scratch.begin(),scratch.end(),guest.begin()+c.esp-0x2100));CHECK(!R<uint32_t>(0x2df818));return result;
}
int main(){
    Setup();CHECK(Visible()&&world_queries==1&&entity_queries==1);
    Setup();world_blocked=true;CHECK(!Visible()&&world_queries==1&&!entity_queries);
    Setup();prop_blocked=true;CHECK(!Visible()&&entity_queries==1);
    Setup();prop_blocked=true;W(prop+0x84,0xeu);CHECK(Visible()&&!entity_queries);
    Setup();prop_blocked=true;W(prop+0x146,uint8_t(1));CHECK(Visible()&&!entity_queries);
    Setup();W(objects+8,hero);prop_blocked=true;CHECK(Visible()&&!entity_queries);
    Setup();W(target+0x44,Point{std::numeric_limits<float>::quiet_NaN(),1,2});CHECK(!Visible()&&!world_queries);
    Setup();uncommitted=true;CHECK(!Visible()&&!world_queries);
    Setup();expected_origin={2,2.5f,4};W(0x22000,expected_origin);CHECK(Visible(0x22000)&&world_queries==1);
    std::puts("PASS actual native lock visibility constructor/endpoints/world query/entity traversal/self and target exclusions; blocked/clear, ignored props, nonfinite input and full scratch/CPU restoration");
}
