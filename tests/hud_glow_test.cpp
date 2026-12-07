#include "../src/game/graphics_view.cpp"
#include "cpu/x86_ops.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
namespace app {Settings& Get(){static Settings s;return s;}float RenderAspect(){return 16.f/9;}}
namespace mem {bool IsCommitted(uint32_t p){return p>=0x1000&&p<0x400000;}}
namespace pc {bool LensFlareEnabled(){return app::Get().lens_flare;}}
namespace d3d {void ApplyAmbientOcclusion(const std::array<float,16>&){CHECK(false);}}
std::vector<uint8_t> guest(0x400000);
template<class T>void W(uint32_t a,T value){std::memcpy(guest.data()+a,&value,sizeof(value));}
template<class T>T R(uint32_t a){T value;std::memcpy(&value,guest.data()+a,sizeof(value));return value;}
void x86_trap(X86Context&,uint32_t,const char*){CHECK(false);}
void x86_icall(X86Context&,uint8_t*,uint32_t){CHECK(false);}
bool MinorityHideLensFlare(X86Context&,uint8_t*);
#include "../analysis/hud_glow_native_fixture.inc"
uint32_t allocation=0,queued=0;
X86_FUNC(sub_001F43A0){ctx.eax=1;ctx.esp+=4;}
X86_FUNC(sub_001E0FD0){ctx.eax=0x60000+allocation++*0x100;ctx.esp+=4;}
X86_FUNC(sub_001E1190){queued=R<uint32_t>(ctx.esp+12);ctx.esp+=4;}
int main(){
    auto* base=guest.data();X86Context ctx{};ctx.esp=0x50000;
    app::Get().lens_flare=false;
    for(auto draw:{sub_0018E4D0,sub_0019FF20}){
        auto before=ctx;auto memory=guest;draw(ctx,base);before.esp+=16;
        CHECK(!std::memcmp(&ctx,&before,sizeof(ctx))&&guest==memory);
        ctx.esp=0x50000;
    }
    W(0x2ef9cc,0x40000u);W(0x40004,std::array<float,2>{1,1});
    MinorityGraphicsHudBegin(ctx,base);
    W(0x70020,1.f);W(0x70024,1.f);W(0x2f7dfc,0x70000u);
    std::memcpy(base+0x71000,"$300",5);
    // Native widget entry: font, x, y, depth, color, text.
    W(ctx.esp+4,0x70000u);W(ctx.esp+8,100.f);W(ctx.esp+12,80.f);
    W(ctx.esp+16,.5f);W(ctx.esp+20,0xffaabbccu);W(ctx.esp+24,0x71000u);
    sub_001EAE90(ctx,base);
    CHECK(ctx.esp==0x50004&&queued==0x60000);
    CHECK(std::abs(R<float>(queued)-51.f)<.001f&&std::abs(R<float>(queued+4)-62.f)<.001f);
    CHECK(R<uint32_t>(queued+16)==0xffaabbcc&&R<uint32_t>(queued+28)==0x70000);
    CHECK(std::abs(R<float>(queued+20)-.75f)<.001f&&R<float>(queued+24)==1.f);
    CHECK(!std::strcmp(reinterpret_cast<char*>(base+R<uint32_t>(queued+12)),"$300"));
    ctx.esp=0x50000;MinorityGraphicsHudEnd(ctx,base);
    allocation=0;queued=0;sub_001EAE90(ctx,base);
    CHECK(R<float>(queued)==100.f&&R<float>(queued+4)==80.f&&R<float>(queued+20)==1.f);
    std::puts("PASS native widget font queue: HUD coordinates/scale, color/string/font retained, non-HUD unchanged; both disabled glare entries return RET12 without drawing or changing memory/registers");
}
