#include "../src/game/menu_pointer_panels.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} } while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t ui=0x10000,page=0x12000,panel=0x14000,manager=0x16000,flow=0x18000,stack=0x30000,rows=0x22000;
bool pending=false,eligible=true;pc::MenuPointer pointer{};
unsigned confirmations=0,errors=0,purchases=0,sounds=0;uint32_t checked_item=UINT32_MAX;
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
[[noreturn]] void Unexpected(uint32_t a){std::fprintf(stderr,"unexpected native boundary %08X\n",a);std::exit(90);}
void x86_trap(X86Context&,uint32_t address,const char*){Unexpected(address);}
namespace mem {bool IsCommitted(uint32_t a){return a>=0x1000&&a<guest.size();}}
namespace pc {
void RenderMenuPrompts(uint32_t) {}
bool SettingsOpen(){return false;}
bool ReplaceMenuPrompt(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,float,float,float,float){CHECK(false);return false;}
bool ConsumeMenuPointer(uint32_t owner,uint32_t descriptor,uint32_t modal,MenuPointer& event){CHECK(owner==ui&&descriptor==page&&modal==panel);if(!pending)return false;event=pointer;pending=false;return true;}
}
void x86_icall(X86Context& ctx,uint8_t*,uint32_t target){
    CHECK(ctx.ecx>=0x21000&&ctx.ecx<=0x21200);
    if(target==0x77770010){
        W(ctx.ecx+8,R<uint32_t>(ctx.esp+12));W(ctx.ecx+12,R<uint32_t>(ctx.esp+16));
        W(ctx.ecx+16,R<uint32_t>(ctx.esp+4));W(ctx.ecx+20,R<uint32_t>(ctx.esp+8));ctx.esp+=20;
    }else if(target==0x77770004){CHECK(R<uint32_t>(ctx.esp+4)==1);W(ctx.ecx+4,uint8_t(1));ctx.esp+=8;}
    else Unexpected(target);
}
#include "../analysis/menu_market_native_fixture.inc"
X86_FUNC(sub_000B0BE0){W(ctx.ecx,R<uint32_t>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0810){W(ctx.ecx,R<uint32_t>(R<uint32_t>(ctx.esp+4)));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0890){ctx.esp+=4;}
X86_FUNC(sub_000B3490){CHECK(ctx.ecx==0x25000);ctx.eax=0x123;ctx.esp+=8;}
X86_FUNC(sub_000B3DD0){CHECK(ctx.ecx==0x25000&&R<uint32_t>(ctx.esp+4)==0x123);++sounds;ctx.esp+=16;}
X86_FUNC(sub_000ACB60){ctx.eax=R<uint32_t>(ctx.esp+8);W(ctx.eax,0x26000u);ctx.esp+=4;}
X86_FUNC(sub_001C1D50){checked_item=R<uint32_t>(ctx.esp+4);W(R<uint32_t>(ctx.esp+8),uint8_t(eligible));ctx.esp+=4;}
X86_FUNC(sub_001C1D00){CHECK(R<uint32_t>(ctx.esp+4)==checked_item);ctx.eax=50;ctx.esp+=4;}
X86_FUNC(sub_001B1480){CHECK(ctx.ecx==ui);++confirmations;W(0x1b004,uint8_t(1));ctx.esp+=24;}
X86_FUNC(sub_001B1280){CHECK(ctx.ecx==ui);++errors;W(0x1b004,uint8_t(1));ctx.esp+=12;}
X86_FUNC(sub_001C2880){++purchases;Unexpected(0x1c2880);}
X86_FUNC(sub_001B81F0){Unexpected(0x1b81f0);}
X86_FUNC(sub_001CD7D0){CHECK(ctx.ecx>=0x21000&&ctx.ecx<=0x21200);W(ctx.ecx+0x8c,0x27000u);ctx.esp+=8;}
void Setup(uint32_t id,unsigned index,unsigned count=4){
    std::fill(guest.begin(),guest.end(),0);confirmations=errors=purchases=sounds=0;checked_item=UINT32_MAX;eligible=true;NativeTables(guest.data());
    W(0x2df858,manager);W(manager,3u);W(manager+0x10,flow);W(flow,0x2896e4u);W(flow+0xc,5u);W(flow+0x34,ui);W(manager+0x18,0x19000u);W(0x19000,0x289640u);
    W(ui+0x548,page);W(page,0x28f724u);W(page+8,0x33u);W(ui+0x574,uint8_t(1));W(ui+0x56c,4u);
    W(ui+0xabc,panel);W(panel,0x28f720u);W(panel+8,id);W(panel+0x18,5u);W(panel+0x1c,1u);W(panel+0x2c,rows);W(panel+0x30,rows+count*4);
    W(ui+0xac0,count);W(ui+0xac4,index);W(ui+0x4fc,0x1b000u);W(ui+0x53c,0x1c000u);W(ui+0xaf4,0x1d000u);
    W(0x2bdd04,640.f);W(0x2bdd08,480.f);W(0x2e0dcc,0x25000u);W(0x27008,64u);W(0x2700c,64u);
    for(uint32_t i=0;i<count;++i){W(rows+i*4,0x28000+i*64);W(0x28014+i*64,100u+i);W(0x28000+i*64,0x26000u);}
    W(0x28f8d8,0x77770010u);W(0x28f8cc,0x77770004u);
    for(unsigned i=0;i<3;++i){W(ui+0x108+i*4,0x21000u+i*256);W(0x21000+i*256,0x28f8c8u);}
    X86Context c{};c.ecx=ui;c.esp=stack;c.fcw=0x27f;W(stack,0xfffffff0u);for(unsigned i=1;i<4;++i)W(stack+i*4,0x26000u);
    sub_001B0A10(c,guest.data());CHECK(c.esp==stack+16);
    for(unsigned i=0;i<3;++i){const auto w=0x21000+i*256;CHECK(R<uint8_t>(w+4)&&std::abs(R<float>(w+16)+R<float>(w+8)/2-(.25f+i*.25f))<.0001f);}
    CHECK(std::abs(R<float>(0x21108)-2*R<float>(0x21008))<.0001f);
}
X86Context Click(unsigned image,bool mouse=true){
    pending=mouse;pointer={};pointer.select=mouse;
    const auto w=0x21000+image*256;pointer.select_x=R<float>(w+16)+R<float>(w+8)/2;pointer.select_y=R<float>(w+20)+R<float>(w+12)/2;
    W(stack,0xfffffff0u);W(stack+4,mouse?UINT32_MAX:image==0?8u:image==1?6u:10u);
    X86Context c{};c.ecx=ui;c.esp=stack;c.fcw=0x27f;c.ebx=0x1111;c.ebp=0x2222;c.esi=0x3333;c.edi=0x4444;
    NativeMarketUpdate(c,guest.data());CHECK(c.esp==stack+28&&c.ebx==0x1111&&c.ebp==0x2222&&c.esi==0x3333&&c.edi==0x4444);return c;
}
int main(){
    for(uint32_t id:{0x34u,0x35u,0x36u,0x37u})for(unsigned selected=0;selected<4;++selected){
        for(unsigned image:{0u,2u}){Setup(id,selected);Click(image);CHECK(!pending&&R<uint32_t>(ui+0xac4)==(selected+(image==0?3:1))%4&&sounds==1&&!confirmations&&!errors&&!purchases&&checked_item==UINT32_MAX);}
        for(bool can_buy:{false,true}){
            Setup(id,selected);eligible=can_buy;Click(1);CHECK(!pending&&R<uint32_t>(ui+0xac4)==selected&&checked_item==100+selected&&confirmations==unsigned(can_buy)&&errors==unsigned(!can_buy)&&!purchases);
            const auto memory=guest;Setup(id,selected);eligible=can_buy;Click(1,false);CHECK(confirmations==unsigned(can_buy)&&errors==unsigned(!can_buy)&&!purchases);
            for(uint32_t a=0x1000;a<guest.size();++a)if(a<stack-1024||a>=stack+28)CHECK(guest[a]==memory[a]);
        }
        Setup(id,0,1);Click(1);CHECK(confirmations==1&&!purchases&&checked_item==100);
    }
    std::puts("PASS production shop image clicks through original panel update, first/last wrapping for all four categories, original three-preview geometry, selected-item Buy confirmation/error, mouse/native parity and callee/stack preservation. No browsing or initial Buy executes purchase. Eligibility result, dialog display, strings, sound and GPU leaves controlled; no game launched.");
}
