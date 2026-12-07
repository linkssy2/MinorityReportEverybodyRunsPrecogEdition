#include "cpu/x86_context.h"
#include "kernel/memory.h"
#include <array>
#include <cmath>
#include <cstring>

float MinorityShoulderBodyOpacity(uint8_t*,uint32_t);
namespace camera_fade {
struct Scope {uint8_t* base;uint32_t stack;float alpha;};
thread_local std::array<Scope,8> scopes{};
thread_local size_t depth=0;
bool Alpha(uint8_t* base,uint32_t stack,float& value) {
    if(stack>UINT32_MAX-15)return false;
    const uint32_t a=stack+12;
    if(!mem::IsCommitted(a&~(mem::kPage-1)) || !mem::IsCommitted((a+3)&~(mem::kPage-1)))return false;
    std::memcpy(&value,base+a,4);return true;
}
}
// Original actor::render(scale, flags, alpha) owns translucency and queue routing.
void MinorityShoulderFadeBegin(X86Context& ctx,uint8_t* base) {
    using namespace camera_fade;
    const float opacity=MinorityShoulderBodyOpacity(base,ctx.ecx);float alpha=0;
    if(depth==scopes.size() || !std::isfinite(opacity) || opacity<0 || opacity>=1 ||
       !Alpha(base,ctx.esp,alpha) || !std::isfinite(alpha) || alpha<0 || alpha>1)return;
    scopes[depth++]={base,ctx.esp,alpha};const float faded=alpha*opacity;
    std::memcpy(base+ctx.esp+12,&faded,4);
}
// Single native epilogue, before ret12; restore caller-owned argument exactly.
void MinorityShoulderFadeEnd(X86Context& ctx,uint8_t* base) {
    using namespace camera_fade;
    if(!depth)return;
    const auto& s=scopes[depth-1];float current=0;
    if(s.base!=base || s.stack!=ctx.esp)return;
    if(Alpha(base,ctx.esp,current))std::memcpy(base+ctx.esp+12,&s.alpha,4);
    --depth;
}
