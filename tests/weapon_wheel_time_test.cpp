#include "../src/game/timing.cpp"
#include <vector>
#include <cstdio>
#include <limits>
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static bool visible=true;static uint32_t denied=0;
namespace mem {bool IsCommitted(uint32_t a){return a>=0x1000&&a<0x400000&&a!=denied;}}
namespace pc {bool WeaponWheelSlow(uint32_t world){return visible&&world==0x10000;}}
namespace logx {void Write(Level,const char*,...) {}}
int main(){
 std::vector<uint8_t> bytes(0x400000);auto base=bytes.data();
 auto put=[&](uint32_t a,auto value){std::memcpy(base+a,&value,sizeof(value));};
 auto dt=[&](){float v;std::memcpy(&v,base+0x20004,4);return v;};
 put(0x2dafe8,0x10000u);put(0x2df858,0x11000u);put(0x11000,3u);put(0x11010,0x12000u);put(0x1200c,3u);
 X86Context ctx{};ctx.ecx=0x10000;ctx.esp=0x20000;const auto original=ctx;
 for(float value:{1.f/30,1.f/60,1.f/120,.1f}){
  put(ctx.esp+4,value);const auto memory=bytes;MinorityTimingWorld(ctx,base);CHECK(std::abs(dt()-value*.2f)<1e-8f);CHECK(!std::memcmp(&ctx,&original,sizeof(ctx)));
  MinorityTimingWorld(ctx,base);CHECK(std::abs(dt()-value*.2f)<1e-8f); // Never double-scale nested updates.
  auto nested=ctx;nested.esp-=16;MinorityWeaponWheelTimeEnd(nested,base);CHECK(wheel_time.base==base);
  MinorityWeaponWheelTimeEnd(ctx,base);CHECK(bytes==memory&&!wheel_time.base);
 }
 for(unsigned exclusion=0;exclusion<7;++exclusion){
  visible=true;ctx=original;denied=0;put(0x1200c,3u);put(ctx.esp+4,.016f);
  if(exclusion==0)visible=false;if(exclusion==1)ctx.ecx+=4;if(exclusion==2)put(0x1200c,5u);
  if(exclusion==3)put(ctx.esp+4,-.01f);if(exclusion==4)put(ctx.esp+4,.2f);
  if(exclusion==5)put(ctx.esp+4,std::numeric_limits<float>::quiet_NaN());if(exclusion==6)denied=ctx.esp;
  const auto memory=bytes;MinorityTimingWorld(ctx,base);MinorityWeaponWheelTimeEnd(ctx,base);CHECK(bytes==memory&&!wheel_time.base);
 }
 std::puts("PASS wheel simulation dt20% at30/60/120Hz, exact restore, no double scale, owner/pause/invalid/uncommitted exclusions; CPU and other guest memory unchanged");
}
