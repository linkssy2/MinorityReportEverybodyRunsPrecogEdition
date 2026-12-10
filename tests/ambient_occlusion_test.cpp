#include "../src/game/ambient_occlusion.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
namespace app {Settings& Get(){static Settings s;return s;}}
namespace pc {bool LensFlareEnabled(){return app::Get().lens_flare;}}
namespace mem {bool IsCommitted(uint32_t p){return p>=0x1000&&p<0x400000;}}
namespace logx {void Write(Level,const char*,...) {}}
unsigned calls=0;std::array<float,16> captured{};
namespace d3d {void ApplyAmbientOcclusion(const std::array<float,16>& p){++calls;captured=p;}}
std::vector<uint8_t> memory(0x400000);
template<class T>void W(uint32_t a,T value){std::memcpy(memory.data()+a,&value,sizeof(value));}
void Setup(){memory.assign(memory.size(),0);calls=0;app::Get().ambient_occlusion=true;
    W(0x2df858,0x10000u);W(0x10000,3u);W(0x10010,0x11000u);W(0x11000,0x2896e4u);W(0x1100c,3u);
    W(0x2dafe8,0x12000u);W(0x12110,0x13000u);W(0x2d98ac,0x14000u);
    W(0x141f4,0x15000u);
    std::array<float,16> p={1.1f,0,0,0,0,1.2f,0,0,0,0,1.001f,1,0,0,-.1001f,0};W(0x14040,p);
}
int main(){X86Context ctx{};ctx.eax=123;ctx.ecx=456;const auto cpu=ctx;
    CHECK(!MinorityHideLensFlare(ctx,nullptr));
    app::Get().lens_flare=false;CHECK(MinorityHideLensFlare(ctx,nullptr));
    CHECK(!std::memcmp(&ctx,&cpu,sizeof(ctx)));
    app::Get().lens_flare=true;
    Setup();const auto original=memory;MinorityAmbientOcclusionWorldPass(ctx,memory.data());CHECK(calls==1&&captured[0]==1.1f&&captured[11]==1);CHECK(original==memory&&!std::memcmp(&ctx,&cpu,sizeof(ctx)));
    Setup();app::Get().ambient_occlusion=false;MinorityAmbientOcclusionWorldPass(ctx,nullptr);CHECK(!calls);
    Setup();W(0x141f4,0u);W(0x141f8,0x16000u); // blended-only layer
    MinorityAmbientOcclusionWorldPass(ctx,memory.data());CHECK(!calls);
    W(0x141f8,0u);W(0x14108,0x17000u); // empty parent after its children
    MinorityAmbientOcclusionWorldPass(ctx,memory.data());CHECK(!calls);
    W(0x141f4,0x15000u);MinorityAmbientOcclusionWorldPass(ctx,memory.data());CHECK(calls==1);
    // A second opaque view in the same frame must still receive its own AO.
    W(0x14040,2.f);MinorityAmbientOcclusionWorldPass(ctx,memory.data());CHECK(calls==2&&captured[0]==2.f);
    for(unsigned bad=0;bad<7;++bad){Setup();
        if(bad==0)W(0x14250,uint8_t(1));
        if(bad==1)W(0x11016,uint8_t(2));
        if(bad==2)W(0x1100c,2u);
        if(bad==3)W(0x10000,2u);
        if(bad==4)W(0x11000,0u);
        if(bad==5)W(0x12110,0u);
        if(bad==6)W(0x2d98ac,0xfffffff0u);
        MinorityAmbientOcclusionWorldPass(ctx,memory.data());CHECK(!calls);
    }
    std::puts("PASS native AO routing: projection preserved, no guest/CPU writes, disabled/menu/orthographic/no-hero/invalid-owner exclusions");
}
