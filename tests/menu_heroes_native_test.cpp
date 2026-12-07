#include "../src/game/menu_pointer_panels.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} } while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t ui=0x10000,page=0x12000,panel=0x14000,manager=0x16000,flow=0x18000,stack=0x30000,profile=0x20000,portrait=0x21000,rows=0x22000;
bool pending=false;pc::MenuPointer pointer{};
unsigned sounds=0,applied=0,preferences=0;uint32_t selected_name=0,preference_name=0;
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
[[noreturn]] void Unexpected(uint32_t a){std::fprintf(stderr,"unexpected native boundary %08X\n",a);std::exit(90);}
void x86_trap(X86Context&,uint32_t address,const char*){Unexpected(address);}
namespace mem {bool IsCommitted(uint32_t a){return a>=0x1000&&a<guest.size();}}
namespace pc {
void ClearMenuPrompts() {}
void RenderMenuPrompts(uint32_t) {}
bool SettingsOpen(){return false;}
bool ReplaceMenuPrompt(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,float,float,float,float){CHECK(false);return false;}
bool ConsumeMenuPointer(uint32_t owner,uint32_t descriptor,uint32_t modal,MenuPointer& event){CHECK(owner==ui&&descriptor==page&&modal==panel);if(!pending)return false;event=pointer;pending=false;return true;}
}
void x86_icall(X86Context& ctx,uint8_t*,uint32_t target){
    CHECK(ctx.ecx==portrait);
    if(target==0x77770010){
        W(portrait+8,R<uint32_t>(ctx.esp+12));W(portrait+12,R<uint32_t>(ctx.esp+16));
        W(portrait+16,R<uint32_t>(ctx.esp+4));W(portrait+20,R<uint32_t>(ctx.esp+8));ctx.esp+=20;
    }
    else if(target==0x77770004){CHECK(R<uint32_t>(ctx.esp+4)==1);W(portrait+4,uint8_t(1));ctx.esp+=8;}
    else Unexpected(target);
}
#include "../analysis/menu_heroes_native_fixture.inc"
X86_FUNC(sub_000B0BE0){W(ctx.ecx,R<uint32_t>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0890){ctx.esp+=4;}
X86_FUNC(sub_000B3490){CHECK(ctx.ecx==0x25000);ctx.eax=0x123;ctx.esp+=8;}
X86_FUNC(sub_000B3DD0){CHECK(ctx.ecx==0x25000&&R<uint32_t>(ctx.esp+4)==0x123);++sounds;ctx.esp+=16;}
X86_FUNC(sub_000975F0){selected_name=R<uint32_t>(ctx.esp+4);++applied;W(0x2ddb6c,selected_name);ctx.esp+=4;}
X86_FUNC(sub_0003D4C0){W(ctx.ecx,R<uint32_t>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_0003D530){CHECK(ctx.ecx==profile);preference_name=R<uint32_t>(R<uint32_t>(ctx.esp+4));++preferences;ctx.esp+=8;}
X86_FUNC(sub_001CD7D0){CHECK(ctx.ecx==portrait&&R<uint32_t>(ctx.esp+4)==0x26004);W(portrait+0x8c,0x27000u);ctx.esp+=8;}
void Setup(unsigned index){
    std::fill(guest.begin(),guest.end(),0);sounds=applied=preferences=0;selected_name=preference_name=0;NativeTables(guest.data());
    W(0x2df858,manager);W(manager,1u);W(manager+8,flow);W(flow,0x2896bcu);W(0x2bce5c,1u);W(0x2ef7b4,0x19000u);W(0x19000,ui);
    W(ui+0x548,page);W(page,0x28f724u);W(page+8,0x1bu);W(ui+0x574,uint8_t(1));W(ui+0x56c,4u);
    W(ui+0xabc,panel);W(panel,0x28f720u);W(panel+8,0x1fu);W(panel+0x18,4u);W(panel+0x1c,1u);W(panel+0x2c,rows);W(panel+0x30,rows+44);
    W(ui+0xac0,11u);W(ui+0xac4,index);W(ui+0x4fc,0x1b000u);W(ui+0x53c,0x1c000u);W(ui+0xaf4,0x1d000u);
    W(0x2bdd04,640.f);W(0x2bdd08,480.f);W(0x2dbd0c,profile);W(0x2e0dcc,0x25000u);W(ui+0x114,portrait);
    constexpr uint32_t ids[]={UINT32_MAX,7,9,8,10,11,12,13,14,15,16};
    for(uint32_t i=0;i<11;++i){W(rows+i*4,0x28000+i*64);W(0x28014+i*64,ids[i]);}
    W(portrait,0x28f8c8u);W(0x28f8d8,0x77770010u);W(0x28f8cc,0x77770004u);
    X86Context c{};c.ecx=ui;c.esp=stack;c.fcw=0x27f;W(stack,0xfffffff0u);W(stack+4,0x26000u);W(stack+8,2u);
    sub_001B08D0(c,guest.data());CHECK(c.esp==stack+12&&R<uint8_t>(portrait+4)==1);
    CHECK(R<float>(portrait+8)==.18f&&R<float>(portrait+12)==.42f&&R<float>(portrait+16)==.41f&&R<float>(portrait+20)==.26f);
}
X86Context Click(bool mouse){
    pending=mouse;pointer={};pointer.select=mouse;pointer.select_x=.50f;pointer.select_y=.45f;
    W(stack,0xfffffff0u);W(stack+4,mouse?UINT32_MAX:6u);X86Context c{};c.ecx=ui;c.esp=stack;c.fcw=0x27f;c.ebx=0x1111;c.ebp=0x2222;c.esi=0x3333;c.edi=0x4444;
    NativeHeroesUpdate(c,guest.data());return c;
}
int main(){
    constexpr uint32_t names[]={0,0x2bb298,0x2bb2b0,0x2bb2c8,0x2bb2e8,0x2bb300,0x2bb320,0x2bb338,0x2bb358,0x2bb370,0x2bb388};
    constexpr uint32_t saved_names[]={0x2ef730,0x2bb2a4,0x2bb2bc,0x2bb2d8,0x2bb2f4,0x2bb310,0x2bb32c,0x2bb348,0x2bb364,0x2bb37c,0x2bb394};
    for(unsigned i=0;i<11;++i){
        Setup(i);auto c=Click(true);CHECK(!pending&&sounds==1&&applied==1&&preferences==1&&selected_name==names[i]&&preference_name==saved_names[i]);
        CHECK(R<uint32_t>(ui+0x56c)==0&&R<uint32_t>(ui+0x570)==3&&R<uint32_t>(ui+0x54c)==3);
        CHECK(c.esp==stack+28&&c.ebx==0x1111&&c.ebp==0x2222&&c.esi==0x3333&&c.edi==0x4444);
        const auto memory=guest;const auto cpu=c;const auto preference=preference_name;
        Setup(i);c=Click(false);CHECK(std::memcmp(&c,&cpu,sizeof(c))==0&&preferences==1&&selected_name==names[i]&&preference_name==preference);
        for(uint32_t a=0x1000;a<guest.size();++a)if(a<stack-1024||a>=stack+28)CHECK(guest[a]==memory[a]);
    }
    std::puts("PASS original hero portrait mode2 bounds, production portrait click through native panel/apply for all 11 heroes, mouse/native parity, selected name/preference and return state. Texture loading, sound and profile setter leaves controlled; no game launched.");
}
