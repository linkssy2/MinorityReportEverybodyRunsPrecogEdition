// The window API boundary is synthetic; Message/Publish/Snapshot are production.
#define main UnusedHostBridgeMain
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wreturn-type" // Renamed, unused main loses its implicit return rule.
#include "pc_controls_bridge_test.cpp"
#pragma clang diagnostic pop
#undef main
#include "../src/game/camera.cpp"
#define Vec3 AimVec3
#define Read AimRead
#define Field AimField
#define Finite AimFinite
#define Trace AimTrace
#include "../src/game/shoulder_aim.cpp"
#undef Trace
#undef Finite
#undef Field
#undef Read
#undef Vec3
#define CHECK(x) assert(x)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t hero=0x6000,body=0x8000,controller=0xa000,camera=0x3000,registry=0x10000,stack=0x18000;
bool native_hooks=true;
unsigned ray_calls=0;
template<class T>void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;CHECK(a+sizeof(v)<=guest.size());std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
bool Near(float a,float b){return std::abs(a-b)<.0001f;}
namespace mem {bool IsCommitted(uint32_t a){return a>=0x1000&&a<0x400000;}}
bool MinorityShoulderLockTarget(uint8_t*,uint32_t,uint32_t& h){h=0;return false;}
void MinorityWeaponReloadAccepted(X86Context&,uint8_t*){CHECK(false);} // This fixture exercises aiming, never reload acceptance.
#include "../analysis/camera_mouse_sign_native_fixture.inc"
X86_FUNC(sub_0001D730){CHECK(false);}
X86_FUNC(sub_000AED20){CHECK(false);}
X86_FUNC(sub_000B01F0){CHECK(false);}
X86_FUNC(sub_00028F20){CHECK(false);}
X86_FUNC(sub_00056310){CHECK(false);}
X86_FUNC(sub_000F6CA0){CHECK(false);}
X86_FUNC(sub_00055810){CHECK(false);}
X86_FUNC(sub_001076B0){CHECK(false);}
X86_FUNC(sub_000503C0){W(R<uint32_t>(ctx.esp+4),std::array<float,2>{});ctx.esp+=12;}
X86_FUNC(sub_000F7BA0){CHECK(R<uint32_t>(ctx.esp+4)==0x21);ctx.eax=0x22000;ctx.esp+=8;}
X86_FUNC(sub_00141F20){CHECK(false);}
X86_FUNC(sub_00142910){CHECK(false);}
X86_FUNC(sub_001F2740){CHECK(false);}
X86_FUNC(sub_001F2F25){CHECK(false);}
X86_FUNC(sub_00153830){W(ctx.ecx,std::array<uint32_t,4>{0x25000,0x25000,0,0});ctx.esp+=16;}
X86_FUNC(sub_00185560){
    ++ray_calls;const auto a=R<Vec3>(R<uint32_t>(ctx.esp+4)),b=R<Vec3>(R<uint32_t>(ctx.esp+8));
    const auto view=R<Vec3>(camera+0x44),direction=R<Vec3>(camera+0x34);
    const float start_depth=(a.x-view.x)*direction.x+(a.y-view.y)*direction.y+(a.z-view.z)*direction.z;
    CHECK(start_depth>1.f); // This must be the active forward-only shoulder ray, not native fallback.
    const float span=(b.x-a.x)*direction.x+(b.y-a.y)*direction.y+(b.z-a.z)*direction.z;
    const float scale=(30.f-start_depth)/span;CHECK(scale>0&&scale<1);
    W(R<uint32_t>(ctx.esp+12),Vec3{a.x+(b.x-a.x)*scale,a.y+(b.y-a.y)*scale,a.z+(b.z-a.z)*scale});ctx.eax=1;ctx.esp+=20;
}
X86_FUNC(sub_00146180){CHECK(false);}
void x86_icall(X86Context& c,uint8_t* b,uint32_t target){
    if(target==0x2d080){sub_0002D080(c,b);return;}if(target==0x147b30){sub_00147B30(c,b);return;}
    if(target==0x35c20){sub_00035C20(c,b);return;}
    if(target==0x1855a0){sub_001855A0(c,b);return;}
    if(target==0x12c00){sub_00012C00(c,b);return;}if(target==0x12c90){sub_00012C90(c,b);return;}
    std::fprintf(stderr,"unexpected virtual%08x\n",target);CHECK(false);
}
void Push(X86Context& c,uint32_t v){c.esp-=4;W(c.esp,v);}
X86Context Context(){X86Context c{};c.esp=stack;c.fcw=0x27f;return c;}
void Setup(bool invert,bool armed){
    std::fill(guest.begin(),guest.end(),0);LoadCameraConstants();LoadAimConstants();orbit={};restore={};ray={};cache={};ray_calls=0;
    pc::window=test_window;foreground=test_window;pc::overlay=false;pc::captured=true;pc::raw_mouse=true;pc::menu=pc::MenuSurface::None;pc::shoulder_camera=true;pc::invert=invert;pc::sensitivity=1;pc::Clear();pc::pad_release.fill(false);
    intptr_t result=0;pc::Message(test_window,WM_SETFOCUS,0,0,&result);pc::last_frame=pc::Clock::now()-std::chrono::milliseconds(16);
    W(0x2df858,0x1000u);W(0x1000,3u);W(0x1010,0x2000u);W(0x2000,0x2896e4u);W(0x200c,3u);
    W(camera,0x286f10u);W(0x2dbd1c,camera);W(0x2dbc08,0x4000u);W(0x4050,camera);W(0x4040,0x5000u);W(0x2dafe8,0x5000u);W(0x5114,camera);W(0x5110,hero);
    W(hero+0x134,0x2008u);W(camera+0x174,0x2008u);W(camera+0x330,6u);W(camera+0x338,4u);W(camera+0x54,camera+0x14);W(camera+0x14,1.f);W(camera+0x28,1.f);W(camera+0x50,1.f);W(camera+0x34,Vec3{0,0,1});W(camera+0x44,Vec3{0,1.5f,-5});W(camera+0x214,Vec3{0,1.5f,0});
    W(hero+0x13c,controller);W(hero+0x130,body);W(controller+4,armed?0x2040000u:0u);W(hero+0x54,hero+0x14);W(hero+0x34,Vec3{0,0,1});
    W(0x510c,0x9000u);W(0x2db9f8,registry);W(registry+0xa8,hero);W(registry+0xac,1u);
    W(0x9034,0x9100u);W(0x9110,0x9200u);W(0x9208,-1.f);W(0x9218,0x9300u);W(0x9300,0x23000u);
    constexpr uint32_t weapon=0x40000,component=0x41000,properties=0x42000,procedure=0x43000;
    W(body+0x140,procedure);W(procedure+4,hero);W(procedure+0x84,0x2080u);W(registry+0x120,weapon);W(registry+0x124,1u);
    W(weapon+0x134,0x2080u);W(weapon+0x13c,component);W(component,0x28c560u);W(component+4,weapon);W(component+0x18,0x2008u);
    W(weapon+0x140,properties);W(properties+0xe4,.5f);W(weapon+0x54,weapon+0x14);
    W(weapon+0x34,Vec3{0,0,1});W(weapon+0x44,Vec3{.2f,1.25f,.1f});
    W(camera+0xe4,0x23000u);W(0x23004,0x24000u);W(0x23000,0x23100u);W(0x23100,0x23100u);
    W(hero+0x140,0xb000u);W(0xb2f8,1.f);W(0x517c,1.f/60);W(0x2dc0c0,1.f);W(0x22000,0x287738u);W(0x2200c,0x21u);W(0x22010,Vec3{1,0,0});
    W(0x2e20d0,0x50000u);W(0x50000,0x50020u);W(0x50004,0x50024u);W(0x50020,0x50100u);W(0x50100,0x24u);W(0x50108,uint16_t(2));W(0x50114,0x60004u);W(0x60004,0x60104u);W(0x60104,0u);W(body,body+4);W(body+8,body);
}
Vec3 UpdateCamera(){
    auto c=Context();W(stack+0xc,camera);W(stack+0x10,Vec3{0,1.5f,-5});W(stack+0xbc,0.f);W(stack+0xb8,1.5f);W(stack+0xb4,0.f);W(stack+0x50,.3f);W(stack+0x11c,1.f/60);
    MinorityShoulderPosition(c,guest.data());CHECK(orbit.positioned);c.ecx=camera;Push(c,stack+0x10);MinorityShoulderPublish(c,guest.data());Push(c,0x438b3);sub_0003FD30(c,guest.data());CHECK(c.esp==stack&&c.top==0);
    MinorityShoulderLook(c,guest.data());c.ecx=camera;Push(c,camera+0x214);Push(c,0x438c3);sub_0003DE00(c,guest.data());MinorityShoulderLookDone(c,guest.data());CHECK(c.esp==stack&&c.top==0);return R<Vec3>(camera+0x34);
}
int main(){
    for(bool inverted:{false,true})for(int dy:{-20,20})for(bool armed:{false,true})for(bool aiming:{false,true}){
        if(aiming&&!armed)continue;
        Setup(inverted,armed);intptr_t result=0;raw={};raw.header.dwType=RIM_TYPEMOUSE;raw.data.mouse.lLastY=dy;
        if(aiming)pc::Message(test_window,WM_RBUTTONDOWN,0,0,&result);
        pc::Message(test_window,WM_INPUT,0,0,&result);CHECK(pc::state.mouse_y==dy);pc::PublishFrame();pc::ShoulderLook look{};CHECK(pc::ShoulderLookSnapshot(look));
        // Windows specifies negative relative Y as upward; native world up is +Y.
        const float expected_pitch=-dy*.0025f*(inverted?-1.f:1.f);CHECK(Near(look.mouse_pitch,expected_pitch));
        auto forward=UpdateCamera();CHECK(Near(forward.y,std::sin(expected_pitch)));CHECK((forward.y>0)==((dy<0)!=inverted));CHECK(pc::reticle_active==armed);
        float px,py,pz,dx,ddy,dz;CHECK(MinorityShoulderView(guest.data(),hero,px,py,pz,dx,ddy,dz));CHECK(Near(ddy,forward.y));
        if(armed){auto c=Context();c.ecx=controller;W(c.esp,0xfffffff0u);W(c.esp+4,hero);sub_00057730(c,guest.data());CHECK(c.esp==stack+8&&c.top==0);auto command=R<Vec3>(0x22010),point=R<Vec3>(0x60014);CHECK(Near(command.y,forward.y));CHECK(Near(point.y-py,forward.y*30));CHECK((point.y>py)==((dy<0)!=inverted));CHECK(ray_calls==1&&pc::reticle_active);CHECK(cache.base==guest.data()&&cache.hero==hero&&cache.weapon==0x2080&&cache.serial==look.serial);}
        const auto pitch=orbit.pitch;UpdateCamera();CHECK(orbit.pitch==pitch);pc::last_frame=pc::Clock::now()-std::chrono::milliseconds(16);pc::PublishFrame();UpdateCamera();CHECK(orbit.pitch==pitch);
        std::printf("PASS WM_INPUT dy=%d invert=%d armed=%d aiming=%d ->native forwardY=%+.7f, gun ray same sign; serial consumed once\n",dy,inverted,armed,aiming,forward.y);
    }
    std::puts("PASS positive normal/inverted vertical contract through actual host WM_INPUT/Publish/Snapshot, native3FD30/3DE00 camera and native57730 firearm/147B30 nearest-ray assembly. No window input/game launch.");
    std::puts("LIMIT: Win32 raw payload/focus and world intersection geometry are controlled; automatic camera mode selection is checked by separate dispatch fixture.");
}
