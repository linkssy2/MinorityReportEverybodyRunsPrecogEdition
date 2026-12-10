#ifndef MR_PC_ACTIONS_SOURCE
#define MR_PC_ACTIONS_SOURCE "../src/game/pc_crouch.cpp"
#endif
#include MR_PC_ACTIONS_SOURCE
#include "cpu/x86_ops.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000);
bool native_hooks = true, host_available = true, host_held = false;
bool shoulder=false,wheel_requested=false;
pc::WheelInventory published_wheel{};
pc::GameplayActions host_actions{};
uint64_t host_epoch = 1;
unsigned snapshots = 0;
unsigned reload_reports = 0;
uint32_t denied_page = UINT32_MAX, last_physical = 0;
constexpr uint32_t input_object = 0x5000, flow = 0x6000, child = 0x7000, preset = 0x8000;
namespace pc {
bool WeaponWheelRequested(){return wheel_requested;}
void PublishWeaponWheel(const WheelInventory& value){published_wheel=value;}
 bool GameplayActionSnapshot(GameplayActions& actions) { ++snapshots; actions=host_actions; actions.crouch=host_held; actions.epoch=host_epoch; return host_available; } }
namespace pc {bool ShoulderCameraEnabled(){return shoulder;}}
namespace mem { bool IsCommitted(uint32_t page) { return page>=0x1000 && page<0x400000 && page!=denied_page; } }
namespace logx { void Write(Level, const char* format, ...) { if(std::strstr(format,"event=pc_reload stage=collector"))++reload_reports; } }
void x86_trap(X86Context&,uint32_t address,const char* reason){std::fprintf(stderr,"native trap %08x: %s\n",address,reason);CHECK(false);}
bool MinorityShoulderGrabTarget(X86Context&,uint8_t*,uint32_t,uint32_t,uint64_t,uint32_t& target){target=0;return false;}
template<class T> void W(uint32_t a,T v) { std::memcpy(guest.data()+a,&v,sizeof(v)); }
template<class T> T R(uint32_t a) { T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v; }
#include "../analysis/pc_crouch_native_fixture.inc"
#include "../analysis/pc_actions_fire_fixture.inc"
#include "../analysis/pc_weapon_request_fixture.inc"
X86Context Context() { X86Context c{};c.esp=0x18000;c.fcw=0x27f;W(c.esp,0xfffffff0u);return c; }
void Setup(unsigned config=0) {
    wheel_requested=false;published_wheel={};
    std::fill(guest.begin(),guest.end(),0);action_edges={};weapon_choice={};reload_input={};pc_pulses={};host_actions={};snapshots=0;shoulder=false;
    native_hooks=host_available=true;host_held=false;host_epoch=1;last_physical=0;denied_page=UINT32_MAX;
    W(0x2dc084,input_object);W(0x2df858,flow);W(flow,3u);W(flow+0x10,child);W(child+0xc,3u);
    W(0x287628,2u);W(0x28762c,5u);W(0x287630,4u);
    for (unsigned i=0;i<16;++i) { W(input_object+0x10+i*4,16u);W(preset+4+i*4,presets[config][i]); }
    auto c=Context();c.ecx=preset;sub_00050860(c,guest.data());CHECK(c.esp==0x18004);
    CHECK(R<uint32_t>(input_object+0x14)==(config<2?4u:6u));
}
struct Edges { uint32_t held,pressed,released; };
Edges Step(bool held,uint32_t physical=0) {
    host_held=held;W(input_object,physical & ~last_physical);W(input_object+8,physical);last_physical=physical;
    W(input_object+0x100,0u);W(input_object+0x104,0u);
    auto c=Context();c.ecx=input_object;c.ebx=0x12345678;c.ebp=0xabcdef12;c.esi=0x23456789;c.edi=0x98765432;
    const unsigned calls=snapshots;
    sub_00050060(c,guest.data());CHECK(c.esp==0x18004);CHECK(c.ebx==0x12345678 && c.ebp==0xabcdef12 && c.esi==0x23456789 && c.edi==0x98765432);
    CHECK(snapshots==calls+unsigned(native_hooks));
    return {R<uint32_t>(input_object+0xfc),R<uint32_t>(input_object+0x100),R<uint32_t>(input_object+0x104)};
}
void Exact(Edges e,uint32_t h,uint32_t p,uint32_t r) {
    if (e.held!=h || e.pressed!=p || e.released!=r)
        std::fprintf(stderr,"edges actual=%x/%x/%x expected=%x/%x/%x hooks=%u host=%u toggle=%x mask=%x\n",e.held,e.pressed,e.released,h,p,r,unsigned(native_hooks),unsigned(host_held),R<uint32_t>(input_object+0x108),R<uint32_t>(input_object+0x10c));
    CHECK(e.held==h && e.pressed==p && e.released==r);
}
X86Context HookContext(uint32_t bit=1) {
    X86Context c;std::memset(&c,0xa5,sizeof(c));c.eax=input_object;c.ebx=input_object+(bit>=32?0x24:0x14);c.edi=bit>=32?6:2;c.edx=bit;c.ebp=R<uint32_t>(input_object+0xfc);return c;
}
void Guard(X86Context c) {
    const auto before=c;const auto bytes=guest;MinorityPcActions(c,guest.data());CHECK(!std::memcmp(&c,&before,sizeof(c)));CHECK(guest==bytes);
}
Edges Actions(uint32_t mask,uint32_t physical=0) {
    host_actions.jump=(mask&1)!=0;host_actions.grab=(mask&8)!=0;host_actions.kick=(mask&16)!=0;host_actions.attack=(mask&32)!=0;host_actions.weapon=(mask&64)!=0;
    return Step((mask&2)!=0,physical);
}
bool FireHeld() { auto c=Context();c.ecx=0x9000;sub_00057100(c,guest.data());CHECK(c.esp==0x18004);return (c.eax&255)!=0; }
bool FireEdge(bool release=false) { auto c=Context();c.ecx=0x9000;W(c.esp+4,unsigned(release));sub_00057150(c,guest.data());CHECK(c.esp==0x18008);return (c.eax&255)!=0; }
void LogicalActions() {
    for(unsigned config=0;config<4;++config) {
        for(unsigned action:{0u,1u,3u,5u,6u}) {
            const uint32_t bit=1u<<action;
            Setup(config);Exact(Actions(bit),bit,bit,0);Exact(Actions(bit),bit,0,0);Exact(Actions(0),0,0,bit);
            Setup(config);W(input_object+0x108,bit);Exact(Actions(bit),bit,bit,0);Exact(Actions(bit),bit,0,0);
            Exact(Actions(0),bit,0,0);Exact(Actions(bit),0,0,bit);
            Setup(config);const uint32_t physical=1u<<presets[config][action];
            auto e=Actions(bit,physical);CHECK((e.held&bit)&&(e.pressed&bit));
            e=Actions(0,physical);CHECK((e.held&bit)&&!(e.released&bit));e=Actions(0);CHECK(!(e.held&bit)&&(e.released&bit));
            Setup(config);W(input_object+0x108,bit);e=Actions(bit,physical);CHECK((e.held&bit)&&(e.pressed&bit));
            e=Actions(0);CHECK(e.held&bit);e=Actions(bit);CHECK(!(e.held&bit)&&(e.released&bit));
            Setup(config);W(input_object+0x10c,bit);Exact(Actions(bit),0,0,0);W(input_object+0x10c,0u);Exact(Actions(bit),bit,bit,0);
            Setup(config);W(input_object+0x108,bit);W(input_object+0x10c,bit);Exact(Actions(bit),0,0,0);
            W(input_object+0x10c,0u);Exact(Actions(bit),0,0,0);Actions(0);Exact(Actions(bit),bit,bit,0);
            Setup(config);Actions(bit);host_available=false;Exact(Actions(bit),0,0,bit);host_available=true;++host_epoch;Exact(Actions(0),0,0,0);
            Setup(config);native_hooks=false;Exact(Actions(bit),0,0,0);
        }
        Setup(config);Exact(Actions(107),107,107,0);Exact(Actions(8),8,0,99);Exact(Actions(0),0,0,8);
        Setup(config);Actions(32);CHECK(FireHeld()&&FireEdge()&&!FireEdge());Actions(32);CHECK(FireHeld()&&!FireEdge());
        Actions(0);CHECK(!FireHeld()&&FireEdge(true)&&!FireEdge(true)); // actual original fire path, no shoulder hook
    }
    // Invalid/nonlocal calls cannot reuse another input update's cached publication.
    Setup();Actions(43);auto c=HookContext(8);++c.esp;Guard(c);
}
void ReloadXInput(){
    auto filtered=[](){MinorityPcReloadX(guest.data(),input_object);return Edges{R<uint32_t>(input_object+0xfc),R<uint32_t>(input_object+0x100),R<uint32_t>(input_object+0x104)};};
    for(unsigned config=0;config<4;++config){
        Setup(config);Actions(0,2);CHECK(R<uint32_t>(input_object+0xfc)&(config%2?8u:16u));Exact(filtered(),0,0,0);
        Actions(0,2);Exact(filtered(),0,0,0);Actions(0);Exact(filtered(),0,0,0);
        Actions(8,2);Exact(filtered(),8,8,0);if(config%2)CHECK(!action_edges.native_press&&!action_edges.native_block);Actions(8,2);Exact(filtered(),8,0,0);
        Actions(8,0);Exact(filtered(),8,0,0);Actions(0,2);Exact(filtered(),0,0,8);
        Actions(8,2);Exact(filtered(),8,8,0);Actions(0,2);Exact(filtered(),0,0,8);
        Actions(32,2);Exact(filtered(),32,32,0);CHECK(FireHeld());
        Setup(config);W(input_object+0x10c,8u);Actions(8,2);Exact(filtered(),0,0,0);
        Setup(config);Actions(0,2);const auto original=guest;uint32_t bad=input_object+0x100;MinorityPcReloadX(guest.data(),bad);CHECK(guest==original);
        CHECK(MinorityPcReloadX(guest.data(),input_object));CHECK(!MinorityPcReloadX(guest.data(),input_object));
        // Repeated collector calls for the same raw publication cannot repeat it.
        auto c=Context();c.ecx=input_object;sub_00050060(c,guest.data());CHECK(!MinorityPcReloadX(guest.data(),input_object));
        Actions(0,2);CHECK(!MinorityPcReloadX(guest.data(),input_object)); // switched weapon, same held X
        Actions(0);Actions(0,2);CHECK(MinorityPcReloadX(guest.data(),input_object)); // release elsewhere, return + repress
        Setup(config);host_available=false;Actions(0,2);CHECK(MinorityPcReloadX(guest.data(),input_object)); // physical-only
        Setup(config);Actions(64,2);CHECK(MinorityPcReloadX(guest.data(),input_object)); // first draw and R together
        Setup(config);Actions(0,2);c=Context();c.ecx=input_object;sub_00050060(c,guest.data());
        CHECK(MinorityPcReloadX(guest.data(),input_object)); // repeat before consumption retains one event
        Setup(config);last_physical=2;Actions(0,2);CHECK(!MinorityPcReloadX(guest.data(),input_object)); // already held before first publication
    }
    std::puts("PASS contextual R/physical X filtering across4 presets; independent E press/hold/release while X held, X release while E held, LMB fire preserved, masks and invalid-owner no-op.");
}
void WeaponRequest() {
    constexpr uint32_t controller=0x9000,hero=0xa000,body=0xb000,procedural=0xc000;
    auto request=[&] {
        auto c=Context();c.edi=0;W(c.esp+0x10,controller);W(c.esp+0x14,input_object);W(c.esp+0x20,hero);
        NativeWeaponRequest(c,guest.data());CHECK(c.esp==0x18000);return R<uint32_t>(controller+0xd8);
    };
    for(unsigned config=0;config<4;++config)for(bool toggle:{false,true}) {
        Setup(config);W(input_object+0x108,toggle?64u:0u);W(hero+0x130,body);W(body+0x140,procedural);W(procedural+0x88,3u);
        W(controller+0xd8,0x12340000u);Actions(64);CHECK(request()==0x12340040u);Actions(64);CHECK(request()==0x12340040u);
        Actions(0);CHECK(request()==(toggle?0x12340040u:0x12340080u));
        if(toggle){Actions(64);CHECK(request()==0x12340080u);Actions(0);}
        // The next fresh press draws again; firing remains its independent action5.
        Actions(64);CHECK(request()==0x12340040u);CHECK(!FireHeld());
        Actions(96);CHECK(request()==0x12340040u&&FireHeld()&&FireEdge());
        // Native procedural mask still defers holstering. No forced state or inventory writes.
        Actions(0);if(toggle){Actions(64);Actions(0);}W(0x2e20b8,8u);CHECK(request()==0x12340040u);
        W(0x2e20b8,0u);CHECK(request()==0x12340080u);
    }
    // Exact old synthesized report cannot reach arm action6 in any retail preset.
    for(unsigned config=0;config<4;++config){
        Setup(config);native_hooks=false;Actions(64);CHECK(!(R<uint32_t>(input_object+0xfc)&64));
    }
    std::puts("PASS four-preset dedicated weapon input reaches original arm/holster request bits, hold/toggle setting, fire coexistence and native deferred-holster mask; equipment availability/animation not simulated");
}
void ShoulderWeaponToggle(){
    constexpr uint32_t actor=0xa000,controller=0x9000,body=0xb000,procedural=0xc000;
    auto prepare=[&](unsigned preset,bool toggle){
        Setup(preset);shoulder=true;W(input_object+0x108,toggle?64u:0u);
        W(0x2dafe8,0xd000u);W(0xd110,actor);W(actor+0x134,0x2008u);W(actor+0x13c,controller);
        W(0x2db9f8,0xe000u);W(0xe0a8,actor);W(0xe0ac,1u);W(actor+0x130,body);W(body+0x140,procedural);W(procedural+0x88,3u);
    };
    auto request=[&]{auto c=Context();c.edi=0;W(c.esp+0x10,controller);W(c.esp+0x14,input_object);W(c.esp+0x20,actor);NativeWeaponRequest(c,guest.data());return R<uint32_t>(controller+0xd8)&0xc0;};
    for(unsigned preset=0;preset<4;++preset)for(bool toggle:{false,true}){
        prepare(preset,toggle);Exact(Actions(64),64,64,0);CHECK(request()==0x40);Exact(Actions(64),64,0,0);Exact(Actions(0),64,0,0);CHECK(request()==0x40);
        for(unsigned n=0;n<120;++n)Exact(Actions(0),64,0,0);
        Exact(Actions(64),0,0,64);CHECK(request()==0x80);Exact(Actions(64),0,0,0);Exact(Actions(0),0,0,0);
        Exact(Actions(64),64,64,0);Actions(0);CHECK(request()==0x40);
        host_available=false;Exact(Actions(0),64,0,0);CHECK(request()==0x40);host_available=true;++host_epoch;
        Exact(Actions(64),64,0,0);Exact(Actions(64),64,0,0);Exact(Actions(0),64,0,0);Exact(Actions(64),0,0,64);CHECK(request()==0x80);
        // Physical-only and simultaneous PC/pad behavior preserves the original setting.
        const uint32_t physical=1u<<presets[preset][6];
        prepare(preset,toggle);Actions(64);Actions(0);auto e=Actions(64,physical);
        CHECK(bool(e.held&64)==!toggle);CHECK(!weapon_choice.active);e=Actions(0);CHECK(bool(e.held&64)==false);
        prepare(preset,toggle);e=Actions(64,physical);CHECK(e.held&64);CHECK(!weapon_choice.active);
        e=Actions(0);CHECK(bool(e.held&64)==toggle);
        // Masked presses are consumed; releasing the mask cannot arm by itself.
        prepare(preset,toggle);W(input_object+0x10c,64u);Exact(Actions(64),0,0,0);W(input_object+0x10c,0u);Exact(Actions(64),0,0,0);
        Actions(0);Exact(Actions(64),64,64,0);W(input_object+0x10c,64u);Exact(Actions(0),0,0,64);W(input_object+0x10c,0u);Exact(Actions(0),0,0,0);
        // Original equipment cancellation must not become an automatic later draw.
        prepare(preset,toggle);Actions(64);Actions(0);auto c=Context();c.ecx=input_object;W(c.esp+4,6u);sub_0004FF60(c,guest.data());CHECK(c.esp==0x18008);
        Exact(Actions(0),0,0,0);CHECK(!weapon_choice.active);Exact(Actions(64),64,64,0);
        // Mode and actor ownership changes cannot carry a PC latch to another hero.
        Actions(0);shoulder=false;e=Actions(0);CHECK(bool(e.held&64)==toggle&&!weapon_choice.active);
        prepare(preset,toggle);Actions(64);Actions(0);W(0xe0ac,2u);Actions(0);CHECK(!weapon_choice.active);
        prepare(preset,toggle);Actions(64);Actions(0);W(actor+0x134,0x4008u);W(0xe0ac,2u);W(input_object+0xfc,0u);Exact(Actions(0),0,0,0);CHECK(!weapon_choice.active);
        prepare(preset,toggle);Actions(64);W(actor+0x134,0x4008u);W(0xe0ac,2u);W(input_object+0xfc,0u);Exact(Actions(64),0,0,0);CHECK(!weapon_choice.active);
        Actions(0);Exact(Actions(64),64,64,0);
    }
    std::puts("PASS shoulder PC draw/holster toggles across4presets/bothnative modes;120released frames, secondpress, focus/epoch, physicaltakeover/coalescing, masks, original4FF60cancel, cameraoff/newhero; native request bits unchanged");
}
#include "pc_dedicated_actions_cases.inc"
int main() {
    for (unsigned config=0;config<4;++config) {
        Setup(config);Exact(Step(false),0,0,0);Exact(Step(true),2,2,0);Exact(Step(true),2,0,0);Exact(Step(false),0,0,2);
        // A published short tap is held for one native sample; the native edge is consumed once.
        Exact(Step(true),2,2,0);auto c=Context();c.ecx=input_object;W(c.esp+4,1u);
        sub_0004FF20(c,guest.data());CHECK((c.eax&255)==1 && c.esp==0x18008);
        c=Context();c.ecx=input_object;W(c.esp+4,1u);W(c.esp+8,0u);
        sub_0004FE90(c,guest.data());CHECK((c.eax&255)==1 && c.esp==0x1800c);
        c=Context();c.ecx=input_object;W(c.esp+4,1u);W(c.esp+8,0u);sub_0004FE90(c,guest.data());CHECK((c.eax&255)==0);
        Exact(Step(false),0,0,2);
        // A physical preset's crouch remains native even when PC releases.
        const uint32_t pad=1u<<R<uint32_t>(input_object+0x14);
        auto e=Step(true,pad);CHECK(e.held&2);e=Step(false,pad);CHECK((e.held&2) && !(e.released&2));
        e=Step(false);CHECK(!(e.held&2) && (e.released&2));
        Setup(config);native_hooks=false;Exact(Step(true),0,0,0); // omitted-hook negative control
    }
    Setup();W(input_object+0x108,2u);Exact(Step(true),2,2,0);Exact(Step(true),2,0,0);Exact(Step(false),2,0,0);Exact(Step(true),0,0,2);
    Setup();W(input_object+0x108,2u);auto e=Step(true,1u<<4);CHECK((e.held&2) && (e.pressed&2)); // same physical/PC press toggles once
    e=Step(false);CHECK(e.held&2);e=Step(true);CHECK(!(e.held&2) && (e.released&2));
    Setup();W(input_object+0x10c,2u);Exact(Step(true),0,0,0);W(input_object+0x10c,0u);Exact(Step(true),2,2,0);
    Setup();W(input_object+0x108,2u);W(input_object+0x10c,2u);Exact(Step(true),0,0,0);W(input_object+0x10c,0u);Exact(Step(true),0,0,0);Step(false);Exact(Step(true),2,2,0);
    Setup();W(flow,1u);W(input_object+0x10c,2u);Exact(Step(true),2,2,0); // native mask only applies in gameplay3/3
    Setup();Exact(Step(true),2,2,0);host_available=false;Exact(Step(true),0,0,2);host_available=true;++host_epoch;Exact(Step(false),0,0,0);
    Setup();W(input_object+0x108,2u);Exact(Step(true),2,2,0);host_available=false;Exact(Step(false),2,0,0);host_available=true;++host_epoch;Exact(Step(false),2,0,0);Exact(Step(true),0,0,2);
    Setup();host_actions.jump=true;auto c=HookContext();const auto before=c;auto bytes=guest;MinorityPcActions(c,guest.data());CHECK(!std::memcmp(&c,&before,sizeof(c)));W(input_object+0xfc,0u);CHECK(guest==bytes);
    Setup();host_actions.jump=true;c=HookContext();c.edi=6;c.edx=32;Guard(c);
    c=HookContext();c.eax+=0x100;c.ebx+=0x100;Guard(c);
    c=HookContext();c.ebx+=4;Guard(c);
    c=HookContext();denied_page=input_object;Guard(c);denied_page=UINT32_MAX;
    W(flow+0x10,0u);Guard(HookContext());
    LogicalActions();
    WeaponRequest();
    ShoulderWeaponToggle();
    ReloadXInput();
    DedicatedActions();
    WeaponWheelSelection();
    Setup();reload_diagnostic_attempts=reload_reports=0;
    for(unsigned i=1;i<=70;++i){
        host_actions.serial=i;host_actions.reload_serial=i;
        auto context=HookContext();const auto cpu=context;const auto memory=guest;
        MinorityPcActions(context,guest.data());
        CHECK(!std::memcmp(&context,&cpu,sizeof(cpu))&&guest==memory);
        CHECK(reload_reports==(diag::Enabled?std::min(i,64u):0u));
        MinorityPcActions(context,guest.data());CHECK(reload_reports==(diag::Enabled?std::min(i,64u):0u));
    }
    std::puts("PASS fresh R collector diagnostics: normal log capped64, no repeated publication log, unchanged CPU/guest state");
    std::puts("PASS actual native50060 edges/4FF20 queries/4FE90 consumption/50860 four presets: jump/crouch/block-grab/attack/weapon, held/tap/release, toggle coalescing, masks, epoch/focus, one coherent snapshot, ownership, CPU/memory preservation, omitted-hook negative control; original57100/57150 firearm input works without shoulder hooks");
}
