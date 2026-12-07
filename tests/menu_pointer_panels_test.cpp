#include "../src/game/menu_pointer_panels.cpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(90); } } while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t ui=0x1000, page=0x4000, panel=0x5000, dialog=0x6000, rows=0x7000;
uint32_t denied=UINT32_MAX, expected_modal=panel;
bool pending=true, matches=true, opened=false;
unsigned calls=0;
unsigned prompt_calls=0; bool replace_prompt=true;
pc::MenuPointer pointer{};
template<class T> void W(uint32_t p,T value){std::memcpy(guest.data()+p,&value,sizeof(value));}
uint32_t U(uint32_t p){uint32_t value;std::memcpy(&value,guest.data()+p,4);return value;}
namespace mem {bool IsCommitted(uint32_t p){return p>=0x1000&&p<guest.size()&&p!=denied;}}
namespace pc {
void ClearMenuPrompts() {}
void RenderMenuPrompts(uint32_t) {}
bool SettingsOpen(){return opened;}
bool ReplaceMenuPrompt(uint32_t owner,uint32_t descriptor,uint32_t modal,uint32_t slot,uint32_t count,uint32_t code,float x,float y,float w,float h){
    CHECK(owner==ui&&descriptor==page&&modal==expected_modal&&slot==1&&count==2&&code==2);
    CHECK(x==.6f&&y==.85f&&w==.04f&&h==.03f);++prompt_calls;return replace_prompt;
}
bool ConsumeMenuPointer(uint32_t owner,uint32_t descriptor,uint32_t modal,MenuPointer& out){
    CHECK(owner==ui&&descriptor==page&&modal==expected_modal);
    if(!pending||!matches)return false;out=pointer;pending=false;return true;
}
}
void x86_icall(X86Context& c,uint8_t*,uint32_t target){
    CHECK(target==0x1d0650&&c.ecx==dialog&&U(c.esp)==0xfffffff0u);++calls;
    W(dialog+0x28,U(c.esp+4)); // Contract stub; original helper bytes independently pinned.
    std::memset(&c,0xa5,sizeof(c));
}
void Widget(uint32_t address,uint32_t type,float x,float y,float w=.2f,float h=.04f){
    W(address,type);W(address+4,uint8_t(1));W(address+8,w);W(address+12,h);W(address+16,x);W(address+20,y);
}
void Setup(bool pause=false){
    std::fill(guest.begin(),guest.end(),0);denied=UINT32_MAX;expected_modal=panel;
    pending=matches=true;opened=false;calls=prompt_calls=0;replace_prompt=true;pointer={.25f,.32f,0,0,true,false,false};
    W(0x2df858,0x2000u);W(0x2000,pause?3u:1u);W(0x2008,0x2100u);W(0x2010,0x2200u);W(0x2018,0x2300u);
    W(0x2100,0x2896bcu);W(0x2200,0x2896e4u);W(0x220c,5u);W(0x2234,ui);W(0x2300,0x289640u);
    W(0x2bce5c,UINT32_MAX);W(0x2ef7b4,0x2400u);W(0x2400,ui);
    W(ui+0x548,page);W(page,0x28f724u);W(page+8,pause?0x39u:0x12u);W(ui+0x574,uint8_t(1));
    W(ui+0x4fc,dialog);W(ui+0x53c,0x2600u);W(ui+0xaf4,0x2700u);
    W(ui+0x56c,4u);W(ui+0xabc,panel);W(panel,0x28f720u);W(panel+8,pause?0x3cu:0x19u);
    W(ui+0xac0,4u);W(ui+0xac4,0u);W(panel+0x2c,rows);W(panel+0x30,rows+16);
    W(0x2bdd04,640.f);W(0x2bdd08,480.f);W(0x2efa84,0.f);W(0x2efa88,0.f);
    for(uint32_t i=0;i<4;++i){
        const uint32_t row=0x8000+i*64, label=0x10000+i*256,bar=0x11000+i*256,knob=0x12000+i*256;
        W(rows+i*4,row);W(row+0x14,i+5);W(ui+0x57c+i*4,label);Widget(label,0x28f940,.2f,.2f+i*.1f);
        if(i<3){W(ui+0x4e4+i*4,bar);W(ui+0x4f0+i*4,knob);Widget(bar,0x28f8c8,.55f,.2f+i*.1f,.35f,.03f);Widget(knob,0x28f8c8,.70f,.2f+i*.1f,.03f,.03f);}
    }
}
void Heroes(){
    Setup();W(page+8,0x1bu);W(panel+8,0x1fu);W(panel+0x18,4u);W(panel+0x1c,1u);W(ui+0xac0,11u);
    W(ui+0x4b8,0x14000u);W(ui+0x4bc,0x14100u);
    Widget(0x14000,0x28f8c8,.2f,.7f,-.05f,.075f);Widget(0x14100,0x28f8c8,.8f,.7f,.05f,.075f);
    W(ui+0x114,0x15000u);Widget(0x15000,0x28f8c8,.41f,.26f,.18f,.42f);
}
void Market(uint32_t id=0x34){
    Setup(true);W(page+8,0x33u);W(panel+8,id);W(panel+0x18,5u);W(panel+0x1c,1u);W(ui+0xac0,4u);
    W(ui+0x4b8,0x14000u);W(ui+0x4bc,0x14100u);
    Widget(0x14000,0x28f8c8,.2f,.7f,-.05f,.075f);Widget(0x14100,0x28f8c8,.8f,.7f,.05f,.075f);
    for(uint32_t i=0;i<3;++i){const uint32_t widget=0x16000+i*256;W(ui+0x108+i*4,widget);Widget(widget,0x28f8c8,.2f+i*.25f,.35f,.1f,.1f);}
    W(ui+0xc4,2u);
    for(uint32_t i=0;i<2;++i){const uint32_t widget=0x18000+i*256;W(ui+0x9c+i*8,3u-i);W(ui+0xa0+i*8,widget);Widget(widget,0x28f940,.35f+i*.3f,.85f,.2f,.05f);}
}
void PanelExpect(uint32_t selected,uint32_t action=UINT32_MAX,uint32_t incoming=UINT32_MAX){
    X86Context c;std::memset(&c,0x5a,sizeof(c));c.esi=ui;c.edx=incoming;c.eax=incoming-2;
    X86Context expected;std::memcpy(&expected,&c,sizeof(c));expected.edx=action;expected.eax=action-2;
    auto memory=guest;std::memcpy(memory.data()+ui+0xac4,&selected,4);
    MinorityPanelPointer(c,guest.data());CHECK(std::memcmp(&c,&expected,sizeof(c))==0&&guest==memory);
}
void Click(float x,float y){pointer.select=true;pointer.select_x=x;pointer.select_y=y;}
void Slots(uint32_t id){
    Setup();W(panel+8,id);W(page+8,id==0x2a?0x29u:0x2bu);W(ui+0xac0,8u);
    W(panel+0x30,rows+32);W(panel+0x18,4u);W(panel+0x1c,1u);
    W(0x2ef6e0,0x40000u);W(0x44150,UINT32_MAX);W(0x44140,0u);
    W(ui+0x4b8,0x14000u);W(ui+0x4bc,0x14100u);
    Widget(0x14000,0x28f8c8,.2f,.7f,-.05f,.075f);Widget(0x14100,0x28f8c8,.8f,.7f,.05f,.075f);
}
void Naming(){
    Slots(0x2a);W(page+8,0x25u);W(panel+8,0x26u);W(panel+0x18,0u);
    W(ui+0xac0,0u);W(panel+0x2c,0u);W(panel+0x30,0u);W(ui+0x764,38u);
    std::memcpy(guest.data()+ui+0x768,"PLAYER_1",9);
    for(uint32_t i=0;i<39;++i){
        const uint32_t widget=0x50000+i*256;W(ui+0x6c8+i*4,widget);
        Widget(widget,0x28f940,.1f+(i%13)*.055f,.5f+(i/13)*.1f,.04f,.04f);
    }
}
void NameExpect(uint32_t key,uint32_t action=UINT32_MAX,uint32_t incoming=UINT32_MAX){
    X86Context c;std::memset(&c,0x5a,sizeof(c));c.esi=ui;c.edx=incoming;c.eax=incoming-2;
    X86Context expected;std::memcpy(&expected,&c,sizeof(c));expected.edx=action;expected.eax=action-2;
    auto memory=guest;std::memcpy(memory.data()+ui+0x764,&key,4);
    MinorityPanelPointer(c,guest.data());CHECK(std::memcmp(&c,&expected,sizeof(c))==0&&guest==memory);
}
void Dialog(){
    Setup();expected_modal=dialog;W(dialog,0x28f988u);W(dialog+4,uint8_t(1));W(dialog+0x28,0u);
    W(dialog+0x2c,rows);W(dialog+0x30,rows+12);
    for(uint32_t i=0;i<3;++i){uint32_t choice=0x9000+i*64,widget=0x20000+i*256;
        W(rows+i*4,choice);W(choice,widget);W(choice+0xc,uint8_t(i!=1));Widget(widget,0x28f940,.2f,.2f+i*.1f);}
}
void Results(){
    Setup(true);W(0x220c,0xfu);W(0x2040,0x2800u);W(0x2800,0x28967cu);
    W(page+8,0x3fu);W(panel+8,0x41u);W(ui+0xac0,0u);W(ui+0xac4,0u);
    W(ui+0xc4,3u);
    for(uint32_t i=0;i<3;++i){
        const uint32_t widget=0x15000+i*256;W(ui+0x9c+i*8,3u-i);W(ui+0xa0+i*8,widget);
        Widget(widget,0x28f940,.15f+i*.25f,.85f,.18f,.05f);
    }
}
void DialogExpect(uint32_t selected,uint32_t action=UINT32_MAX,uint32_t incoming=UINT32_MAX,bool storage=false){
    X86Context c;std::memset(&c,0x5a,sizeof(c));c.ebp=ui;c.ecx=dialog;c.eax=incoming;c.esp=0x30000;
    if(storage)c.edx=incoming;
    X86Context expected;std::memcpy(&expected,&c,sizeof(c));if(storage)expected.edx=action;else expected.eax=action;
    auto memory=guest;std::memcpy(memory.data()+dialog+0x28,&selected,4);
    if(storage)MinorityStorageDialogPointer(c,guest.data());else MinorityDialogPointer(c,guest.data());
    CHECK(std::memcmp(&c,&expected,sizeof(c))==0&&guest==memory);
}
bool storage_pointer_enabled=true;
#include "../analysis/storage_dialog_native_fixture.inc"
X86_FUNC(sub_001F2B58){ctx.eax=uint32_t(X87_ST(0));x87_pop(ctx);ctx.esp+=4;}
X86_FUNC(sub_001C2C70){ctx.esp+=4;} // Sound only.
X86_FUNC(sub_001D0650){CHECK(false);} // Mouse already selected through the production helper above.
X86Context Prompt(){
    X86Context c;std::memset(&c,0x5a,sizeof(c));c.ebp=ui;c.edi=1;c.esi=ui+0xa8;c.eax=2;c.esp=0x30000;
    const float height=.03f;std::memcpy(&c.ebx,&height,4);W(c.esp+0x14,.6f);W(c.esp+0x18,.04f);
    W(ui+0xc4,2u);W(ui+0xa4,2u);return c;
}
void PromptExpect(X86Context c,bool result){
    const auto memory=guest;X86Context expected;std::memcpy(&expected,&c,sizeof(c));
    CHECK(MinorityMenuPromptIcon(c,guest.data())==result);
    CHECK(memory==guest&&std::memcmp(&c,&expected,sizeof(c))==0);
}
int main(){
    for(uint32_t id=0x1c;id<=0x20;++id) {
        for(unsigned side=0;side<2;++side) {
            Heroes();W(panel+8,id);W(panel+0x18,id==0x1e?6u:4u);
            Click(side?.82f:.18f,.72f);PanelExpect(0,side?10:8);
        }
        for(uint32_t count:{1u,11u}) {
            Heroes();W(panel+8,id);W(panel+0x18,id==0x1e?6u:4u);W(ui+0xac0,count);
            W(ui+0x104,0x15000u);Click(.5f,.47f);PanelExpect(0,6);
            Heroes();W(panel+8,id);W(panel+0x18,id==0x1e?6u:4u);W(ui+0xac0,count);
            Click(.25f,.22f);PanelExpect(0,6);
        }
        Heroes();W(panel+8,id);W(panel+0x18,id==0x1e?6u:4u);W(page+8,0x12u);
        Click(.82f,.72f);PanelExpect(0);
        Heroes();W(panel+8,id);W(panel+0x18,id==0x1e?6u:4u);W(ui+0xac0,1u);
        Click(.82f,.72f);PanelExpect(0);
    }
    for(unsigned selected=0;selected<4;++selected)for(unsigned right=0;right<2;++right) {
        Heroes();W(panel+8,0x1au);W(ui+0xac0,4u);W(ui+0xac4,selected);
        Click(right?.82f:.18f,.72f);PanelExpect(selected,right?10:8);
    }
    Heroes();W(panel+8,0x1au);W(ui+0xac0,4u);Click(.5f,.47f);PanelExpect(0);
    Heroes();W(panel+8,0x1au);W(ui+0xac0,4u);W(0x14004,uint8_t(0));Click(.18f,.72f);PanelExpect(0);
    for(bool pause:{false,true}){Setup(pause);PanelExpect(1);CHECK(!pending);PanelExpect(1);}
    Setup();Click(.60f,.32f);PanelExpect(1,8);
    Setup();Click(.85f,.42f);PanelExpect(2,10);
    Setup();Click(.71f,.22f);PanelExpect(0);
    Setup();Click(.25f,.52f);PanelExpect(3,8);
    Setup();pointer.back=true;PanelExpect(0,7);
    Setup();W(ui+0xc4,1u);W(ui+0x9c,3u);W(ui+0xa0,0x18000u);Widget(0x18000,0x28f940,.5f,.9f);Click(.55f,.92f);PanelExpect(0,6);
    Setup();W(ui+0xc4,1u);W(ui+0x9c,2u);W(ui+0xa0,0x18000u);Widget(0x18000,0x28f940,.5f,.9f);Click(.55f,.92f);PanelExpect(0,7);
    Setup();Click(.85f,.42f);PanelExpect(0,9,9);CHECK(!pending);
    Setup();pointer.moved=false;PanelExpect(0);
    Setup();matches=false;PanelExpect(0);
    Setup();opened=true;PanelExpect(0);CHECK(pending);
    for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{{ui+0x574,0},{ui+0x56c,1},{panel,0x28f724},{panel+8,0x20},{ui+0xac0,5},{panel+0x30,rows+15},{ui+0xac8,1},{0x8000+0x14,99},{0x2604,1},{0x2704,1},{dialog+4,1},{0x10000,0x28f8c8},{0x10004,0}}){Setup();W(address,value);PanelExpect(0);}
    Setup();W(0x2bdd04,512.f);PanelExpect(0);
    Setup();pointer.x=std::numeric_limits<float>::quiet_NaN();PanelExpect(0);
    Setup();denied=0x10000;PanelExpect(0);
    for(unsigned i=0;i<2;++i){Heroes();Click(i?.82f:.18f,.72f);PanelExpect(0,i?10:8);}
    for(uint32_t selected=0;selected<11;++selected){Heroes();W(ui+0xac4,selected);Click(.5f,.47f);PanelExpect(selected,6);CHECK(!pending);PanelExpect(selected);}
    Heroes();Click(.25f,.22f);PanelExpect(0,6); // Native name remains clickable.
    Heroes();pointer.x=.5f;pointer.y=.47f;PanelExpect(0); // Preview hover never applies a hero.
    Heroes();Click(.61f,.47f);PanelExpect(0); // Blank space outside actual portrait.
    Heroes();Click(.5f,.47f);PanelExpect(0,9,9);CHECK(!pending); // Actual native action owns this update.
    for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{{0x15000,0x28f940},{0x15004,0},{panel+8,0x20},{panel+0x18,3},{panel+0x1c,0},{dialog+4,1}}){Heroes();W(address,value);Click(.5f,.47f);PanelExpect(0);}
    Heroes();W(0x15010,std::numeric_limits<float>::quiet_NaN());Click(.5f,.47f);PanelExpect(0);
    Heroes();denied=0x15000;Click(.5f,.47f);PanelExpect(0);
    for(uint32_t id:{0x34u,0x35u,0x36u,0x37u}){
        for(uint32_t selected:{0u,2u,3u}){
            for(unsigned i=0;i<2;++i){Market(id);W(ui+0xac4,selected);Click(i?.82f:.18f,.72f);PanelExpect(selected,i?10:8);CHECK(!pending);PanelExpect(selected);}
            for(unsigned i=0;i<3;++i){Market(id);W(ui+0xac4,selected);Click(.25f+i*.25f,.4f);PanelExpect(selected,i==0?8:i==1?6:10);}
            Market(id);W(ui+0xac4,selected);Click(.25f,.22f);PanelExpect(selected,6);
            Market(id);W(ui+0xac4,selected);Click(.4f,.87f);PanelExpect(selected,6);
            Market(id);W(ui+0xac4,selected);Click(.7f,.87f);PanelExpect(selected,7);
        }
        Market(id);pointer.x=.25f;pointer.y=.4f;PanelExpect(0); // Browsing requires a click; hover never buys.
        Market(id);Click(.65f,.4f);PanelExpect(0); // Between the actual visible images.
        Market(id);Click(.5f,.4f);PanelExpect(0,9,9);CHECK(!pending);
        Market(id);pointer.back=true;PanelExpect(0,7);
        Market(id);W(ui+0xac0,1u);Click(.5f,.4f);PanelExpect(0,6); // A one-item shop still allows Buy.
        for(float x:{.18f,.25f,.75f,.82f}){Market(id);W(ui+0xac0,1u);Click(x,x==.18f||x==.82f?.72f:.4f);PanelExpect(0);}
    }
    for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{{page+8,0x31},{panel+8,0x38},{panel+0x18,4},{panel+0x1c,0},{dialog+4,1},{0x16100,0x28f940},{0x16104,0}}){Market();W(address,value);Click(.5f,.4f);PanelExpect(0);}
    Market();W(0x16110,std::numeric_limits<float>::quiet_NaN());Click(.5f,.4f);PanelExpect(0);
    Market();denied=0x16000;Click(.25f,.4f);PanelExpect(0);
    Slots(0x2a);W(ui+0x114,0x15000u);Widget(0x15000,0x28f8c8,.41f,.26f,.18f,.42f);Click(.5f,.47f);PanelExpect(0); // Hero portrait hit is not a save-slot action.
    for(uint32_t id:{0x2au,0x2cu}){
        Slots(id);Click(.18f,.72f);PanelExpect(0,8);
        Slots(id);Click(.82f,.72f);PanelExpect(0,10);
        Slots(id);Click(.25f,.22f);PanelExpect(0,6);
        Slots(id);pointer.back=true;PanelExpect(0,7);
        Slots(id);W(0x44150,5u);Click(.25f,.22f);PanelExpect(0);CHECK(!pending);
        Slots(id);W(0x4414c,uint8_t(1));pointer.back=true;PanelExpect(0,7); // Canceled dialog retains its message flag.
        Slots(id);W(0x44140,1u);Click(.18f,.72f);PanelExpect(0);
        Slots(id);W(page+8,0x12u);Click(.18f,.72f);PanelExpect(0);
    }
    for(uint32_t key:{0u,12u,13u,36u,37u,38u}){
        Naming();Click(.12f+(key%13)*.055f,.52f+(key/13)*.1f);NameExpect(key,6);CHECK(!pending);
    }
    Naming();pointer.x=.12f;pointer.y=.52f;NameExpect(0); // hover only
    Naming();Click(.12f,.52f);NameExpect(38,9,9);CHECK(!pending); // native input wins
    Naming();pointer.back=true;NameExpect(38,7);
    Naming();Click(.01f,.01f);NameExpect(38); // blank space
    for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{{page+8,0x12},{panel+0x18,1},{ui+0xac0,1},{ui+0x764,39},{0x44118,8},{0x44150,4},{0x44140,1},{0x50000,0x28f8c8},{0x50004,0}}){
        Naming();W(address,value);Click(.12f,.52f);NameExpect(address==ui+0x764?value:38);
    }
    Naming();std::memset(guest.data()+ui+0x768,'A',14);Click(.12f,.52f);NameExpect(38);
    Naming();denied=0x50000;Click(.12f,.52f);NameExpect(38);
    auto cheat=[] { Naming();W(page+8,0x21u);W(panel+8,0x23u);W(0x2ef6e0,0u); };
    for(uint32_t key:{0u,12u,13u,36u,37u,38u}) {
        cheat();Click(.12f+(key%13)*.055f,.52f+(key/13)*.1f);NameExpect(key,6);
    }
    cheat();pointer.back=true;NameExpect(38,7);
    cheat();Click(.12f,.52f);NameExpect(38,9,9);
    for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{{page+8,0x25},{panel+0x18,1},{panel+0x30,4},{ui+0xac0,1},{ui+0x764,39},{0x50004,0}}) {
        cheat();W(address,value);Click(.12f,.52f);NameExpect(address==ui+0x764?value:38);
    }
    cheat();std::memset(guest.data()+ui+0x768,'A',14);Click(.12f,.52f);NameExpect(38);
    Dialog();pointer.y=.42f;DialogExpect(1);CHECK(calls==1);
    Dialog();Click(.25f,.42f);DialogExpect(1,6);CHECK(calls==1);
    Dialog();Click(.25f,.22f);DialogExpect(0,6);CHECK(calls==0);
    Dialog();Click(.25f,.32f);DialogExpect(0);CHECK(calls==0); // prompt is not a choice
    Dialog();pointer.back=true;DialogExpect(0,7);
    Dialog();Click(.25f,.42f);DialogExpect(0,6,6);CHECK(!pending&&calls==0);
    Dialog();W(dialog+0x30,rows+129);DialogExpect(0);
    Dialog();denied=0x20000;pointer.y=.42f;DialogExpect(0);
    Dialog();W(0x2604,1u);DialogExpect(0);
    auto storage_dialog=[] { Dialog();W(ui+0x4fc,0x2600u);W(ui+0x53c,dialog);W(0x2ef6e0,0x40000u);W(0x4414c,uint8_t(1)); };
    storage_dialog();Click(.25f,.42f);DialogExpect(1,6,UINT32_MAX,true);CHECK(calls==1&&!pending);
    storage_dialog();Click(.25f,.22f);DialogExpect(0,6,UINT32_MAX,true);CHECK(calls==0&&!pending);
    storage_dialog();pointer.y=.42f;DialogExpect(1,UINT32_MAX,UINT32_MAX,true);CHECK(calls==1);
    storage_dialog();Click(.25f,.42f);DialogExpect(0,6,6,true);CHECK(!pending&&calls==0);
    storage_dialog();W(0x4414c,uint8_t(0));Click(.25f,.42f);DialogExpect(0,UINT32_MAX,UINT32_MAX,true);CHECK(pending);
    storage_dialog();W(0x2704,uint8_t(1));Click(.25f,.42f);DialogExpect(0,UINT32_MAX,UINT32_MAX,true);CHECK(pending);
    storage_dialog();PromptExpect(Prompt(),true);CHECK(prompt_calls==1);
    for(bool enabled:{false,true})for(unsigned choice=0;choice<2;++choice){
        storage_pointer_enabled=enabled;
        storage_dialog();StorageSeeds(guest.data());Click(.25f,choice?.42f:.22f);W(0x44148,99u);
        X86Context c{};c.ebp=ui;c.ecx=dialog;c.esp=0x30000;c.edi=UINT32_MAX;c.fcw=0x27f;
        W(c.esp+0x3c,UINT32_MAX);StorageDialogUpdate(c,guest.data());
        CHECK(pending==!enabled&&U(0x44148)==(enabled?choice:99)&&c.esp==0x30000&&c.ebp==ui);
    }
    storage_pointer_enabled=true;
    std::puts("PASS storage confirmation mouse Cancel/Confirm through native1D06C0 and1BFD64 result publication; omitted-hook control cannot publish; hover/prompt/modal/input guards. No save files written.");
    Setup();PromptExpect(Prompt(),true);CHECK(prompt_calls==1);
    Results();PromptExpect(Prompt(),true);CHECK(prompt_calls==1);
    for(uint32_t i=0;i<3;++i){Results();Click(.20f+i*.25f,.87f);PanelExpect(0,i==0?6:i==1?7:2);CHECK(!pending);}
    Results();pointer.back=true;PanelExpect(0,7);CHECK(!pending);
    Results();Click(.70f,.87f);PanelExpect(0,6,6);CHECK(!pending); // Native input wins.
    Results();matches=false;Click(.70f,.87f);PanelExpect(0);CHECK(pending);
    Results();W(0x15204,uint8_t(0));Click(.70f,.87f);PanelExpect(0,6); // Hidden replay is unused space.
    Results();Click(.5f,.5f);PanelExpect(0,6);CHECK(!pending);
    Results();W(0x15004,uint8_t(0));Click(.5f,.5f);PanelExpect(0); // No hidden Continue fallback.
    Results();pointer.moved=true;pointer.x=.5f;pointer.y=.5f;PanelExpect(0); // Hover never continues.
    Results();W(0x220c,3u);Click(.20f,.87f);PanelExpect(0);CHECK(pending);
    for(bool pause:{false,true}){
        Setup(pause);W(ui+0x56c,1u);expected_modal=0; // ABC still owns the previous panel allocation.
        PromptExpect(Prompt(),true);CHECK(prompt_calls==1);
        W(dialog+4,uint8_t(1));expected_modal=dialog;
        PromptExpect(Prompt(),true);CHECK(prompt_calls==2); // Active confirmation still wins.
    }
    Setup(true);replace_prompt=false;PromptExpect(Prompt(),false);CHECK(prompt_calls==1);
    Dialog();PromptExpect(Prompt(),true);CHECK(prompt_calls==1);
    Setup();opened=true;PromptExpect(Prompt(),true);CHECK(prompt_calls==1);
    Setup();auto p=Prompt();p.edi=2;PromptExpect(p,false);CHECK(prompt_calls==0);
    Setup();p=Prompt();p.eax=3;PromptExpect(p,false);CHECK(prompt_calls==0);
    Setup();p=Prompt();p.esi+=8;PromptExpect(p,false);CHECK(prompt_calls==0);
    Setup();p=Prompt();W(p.esp+0x14,std::numeric_limits<float>::quiet_NaN());PromptExpect(p,false);
    Setup();p=Prompt();W(ui+0xc4,6u);PromptExpect(p,false);
    Setup();p=Prompt();W(0x2704,1u);PromptExpect(p,false);
    std::puts("PASS: production confirmation choice/hover/click/Back; original-helper ABI contract; audio native adjustments; hero/save carousels; all four Black Market carousels and single-item Buy; save-name keys; prompt geometry/route handoff; actual widget bounds; input priority, guards and CPU/memory preservation. No game launched.");
}
