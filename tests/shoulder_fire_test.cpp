#include "../src/game/shoulder_fire.cpp"
#include "../src/game/pc_crouch.cpp"
#include "cpu/x86_ops.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
bool native_hooks=true,available=true,held=false,enabled=true,camera=true;
bool logical_host_input=false;
uint64_t serial=0,epoch=1;
uint32_t press_age=0;
constexpr uint32_t input_object=0x5000,hero=0x6000,body=0x8000,controller=0xa000,registry=0x10000;
uint32_t physical_before=0;
namespace mem{bool IsCommitted(uint32_t p){return p>=0x1000&&p<0x400000;}}
namespace logx { void Write(Level, const char*, ...) {} }
bool MinorityShoulderGrabTarget(X86Context&,uint8_t*,uint32_t,uint32_t,uint64_t,uint32_t& target){target=0;return false;}
namespace pc{bool ShoulderCameraEnabled(){return enabled;}bool FireSnapshot(bool& h,uint64_t& s,uint64_t& e,uint32_t& age){h=held;s=serial;e=epoch;age=press_age;return available;}
bool GameplayActionSnapshot(GameplayActions& actions){actions={};actions.attack=held;actions.epoch=epoch;return logical_host_input&&available;}}
bool MinorityShoulderHeading(uint8_t*,uint32_t h,float& x,float& z){x=0;z=1;return camera&&h==hero;}
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
#include "../analysis/pc_crouch_native_fixture.inc"
#include "../analysis/shoulder_fire_native_fixture.inc"
X86_FUNC(sub_000293D0){ctx.eax=0;ctx.esp+=4;}
void x86_icall(X86Context& c,uint8_t* b,uint32_t a){if(a==0x57100)sub_00057100(c,b);else if(a==0x57150)sub_00057150(c,b);else CHECK(false);}
X86Context Context(){X86Context c{};c.esp=0x18000;c.fcw=0x27f;c.ecx=controller;W(c.esp,0xfffffff0u);return c;}
bool Held(){auto c=Context();sub_00057100(c,guest.data());CHECK(c.esp==0x18004);return(c.eax&255)!=0;}
bool Edge(bool release=false){auto c=Context();W(c.esp+4,unsigned(release));sub_00057150(c,guest.data());CHECK(c.esp==0x18008);return(c.eax&255)!=0;}
void Request(){auto c=Context();W(c.esp+4,hero);W(c.esp+8,0u);sub_00057EA0(c,guest.data());CHECK(c.esp==0x1800c);}
void Setup(unsigned config=0){
    std::fill(guest.begin(),guest.end(),0);shoulder_fire::state={};shoulder_fire::native_call=false;
    native_hooks=available=enabled=camera=true;held=false;serial=0;epoch=1;physical_before=0;press_age=0;
    logical_host_input=false;action_edges={};
    W(0x2dc084,input_object);W(0x2df858,0x11000u);W(0x11000,3u);W(0x11010,0x11100u);W(0x1110c,3u);
    W(0x2dafe8,0x12000u);W(0x12110,hero);W(0x2db9f8,registry);W(registry+0xa8,hero);W(registry+0xac,1u);W(hero+0x134,0x2008u);
    W(hero+0x54,hero+0x14);W(hero+0x13c,controller);W(hero+0x130,body);W(controller+4,0x40000u);W(controller+0xe8,12.5f);
    for(unsigned i=0;i<16;++i)W(input_object+0x10+i*4,presets[config][i]);
    W(0x287628,2u);W(0x28762c,5u);W(0x287630,4u);
    CHECK(!Held());
}
void Frame(bool host,uint32_t physical=0){
    if(host&&!held)++serial;held=host;
    W(input_object,physical&~physical_before);W(input_object+8,physical);physical_before=physical;
    W(input_object+0x100,0u);W(input_object+0x104,0u);
    auto c=Context();c.ecx=input_object;sub_00050060(c,guest.data());CHECK(c.esp==0x18004);
}
void Presets(){
    pc::State host{};host.Key(1,true);host.Publish(1./60,1,false);input::Pad pad{};host.Merge(pad,pc::kDefaults);CHECK(pad.analog[7]==255);
    for(unsigned config=0;config<4;++config){
        Setup(config);Frame(true,1u<<7);CHECK(Held());CHECK(Edge());CHECK(!Edge());Frame(true,1u<<7);CHECK(Held()&&!Edge());
        Frame(false);CHECK(!Held()&&Edge(true)&&!Edge(true));
        Setup(config);Frame(true,1u<<7);Request();CHECK((R<uint32_t>(controller+0xd8)&0x30)==0x30);CHECK(R<float>(controller+0x100)==12.5f);
        Frame(true,1u<<7);Request();CHECK(R<uint32_t>(controller+0xd8)&0x10);
        Frame(false);Request();CHECK(!(R<uint32_t>(controller+0xd8)&0x10));
        // A real controller's original fire binding remains effective beside focused PC input_object.
        Setup(config);const auto button=presets[config][2];Frame(false,1u<<button);CHECK(Held()&&Edge()&&!Edge());
        Frame(true,1u<<button);CHECK(Edge());Frame(false,1u<<button);CHECK(Held()&&!Edge(true));Frame(false);CHECK(!Held()&&Edge(true));
        Setup(config);native_hooks=false;Frame(true,1u<<7);CHECK(Held()==(config>=2));
    }
}
void Scope(){
    for(unsigned mode=0;mode<7;++mode){Setup();Frame(true);
        if(mode==0)available=false;if(mode==1)enabled=false;if(mode==2)camera=false;
        if(mode==3)W(controller+4,0u);if(mode==4)W(registry+0xac,2u);
        if(mode==5){W(body+0xf8,0x22000u);W(0x2200c,8u);}if(mode==6){W(hero+12,0x22000u);W(0x22008,0x23000u);}
        CHECK(!Held()&&!Edge());
    }
    Setup();Frame(true);CHECK(Edge());++epoch;CHECK(!Held()&&!Edge());Frame(false);CHECK(!Held());Frame(true);CHECK(Held()&&Edge());
    Setup();++serial;CHECK(!held&&Held()&&!Edge(true)&&Edge()&&!Edge()&&!Held()&&Edge(true)&&!Edge(true)); // Tap entirely between native queries; release query cannot consume its pending release early.
    Setup();++serial;press_age=251;CHECK(!Held()&&!Edge()&&!Edge(true));++serial;press_age=250;CHECK(Held()&&Edge()&&!Held()&&Edge(true));
    Setup();++serial;CHECK(Held());press_age=251;CHECK(!Held()&&!Edge()&&!Edge(true));
    Setup();Frame(true);available=false;CHECK(!Held());available=true;++epoch;CHECK(!Held()&&!Edge());Frame(false);Frame(true);CHECK(Edge());
    Setup();Frame(true);CHECK(Held());auto c=Context();c.ecx=controller+0x100;const auto cpu=c;CHECK(!MinorityShoulderFireHeld(c,guest.data()));CHECK(!std::memcmp(&cpu,&c,sizeof(c)));CHECK(Held());
    Setup();Frame(true);auto d=Context();d.eax=0xabcdef00;const auto before=d;std::array<uint8_t,0x800> scratch{};std::memcpy(scratch.data(),guest.data()+d.esp-0x800,0x800);W(d.esp+4,0u);
    CHECK(MinorityShoulderFireEdge(d,guest.data()));auto expected=before;expected.eax|=1;CHECK(!std::memcmp(&expected,&d,sizeof(d)));CHECK(!std::memcmp(scratch.data(),guest.data()+d.esp-0x800,0x800));
}
void LogicalInputIntegration(){
    for(unsigned config=0;config<4;++config)for(bool shoulder:{false,true}){
        Setup(config);enabled=shoulder;logical_host_input=true;Frame(false);CHECK(!Held());
        Frame(true);CHECK((R<uint32_t>(input_object+0xfc)&32)&&Held()&&Edge()&&!Edge());
        Frame(true);CHECK(Held()&&!Edge());Frame(false);CHECK(!Held()&&Edge(true)&&!Edge(true));
        Frame(true);Request();CHECK((R<uint32_t>(controller+0xd8)&0x30)==0x30);
        CHECK(R<float>(controller+0x100)==12.5f&&!Edge());
        Frame(false);Request();CHECK(!(R<uint32_t>(controller+0xd8)&0x10)&&!(R<uint32_t>(input_object+0x104)&32)&&!Held());
        // Releasing PC attack cannot release a physical controller's held fire.
        Frame(true,1u<<presets[config][2]);CHECK(Held()&&Edge()&&!Edge());
        Frame(false,1u<<presets[config][2]);CHECK(Held()&&!Edge(true));
        Frame(false);CHECK(!Held());
        // Original57150 consumes one released action per query; presets1/2
        // assign both actions2 and5 to this physical button.
        const unsigned releases=presets[config][2]==presets[config][5]?2u:1u;
        for(unsigned i=0;i<releases;++i)CHECK(Edge(true));CHECK(!Edge(true));
    }
}
void Interrupted(){
    for(unsigned mode=0;mode<7;++mode){
        Setup();W(body+0x140,0x24000u);W(0x24004,hero);W(0x24088,1u);
        if(mode<2)W(0x24088,mode?3u:0u);
        if(mode==2){W(body+0xf8,0x22000u);W(0x2200c,8u);}
        if(mode>=3)W(body+0x30,std::array<unsigned,4>{1,8,0x13,0x16}[mode-3]);
        Frame(true);W(controller+0xd8,0xa030u);W(controller+0x100,0.f);
        auto c=Context();c.esi=hero;c.ebp=controller;const auto before=c;
        MinorityShoulderFireFrame(c,guest.data());CHECK(!std::memcmp(&before,&c,sizeof(c)));
        CHECK(R<uint32_t>(controller+0xd8)==0xa000&&R<float>(controller+0x100)==12.5f);
        // Native request can still see a physical/logical press: discard again before the fire consumer.
        W(controller+0xd8,0xa030u);W(c.esp+0x1c,hero);W(c.esp+0x14,controller);
        MinorityShoulderFireRequest(c,guest.data());CHECK(R<uint32_t>(controller+0xd8)==0xa000);
        W(body+0xf8,0u);W(body+0x30,0u);W(0x24088,1u);
        CHECK(!Edge());Request();CHECK(!(R<uint32_t>(controller+0xd8)&0x20));
        Frame(false);Frame(true);Request();CHECK((R<uint32_t>(controller+0xd8)&0x30)==0x30);
    }
    Setup();W(body+0x140,0x24000u);W(0x24004,hero);W(0x24088,1u);W(controller+0xd8,0x30u);
    auto c=Context();c.esi=hero;c.ebp=controller;auto memory=guest;
    MinorityShoulderFireFrame(c,guest.data());CHECK(memory==guest); // Available gun keeps authored firing.
    W(0x24088,0u);enabled=false;memory=guest;MinorityShoulderFireFrame(c,guest.data());CHECK(memory==guest);
    enabled=true;c.esi=hero+4;MinorityShoulderFireFrame(c,guest.data());CHECK(memory==guest);
    c.esi=hero;W(registry+0xac,2u);memory=guest;MinorityShoulderFireFrame(c,guest.data());CHECK(memory==guest);
    std::puts("PASS interrupted fire discards native/PC pending press, resets catch-up timer, preserves unrelated flags/CPU, requires fresh press after recovery; ready/classic/NPC/stale owner unchanged");
}
int main(){Presets();Scope();LogicalInputIntegration();Interrupted();std::puts("PASS actual native four-preset input/fire held/consumed edges/fire-request timer and release; focused PC plus physical controller, tap/hold/release, epoch/scope/scratch and omitted-hook controls; connected logical action5 plus shoulder fire consumes one press/release with shoulder on and off");}
