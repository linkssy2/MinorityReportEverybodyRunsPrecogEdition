#include "../src/game/menu_pointer_panels.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} } while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t ui=0x10000,page=0x12000,panel=0x14000,manager=0x16000,flow=0x18000,stack=0x30000,input_manager=0x20000;
bool pending=false;pc::MenuPointer pointer{};unsigned sounds=0,queues=0,exits=0;
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
void Unexpected(uint32_t a){std::fprintf(stderr,"unexpected native boundary %08X\n",a);std::exit(90);}
namespace mem {bool IsCommitted(uint32_t a){return a>=0x1000&&a<guest.size();}}
namespace pc {
void RenderMenuPrompts(uint32_t) {}
bool SettingsOpen(){return false;}
bool ReplaceMenuPrompt(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,float,float,float,float){CHECK(false);return false;}
bool ConsumeMenuPointer(uint32_t owner,uint32_t descriptor,uint32_t modal,MenuPointer& event){CHECK(owner==ui&&descriptor==page&&modal==panel);if(!pending)return false;event=pointer;pending=false;return true;}
}
void x86_icall(X86Context&,uint8_t*,uint32_t target){Unexpected(target);}
#include "../analysis/menu_results_native_fixture.inc"
X86_FUNC(sub_001C2C70){const auto id=R<uint32_t>(ctx.esp+4);CHECK(id==0x2bb1dc||id==0x2bb52c||id==0x2bb61c);++sounds;ctx.esp+=4;}
X86_FUNC(sub_000B49A0){CHECK(R<uint32_t>(ctx.esp+4)==0x30&&!R<uint32_t>(ctx.esp+8));ctx.eax=0x28000;ctx.esp+=12;}
X86_FUNC(sub_000E2190){CHECK(ctx.ecx==0x28000&&R<uint32_t>(ctx.esp+4)==0x123456&&!R<uint32_t>(ctx.esp+8)&&!R<uint32_t>(ctx.esp+12)&&R<uint32_t>(ctx.esp+16)==1);ctx.eax=ctx.ecx;ctx.esp+=20;}
X86_FUNC(sub_000BB600){CHECK(ctx.ecx==0x29000&&R<uint32_t>(ctx.esp+4)==0x28000);++queues;ctx.esp+=8;}
X86_FUNC(sub_0003B3C0){CHECK(ctx.ecx==input_manager);ctx.eax=0x7654321;ctx.esp+=4;}
X86_FUNC(sub_000A3640){CHECK(ctx.ecx==manager&&R<uint32_t>(ctx.esp+4)==0x2a008&&R<uint32_t>(ctx.esp+8)==0x7654321);++exits;ctx.esp+=12;}
void Widget(uint32_t a,float x){W(a,0x28f940u);W(a+4,uint8_t(1));W(a+8,.18f);W(a+12,.05f);W(a+16,x);W(a+20,.85f);}
X86Context Setup(uint32_t action,bool mouse){
    std::fill(guest.begin(),guest.end(),0);sounds=queues=exits=0;NativeTables(guest.data());
    W(0x2df858,manager);W(manager,3u);W(manager+0x10,flow);W(flow,0x2896e4u);W(flow+0xc,0xfu);W(flow+0x34,ui);
    W(manager+0x40,0x19000u);W(0x19000,0x28967cu);W(manager+0x69,uint8_t(1));W(flow+0x16,uint8_t(8));
    W(ui+0x548,page);W(page,0x28f724u);W(page+8,0x3fu);W(ui+0x574,uint8_t(1));W(ui+0x56c,4u);
    W(ui+0xabc,panel);W(panel,0x28f720u);W(panel+8,0x41u);W(page+0x2c,0x1a000u);W(0x1a000,panel);
    W(ui+0x4fc,0x1b000u);W(ui+0x53c,0x1c000u);W(ui+0xaf4,0x1d000u);
    W(0x2bdd04,640.f);W(0x2bdd08,480.f);W(ui+0xc4,3u);
    for(uint32_t i=0;i<3;++i){W(ui+0x9c+i*8,3u-i);W(ui+0xa0+i*8,0x1e000u+i*256);Widget(0x1e000+i*256,.15f+.25f*i);}
    W(0x2dbd0c,input_manager);W(input_manager+0x78,2u);W(input_manager+0x185c,0x2a000u);
    W(0x2dafe8,0x23000u);W(0x23110,0x24000u);W(0x24134,0x123456u);W(0x2e1b70,0x27000u);W(0x2e0e34,0x29000u);
    pending=mouse;pointer={};pointer.select=mouse;pointer.select_x=action==6?.20f:action==7?.45f:.70f;pointer.select_y=.87f;
    W(stack,0xfffffff0u);W(stack+4,mouse?UINT32_MAX:action);
    X86Context c{};c.ecx=ui;c.esp=stack;c.ebx=0x1111;c.ebp=0x2222;c.esi=0x3333;c.edi=0x4444;c.fcw=0x27f;return c;
}
int main(){
    for(uint32_t test:{6u,7u,2u,0u}){
        const uint32_t action=test?test:6u;
        auto c=Setup(action,true);
        if(!test){pointer.select_x=.5f;pointer.select_y=.5f;}
        NativeResultsUpdate(c,guest.data());
        CHECK(!pending&&c.eax==1&&c.esp==stack+28&&c.ebx==0x1111&&c.ebp==0x2222&&c.esi==0x3333&&c.edi==0x4444);
        CHECK(sounds==1&&queues==unsigned(action==2)&&exits==unsigned(action!=6));
        CHECK(R<uint32_t>(ui+0x56c)==4); // No invented list transition or gameplay action.
        CHECK(R<uint8_t>(manager+0x69)==(action==6?1:0));
        CHECK(R<uint8_t>(manager+0x6a)==(action==7?1:0));
        CHECK(R<uint8_t>(flow+0x16)==(action==7?0:8));
        const auto result=c;const auto memory=guest;const auto calls=std::array<unsigned,3>{sounds,queues,exits};
        c=Setup(action,false);NativeResultsUpdate(c,guest.data());
        CHECK((std::memcmp(&c,&result,sizeof(c))==0&&calls==std::array<unsigned,3>{sounds,queues,exits}));
        // Native original input_manager argument differs; every resulting non-stack byte is identical.
        for(uint32_t a=0x1000;a<guest.size();++a)if(a<stack-512||a>=stack+28)CHECK(guest[a]==memory[a]);
    }
    std::puts("PASS actual native results state4 dispatch and Continue/Quit/Replay handlers: mouse/native parity, exact stack/callee saves, queue/exit arguments and resultflow flags. Audio, allocator/queue and exit-selection leaves controlled; no game launched.");
}
