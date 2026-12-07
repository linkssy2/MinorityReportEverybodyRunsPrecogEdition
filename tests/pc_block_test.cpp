#include "../src/game/pc_crouch.cpp"
#include "cpu/x86_ops.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
pc::GameplayActions host{};
bool native_hooks=true,available=true,target=true,obstructed=false,allocation=true;
bool shoulder=false;
unsigned grapples=0,commands=0,contextual_queries=0;
uint32_t command_type=0,command_subtype=0,physical_before=0;
uint32_t requested_target=0;
std::vector<std::string> diagnostic_rows;
constexpr uint32_t input_object=0x5000,hero=0x6000,body=0x8000,controller=0xa000,stack=0x18000;
template<class T>void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){CHECK(a+sizeof(T)<=guest.size());T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
namespace mem{bool IsCommitted(uint32_t a){return a>=0x1000&&a<0x400000;}}
namespace pc{
bool WeaponWheelRequested(){return false;}
void PublishWeaponWheel(const WheelInventory&){}
bool GameplayActionSnapshot(GameplayActions& a){a=host;return available;}}
namespace pc{bool ShoulderCameraEnabled(){return shoulder;}}
bool MinorityShoulderGrabTarget(X86Context&,uint8_t*,uint32_t,uint32_t,uint64_t,uint32_t& target){++contextual_queries;target=0;return false;}
namespace logx { void Write(Level, const char* format, ...) { char buffer[2048];va_list ap;va_start(ap,format);std::vsnprintf(buffer,sizeof(buffer),format,ap);va_end(ap);diagnostic_rows.emplace_back(buffer); } }
#include "../analysis/pc_crouch_native_fixture.inc"
#include "../analysis/pc_block_native_fixture.inc"
X86_FUNC(sub_000F7BA0){CHECK(ctx.ecx==controller+4);ctx.eax=target?0xd000:0;ctx.esp+=8;}
X86_FUNC(sub_00035E00){CHECK(R<uint32_t>(ctx.esp+4)==0x4000);ctx.eax=0xe000;ctx.esp+=8;}
X86_FUNC(sub_00029390){CHECK(false);}
X86_FUNC(sub_001171F0){CHECK(false);}
X86_FUNC(sub_00035C20){CHECK(ctx.ecx==hero||ctx.ecx==0xe000);ctx.esp+=4;}
X86_FUNC(sub_00147B30){CHECK(R<uint32_t>(ctx.esp+4)==hero+0x44&&R<uint32_t>(ctx.esp+8)==0xe044);ctx.eax=unsigned(obstructed);ctx.esp+=4;}
void x86_icall(X86Context& ctx,uint8_t*,uint32_t address){CHECK(address==0x123456&&ctx.ecx==hero&&R<uint32_t>(ctx.esp+4)==0x83);ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_000B49A0){CHECK(R<uint32_t>(ctx.esp+4)==0x1c||R<uint32_t>(ctx.esp+4)==0x18);ctx.eax=allocation?0xc000:0;ctx.esp+=12;}
X86_FUNC(sub_00106E50){CHECK(ctx.ecx==body);const auto command=R<uint32_t>(ctx.esp+4);if(!command){ctx.esp+=8;return;}CHECK(command==0xc000);if(R<uint32_t>(command+0xc)==0x12){++grapples;requested_target=R<uint32_t>(command+0x14);}else{++commands;command_type=R<uint32_t>(command+0xc);command_subtype=R<uint32_t>(command+0x10);}ctx.esp+=8;}
void Setup(unsigned config=0,bool armed=false){
    std::fill(guest.begin(),guest.end(),0);action_edges={};weapon_choice={};host={};host.epoch=1;shoulder=false;
    native_hooks=available=target=allocation=true;obstructed=false;grapples=commands=contextual_queries=0;command_type=command_subtype=physical_before=requested_target=0;
    W(0x2dc084,input_object);W(0x2df858,0x10000u);W(0x10000,3u);W(0x10010,0x11000u);W(0x1100c,3u);
    W(0x2dafe8,0x12000u);W(0x12110,hero);W(hero+0x130,body);W(hero+0x13c,controller);W(hero+0x134,0x2008u);
    W(0x2db9f8,0x13000u);W(0x130a8,hero);W(0x130ac,1u);W(controller+4,(armed?0x40000u:0u)|1u);
    for(unsigned i=0;i<16;++i)W(input_object+0x10+i*4,presets[config][i]);
    W(0xd010,0x4000u);W(0xe130,0xf000u);W(0xf080,1u);W(0xf030,0x16u);
    W(controller+0x14,0xd004u);W(0xd004,controller+0x18);W(0xd00c,0u);W(0x130a0,0xe000u);W(0x130a4,2u);
    W(hero+0x54,hero+0x14);W(0xe054,0xe014u);W(hero,0x15000u);W(0x15188,0x123456u);
}
void Input(bool block,bool grab,uint32_t physical=0){
    host.block=block;host.grab=grab;W(input_object,physical&~physical_before);W(input_object+8,physical);physical_before=physical;
    W(input_object+0x100,0u);W(input_object+0x104,0u);
    X86Context c{};c.esp=stack;c.ecx=input_object;c.fcw=0x27f;W(c.esp,0xf00du);sub_00050060(c,guest.data());CHECK(c.esp==stack+4);
}
X86Context DecisionContext(){
    X86Context c{};c.esp=stack;c.esi=hero;c.ebp=controller;c.edi=0xb100;c.fcw=0x27f;
    for(unsigned i=0;i<4;++i)W(stack+i*4,0xfeed0000u+i);
    W(stack+0x14,input_object);W(stack+0x18,0u);W(stack+0x60,0xb000u);return c;
}
void Decision(){auto c=DecisionContext();NativeBlockDecision(c,guest.data());CHECK(c.top==0&&c.fcw==0x27f);CHECK(c.esp==stack||c.esp==stack+0x6c);}
void FreshResults(){grapples=commands=0;command_type=command_subtype=0;}
void Command(unsigned subtype){CHECK(!grapples&&commands==1&&command_type==0x24&&command_subtype==subtype);}
void Cases(unsigned config,bool armed){
    Setup(config,armed);Input(true,false);CHECK(!(R<uint32_t>(input_object+0xfc)&8)&&!(R<uint32_t>(input_object+0x100)&8));Decision();Command(0);
    FreshResults();W(body+0x130,0x2000u);Input(true,false);Decision();CHECK(!commands&&!grapples);
    Input(false,false);Decision();Command(1);
    Setup(config,armed);Input(false,true);Decision();CHECK(grapples==1&&!commands);
    Setup(config,armed);target=false;Input(false,true);Decision();CHECK(!grapples&&!commands);
    // A new E press remains a real action3 edge while RMB is held.
    Setup(config,armed);Input(true,false);Decision();Command(0);FreshResults();W(body+0x130,0x2000u);
    Input(true,true);CHECK(R<uint32_t>(input_object+0x100)&8);Decision();CHECK(grapples==1&&!commands);
    // E merely held cannot suppress a new block or retain it after RMB releases.
    Setup(config,armed);target=false;Input(false,true);Decision();FreshResults();Input(true,true);Decision();Command(0);
    FreshResults();W(body+0x130,0x2000u);Input(false,true);Decision();Command(1);
    Setup(config,armed);Input(true,true);Decision();CHECK(grapples==1&&!commands);
    Setup(config,armed);target=false;Input(true,true);Decision();CHECK(!grapples&&!commands);
    // Physical native action3 wins simultaneous input_object and retains block fallback.
    const uint32_t physical=1u<<presets[config][3];
    Setup(config,armed);Input(true,false,physical);Decision();CHECK(grapples==1&&!commands);
    Setup(config,armed);target=false;Input(true,true,physical);Decision();Command(0);
    FreshResults();W(body+0x130,0x2000u);Input(false,true,physical);Decision();CHECK(!commands&&!grapples);
    Input(false,true);Decision();Command(1);
    // No delayed block after tutorial masking or an unavailable native handler.
    Setup(config,armed);W(input_object+0x10c,8u);Input(true,false);Decision();CHECK(!commands&&!grapples);
    W(input_object+0x10c,0u);Input(true,false);Decision();CHECK(!commands&&!grapples);
    Input(false,false);Input(true,false);Decision();Command(0);
    Setup(config,armed);Input(true,false);Input(true,false);Decision();CHECK(!commands&&!grapples);
    Setup(config,armed);Input(true,false);native_hooks=false;Decision();CHECK(!commands&&!grapples);
}
void Guards(){
    for(unsigned kind=0;kind<6;++kind){
        Setup();Input(true,false);auto c=DecisionContext();
        if(kind==0)available=false;if(kind==1)++host.epoch;if(kind==2)c.esi+=0x100;
        if(kind==3)c.ebp+=0x100;if(kind==4)W(0x130ac,2u);if(kind==5){W(body+0xf8,0x14000u);W(0x1400c,8u);}
        const auto before=c;const auto memory=guest;CHECK(!MinorityPcBlockPress(c,guest.data()));CHECK(!MinorityPcGrabNoBlock(c,guest.data()));
        MinorityPcBlockHeld(c,guest.data());CHECK(!std::memcmp(&before,&c,sizeof(c))&&memory==guest);
    }
    Setup();Input(true,false);auto c=DecisionContext();const auto before=c;const auto memory=guest;
    CHECK(MinorityPcBlockPress(c,guest.data()));CHECK(!std::memcmp(&before,&c,sizeof(c))&&memory==guest);
    c.eax=0xabcdef00;const auto held_before=c;MinorityPcBlockHeld(c,guest.data());auto expected=held_before;expected.eax|=1;
    CHECK(!std::memcmp(&expected,&c,sizeof(c))&&memory==guest);
}
bool HasTrace(const char* text){for(const auto& row:diagnostic_rows)if(row.find(text)!=std::string::npos)return true;return false;}
void ShoulderAimBlock(){
    for(unsigned preset=0;preset<4;++preset){
        Setup(preset,true);shoulder=true;Input(true,false);Decision();CHECK(!commands&&!grapples);
        auto c=DecisionContext();c.eax=0x12340000;MinorityPcBlockHeld(c,guest.data());CHECK(c.eax==0x12340000);
        // Native physical shared-button fallback remains available while aiming.
        target=false;Input(true,false,1u<<presets[preset][3]);Decision();Command(0);
        // Gun state can change after the input publication; the native consumer rechecks.
        Setup(preset,false);shoulder=true;Input(true,false);W(controller+4,0x40001u);Decision();CHECK(!commands&&!grapples);
        // Holstering while RMB stays held gives the unarmed block its new edge.
        Setup(preset,true);shoulder=true;Input(true,false);Decision();W(controller+4,1u);Input(true,false);Decision();Command(0);
        FreshResults();W(body+0x130,0x2000u);W(controller+4,0x40001u);Input(true,false);Decision();Command(1);
        // Separate E grab remains active with an armed shoulder camera.
        Setup(preset,true);shoulder=true;Input(true,true);Decision();CHECK(grapples==1&&!commands);
    }
    std::puts("PASS armedshoulder RMB suppresses only PCblock; nativepad/E preserved; postinputarmedchange and heldRMB draw/holster transitions use original blockend/start");
}
void ReloadGrabProvenance(){
    for(unsigned preset:{1u,3u}){
        // X supplied native action3 before the contextual reload filter. A
        // simultaneous E must still own its explicit contextual grab request.
        Setup(preset,true);shoulder=true;Input(false,true,2u);
        CHECK(action_edges.native_press&&action_edges.native_block);
        MinorityPcReloadX(guest.data(),input_object);Decision();
        CHECK(grapples==1&&!commands&&contextual_queries==1&&action_edges.grab_consumed);
        CHECK(!action_edges.native_press&&!action_edges.native_block);
        // A block begun before drawing the gun must end when RMB releases,
        // even while the now-contextual X reload button remains down.
        Setup(preset,false);shoulder=true;Input(true,false);Decision();Command(0);
        FreshResults();W(body+0x130,0x2000u);W(controller+4,0x40001u);
        Input(false,false,2u);MinorityPcReloadX(guest.data(),input_object);Decision();Command(1);
        // Retained native provenance reproduces the old classification error.
        Setup(preset,true);shoulder=true;Input(false,true,2u);MinorityPcReloadX(guest.data(),input_object);
        action_edges.native_press=true;Decision();CHECK(grapples==1&&!contextual_queries&&!action_edges.grab_consumed);
    }
    std::puts("PASS contextual reload X plus E retains explicit grab ownership; RMB block releases while X held in presets2/4; stale-provenance negative control misses contextual selection");
}
void TraceCases(){
    grab_diagnostic={};diagnostic_rows.clear();Setup();Input(false,true);Decision();CHECK(grapples==1&&requested_target==0x4000);
    if(GrabTraceEnabled()){
        CHECK(HasTrace("stage=published")&&HasTrace("stage=merge_before_edges")&&HasTrace("stage=decision"));
        CHECK(HasTrace("handle=00004000 entity=0000E000 state=22"));
        CHECK(HasTrace("stage=obstruction_result")&&HasTrace("stage=request"));
    }else CHECK(diagnostic_rows.empty());
    diagnostic_rows.clear();Setup();obstructed=true;Input(false,true);Decision();CHECK(grapples==1&&!requested_target);
    if(GrabTraceEnabled())CHECK(HasTrace("stage=obstruction_result")&&HasTrace("value=00000000"));
    diagnostic_rows.clear();Setup();allocation=false;Input(false,true);Decision();CHECK(!grapples&&!commands);
    if(GrabTraceEnabled())CHECK(HasTrace("stage=allocation_failed"));
    // Diagnostics may read even when owner validation rejects, but cannot alter
    // native registers, flags, x87 state or any guest byte.
    Setup();Input(false,true);auto c=DecisionContext();c.eax=1;MinorityPcBlockPress(c,guest.data());
    c.esp=stack-44;c.ebx=hero;c.ebp=0x4000;c.eax=0xc000;c.cf=1;c.zf=1;c.of=1;c.top=3;c.fcw=0x37f;
    const auto before=c;const auto memory=guest;MinorityPcGrabQueryTrace(c,guest.data());MinorityPcGrabRequestTrace(c,guest.data());
    CHECK(!std::memcmp(&before,&c,sizeof(c))&&memory==guest);
    const auto rows=diagnostic_rows.size();c.esp-=4;MinorityPcGrabQueryTrace(c,guest.data());MinorityPcGrabRequestTrace(c,guest.data());CHECK(diagnostic_rows.size()==rows);
    grab_diagnostic.attempts=128;diagnostic_rows.clear();Setup();Input(false,true);Decision();CHECK(diagnostic_rows.empty());
    grab_diagnostic={};
}
int main(){for(unsigned preset=0;preset<4;++preset)for(bool armed:{false,true})Cases(preset,armed);Guards();TraceCases();ShoulderAimBlock();ReloadGrabProvenance();
    std::puts("PASS actual54040 branches, native24 block and original58310 type12 grab request; all4presets armed/unarmed E/RMB/physical overlap, masks, no queue; trace on/off stages, obstruction/allocation boundaries, cap128, CPU/x87/guest preservation; camera option independent");}
