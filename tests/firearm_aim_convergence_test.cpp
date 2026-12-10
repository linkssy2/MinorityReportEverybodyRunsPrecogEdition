#include "cpu/x86_ops.h"
#include "../src/game/firearm_aim_convergence.cpp"
#include <vector>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
namespace mem {bool IsCommitted(uint32_t p){return p>=0x1000&&p<guest.size();}}
bool patched=false;
template<class T>void W(uint32_t p,T v){std::memcpy(guest.data()+p,&v,sizeof(v));}
template<class T>T R(uint32_t p){T v;std::memcpy(&v,guest.data()+p,sizeof(v));return v;}
X86_FUNC(sub_001365D0);X86_FUNC(sub_00136680);
X86_FUNC(sub_001F346C){X87_ST(0)=std::acos(X87_ST(0));ctx.esp+=4;}
constexpr uint32_t hero=0x10000,body=0x11000,proc=0x12000,registry=0x13000,world=0x14000,pair=0x15000,stack=0x18000;
void Setup(){
    W(0x2dafe8,world);W(world+0x110,hero);W(hero+0x130,body);W(body+0x140,proc);W(proc+4,hero);
    W(hero+0x134,8u);W(0x2db9f8,registry);W(registry+0xa8,hero);W(registry+0xac,0u);
    for(auto offset:{0x44u,0x64u}){W(proc+offset,pair);W(proc+offset+4,pair+64);}
    // Identical quaternion captured from the rifle's actual mixer.
    const float q[]={-.4095231890678406f,.9000439047813416f,-.041893307119607925f,.14249546825885773f};
    std::memcpy(guest.data()+pair+4,q,16);std::memcpy(guest.data()+pair+20,q,16);
    // CONSTANTS
}
bool Advance(float fps,uint32_t offset=0x44,uint32_t caller=0x12b3d3){
    X86Context c{};c.ecx=proc+offset;c.esp=stack;W(stack,caller);W(stack+4,1.f/fps);W(stack+8,4.f);
    sub_00136680(c,guest.data());CHECK(c.esp==stack+12);
    return R<uint8_t>(proc+offset+12)!=0;
}
int main(){
    Setup();patched=false;CHECK(Advance(60));CHECK(!Advance(900));
    CHECK(R<float>(proc+0x44+0x1c)>.017f); // Native false error despite equal poses.
    patched=true;
    for(float fps:{60.f,120.f,144.f,240.f,900.f,5000.f})for(auto offset:{0x44u,0x64u}){Setup();CHECK(Advance(fps,offset));}
    Setup();CHECK(!Advance(900,0x44,0x123456)); // Unrelated callers remain native.
    Setup();W(registry+0xac,1u);CHECK(!Advance(900)); // Stale registration rejected.
    Setup();float q[4]={std::cos(.25f),std::sin(.25f),0,0};W(pair+4,1.f);W(pair+8,0.f);W(pair+12,0.f);W(pair+16,0.f);
    std::memcpy(guest.data()+pair+20,q,16);CHECK(!Advance(900));
    CHECK(std::abs(R<float>(proc+0x60)-.25f)<.000001f); // Real angular difference retains its rate limit.
    Setup();X86Context c{};c.esi=proc+0x44;c.esp=stack;W(stack+4,0x12b3d3u);const auto cpu=c;
    MinorityFirearmAimConvergence(c,guest.data());CHECK(!std::memcmp(&cpu,&c,sizeof(c)));
    // LIVE MIXERS
    std::puts("PASS original aim helpers reproduce high-FPS false error; normalized-distance candidate settles identical captured poses 60..5000 FPS, preserves real-angle limit, CPU and owner/caller scope");
}
