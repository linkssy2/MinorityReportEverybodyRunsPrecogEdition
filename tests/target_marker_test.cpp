#include "../src/game/target_marker.cpp"
#include "cpu/x86_ops.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
bool shoulder=false,hooks=true;
unsigned ground_draws=0,updates=0;
std::vector<uint8_t> guest(0x300000);
namespace pc { bool ShoulderCameraEnabled(){return shoulder;} }
namespace logx { void Write(Level,const char*,...){} }
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
#include "../analysis/target_marker_native_fixture.inc"
X86_FUNC(sub_00035E00){ctx.eax=R<uint32_t>(ctx.esp+4)?0x6000:0;ctx.esp+=8;}
X86_FUNC(sub_0019B170){++updates;ctx.esp+=4;}
X86_FUNC(sub_0019B080){++updates;ctx.esp+=4;}
int main(){
 for(bool enabled:{false,true})for(bool injected:{false,true})for(bool armed:{false,true})for(bool visible:{false,true})for(bool target:{false,true}){
  shoulder=enabled;hooks=injected;ground_draws=updates=0;
  std::fill(guest.begin(),guest.end(),0);
  W(0x5010,target?0x2010u:0u);W<uint8_t>(0x5008,armed);W<uint8_t>(0x5185,visible);
  auto before=guest;X86Context ctx{};ctx.ecx=0x5000;ctx.esp=0x18000;ctx.esi=0x12345678;ctx.fcw=0x27f;
  sub_0019B660(ctx,guest.data());
  CHECK(ground_draws==unsigned(target&&visible&&!armed&&!(enabled&&injected)));
  CHECK(updates==(target?2u:0u));CHECK(ctx.esi==0x12345678&&ctx.esp==0x18004&&ctx.top==0);
  // The native prologue's saved ESI is the only guest-memory write.
  std::memcpy(before.data()+0x17ffc,guest.data()+0x17ffc,4);
  // CALL return slots are ordinary stack scratch below the frame.
  std::memcpy(before.data()+0x17ff0,guest.data()+0x17ff0,12);CHECK(before==guest);
 }
 for(bool enabled:{false,true}){shoulder=enabled;X86Context c{};std::memset(&c,0x5a,sizeof(c));const auto cpu=c;const auto memory=guest;
  CHECK(MinorityShoulderHideFootMarker(c,guest.data())==enabled);CHECK(!std::memcmp(&cpu,&c,sizeof(c))&&memory==guest);}
 std::puts("PASS actual native ground-reticle route: shoulder-only suppression, off-mode/omitted-hook parity, armed/invisible/no-target exclusions, original updates and CPU/stack guards");
}
