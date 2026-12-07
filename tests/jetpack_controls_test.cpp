#define main UnusedHostBridgeMain
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wreturn-type"
#include "pc_controls_bridge_test.cpp"
#pragma clang diagnostic pop
#undef main
#include "common/jetpack_input.h"
#include "cpu/x86_ops.h"
std::vector<uint8_t> guest(0x400000);
namespace mem { bool IsCommitted(uint32_t a) { return a>=0x1000 && a<0x400000; } }
template<class T> void W(uint32_t a,T v){assert(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T> T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
float command=0;
X86_FUNC(sub_000B49A0){ctx.eax=0x9000;ctx.esp+=12;}
X86_FUNC(sub_00055E90){assert(R<uint32_t>(ctx.esp+4)==8);command=R<float>(ctx.esp+8);ctx.eax=0x9000;ctx.esp+=12;}
X86_FUNC(sub_00106E50){ctx.esp+=8;}
#include "../analysis/jetpack_native_fixture.inc"
float Consume(int16_t axis,bool inverted){
    W(0x2dbd0c,0x10000u);W(0x10595,uint8_t(inverted));W(0x6130,0x7000u);
    X86Context c{};c.esp=0x20000;c.ebp=0x6000;c.fcw=0x27f;
    // Native axis units are signed; a positive scale cannot alter direction.
    W(c.esp+0x20,float(axis)/256.f);command=0;FlightVertical(c,guest.data());
    assert(c.esp==0x20000 && c.top==0);return command;
}
void Mode(){
    W(0x2df858,0x1000u);W(0x1000,3u);W(0x1010,0x2000u);W(0x2000,0x2896e4u);W(0x200c,3u);
    W(0x2dafe8,0x5000u);W(0x5110,0x6000u);W(0x6130,0x7000u);W(0x7030,0x2au);
    W(0x2dbd0c,0x10000u);W(0x10595,uint8_t(0));
}
int main(){
    FlightConstants(guest.data());Mode();bool native=false;assert(jetpack_input::Active(guest.data(),native)&&!native);
    for(auto [a,v]:std::vector<std::pair<uint32_t,uint32_t>>{{0x1000,1},{0x200c,5},{0x7030,0},{0x5110,0},{0x6130,0xfffffff0}}){
        const auto old=R<uint32_t>(a);W(a,v);assert(!jetpack_input::Active(guest.data(),native));W(a,old);
    }
    W(0x10595,uint8_t(1));assert(jetpack_input::Active(guest.data(),native)&&native);
    W(0x10595,uint8_t(2));assert(!jetpack_input::Active(guest.data(),native));Mode();
    pc::window=test_window;foreground=test_window;pc::focused=true;pc::captured=true;pc::raw_mouse=true;pc::overlay=false;pc::menu=pc::MenuSurface::None;
    for(bool cameraInvert:{false,true})for(bool mouseInvert:{false,true})for(bool controllerInvert:{false,true})for(int dy:{-20,20}){
        pc::Clear();pc::pad_release.fill(false);pc::invert=cameraInvert;pc::invert_jetpack_mouse=mouseInvert;pc::sensitivity=1;
        raw={};raw.header.dwType=RIM_TYPEMOUSE;raw.data.mouse.lLastY=dy;intptr_t result=0;
        pc::Message(test_window,WM_INPUT,0,0,&result);pc::last_frame=pc::Clock::now()-std::chrono::milliseconds(16);pc::PublishFrame();
        input::Pad p{};pc::Pad(0,p,true,controllerInvert);const auto altitude=Consume(p.ry,controllerInvert);
        assert((altitude>0)==((dy<0)!=mouseInvert));
        input::Pad normal{};pc::Pad(0,normal);assert(normal.ry==pc::state.ry);assert((pc::state.look_pitch>0)==((dy<0)!=cameraInvert));
        input::Pad mixed{};mixed.ry=3000;pc::Pad(0,mixed,true,controllerInvert);assert(mixed.ry==p.ry+3000);
        pc::Clear();input::Pad physical{};physical.ry=-12000;pc::Pad(0,physical,true,controllerInvert);assert(physical.ry==-12000);
        assert((Consume(physical.ry,controllerInvert)>0)==!controllerInvert);
    }
    auto old=toml::parse("[pc_controls]\ninvert_mouse_y=true\n");pc::Load(&old);assert(pc::invert && !pc::invert_jetpack_mouse);
    pc::invert_jetpack_mouse=true;toml::table saved;pc::Save(&saved);assert(saved["pc_controls"]["invert_jetpack_mouse_y"].value_or(false));
    pc::invert_jetpack_mouse=false;pc::Load(&saved);assert(pc::invert_jetpack_mouse);
    pc::Clear();input::Pad empty{};pc::Pad(0,empty,true,false);assert(empty.ry==0);
    std::puts("PASS jetpack WM_INPUT -> published mouse -> mixed pad -> original flight command: both axes signs/settings independent; physical pad, on-foot, invalid owners, migration and persistence.");
}
