#include "cpu/x86_ops.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} } while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t pool=0x10000,widgets=0x20000,stack=0x30000,table=0x40000;
unsigned draws=0;
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
[[noreturn]] void x86_trap(X86Context&,uint32_t a,const char*){std::fprintf(stderr,"unexpected native trap %08X\n",a);std::exit(90);}
void x86_icall(X86Context& ctx,uint8_t*,uint32_t target){
    CHECK(ctx.ecx>=widgets&&ctx.ecx<widgets+17*4*0x100);
    if(target==0x77770010){
        W(ctx.ecx+8,R<uint32_t>(ctx.esp+12));W(ctx.ecx+12,R<uint32_t>(ctx.esp+16));
        W(ctx.ecx+16,R<uint32_t>(ctx.esp+4));W(ctx.ecx+20,R<uint32_t>(ctx.esp+8));ctx.esp+=20;
    }else if(target==0x77770008){
        CHECK(R<float>(ctx.ecx+8)==.05f&&R<float>(ctx.ecx+12)==.07f&&R<float>(ctx.ecx+16)==.2f&&R<float>(ctx.ecx+20)==.85f);
        CHECK(R<uint32_t>(ctx.ecx+0xa0)==0xffffffffu);++draws;ctx.esp+=4;
    }else x86_trap(ctx,target,"unknown virtual");
}
#include "../analysis/menu_prompt_lifecycle_fixture.inc"
X86Context Context(){X86Context c{};c.ecx=pool;c.esp=stack;c.fcw=0x27f;c.ebx=0x1111;c.ebp=0x2222;c.esi=0x3333;c.edi=0x4444;W(stack,0xfffffff0u);return c;}
void Enqueue(uint32_t code){
    auto c=Context();W(stack+4,.2f);W(stack+8,.85f);W(stack+12,.05f);W(stack+16,.07f);W(stack+20,.5f);W(stack+24,code);W(stack+28,255u);
    sub_001CDB50(c,guest.data());CHECK(c.esp==stack+32&&c.ebx==0x1111&&c.ebp==0x2222&&c.esi==0x3333&&c.edi==0x4444);
}
void Render(){auto c=Context();sub_001CD3A0(c,guest.data());CHECK(c.esp==stack+4&&c.ebx==0x1111&&c.ebp==0x2222&&c.esi==0x3333&&c.edi==0x4444);}
int main(){
    W(table+8,0x77770008u);W(table+0x10,0x77770010u);
    for(uint32_t code=0;code<17;++code)for(uint32_t i=0;i<4;++i){const auto widget=widgets+(code*4+i)*0x100;W(pool+code*0x320+i*8,widget);W(widget,table);}
    for(uint32_t code:{1u,2u,3u})Enqueue(code);
    CHECK(draws==0);Render();CHECK(draws==3);
    for(uint32_t code:{1u,2u,3u})CHECK(!R<uint8_t>(pool+code*0x320+4));
    Render();CHECK(draws==3); // A presentation without another update has no queued Xbox icons.
    Enqueue(3);Enqueue(3);CHECK(R<uint8_t>(pool+3*0x320+4)&&R<uint8_t>(pool+3*0x320+12));
    Render();CHECK(draws==5);Render();CHECK(draws==5);
    Enqueue(2);Render();CHECK(draws==6);Render();CHECK(draws==6);
    std::puts("PASS native icon queue is consumed exactly once by menu rendering: all footer buttons, no-update render, repeated enqueue, fresh later batch, original bounds/color and stack/callee-save preservation. GPU widget draw controlled; no game launched.");
}
