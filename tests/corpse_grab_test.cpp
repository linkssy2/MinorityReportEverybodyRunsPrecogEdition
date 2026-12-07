#include "cpu/x86_ops.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
bool entry_boundary=false,omit_registration=false;
constexpr uint32_t entity=0x6000,body=0x8000,state=0xa000,physical=0xb000,component=0xc000;
constexpr uint32_t ragdoll=0x10000,bones=0x14000,controller=0x16000,manager=0x18000;
constexpr uint32_t registry=0x20000,actors=0x24000,actor=0x28000,stack=0x38000;
constexpr uint32_t entity_vtable=0x50000,controller_vtable=0x50100,collider=0x60000;
constexpr uint32_t entity_handle=0x2010,actor_handle=0x2008;
uint32_t next_allocation=0x40000;
unsigned allocations=0,freed_nodes=0,death_events=0,shutdowns=0,physical_callbacks=0,canceled_tasks=0;
std::vector<uint32_t> queued;
template<class T> void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T> T R(uint32_t a){CHECK(a+sizeof(T)<=guest.size());T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
#include "../analysis/corpse_grab_native_fixture.inc"

// Explicit engine boundaries: controlled heap, external task queue, animation
// slots and shutdown notifications. Unneeded resource/pose paths must not run.
X86_FUNC(sub_000B49A0){auto size=R<uint32_t>(ctx.esp+4);CHECK(size==0x14||size==0x1c||size==0x50);ctx.eax=next_allocation;next_allocation+=0x100;++allocations;ctx.esp+=12;}
X86_FUNC(sub_00011300){auto node=R<uint32_t>(ctx.esp+4);CHECK(R<uint32_t>(manager+4)!=node);++freed_nodes;ctx.esp+=4;}
X86_FUNC(sub_000BB630){auto task=R<uint32_t>(ctx.esp+4);CHECK(task);queued.push_back(task);ctx.esp+=8;}
X86_FUNC(sub_000291E0){CHECK(ctx.ecx==entity&&R<uint32_t>(ctx.esp+4)==0xb);ctx.esp+=8;}
X86_FUNC(sub_0002BE20){CHECK(ctx.ecx==entity);ctx.esp+=8;}
X86_FUNC(sub_00107460){CHECK(ctx.ecx==body&&R<uint32_t>(ctx.esp+4)==entity);ctx.esp+=12;}
X86_FUNC(sub_000F7C00){CHECK(ctx.ecx==controller+4&&R<uint32_t>(ctx.esp+4)==0x1a);++canceled_tasks;ctx.esp+=12;}
X86_FUNC(sub_0002A540){CHECK(ctx.ecx==entity);ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_000C6250){CHECK(R<uint32_t>(ctx.esp+4)==entity);++shutdowns;ctx.esp+=8;}
X86_FUNC(sub_001F3154){CHECK(R<uint32_t>(ctx.esp+4)==0x204bc0);ctx.esp+=4;}
X86_FUNC(sub_000BB5B0){CHECK(R<uint32_t>(ctx.esp+4)==entity);ctx.esp+=12;}
X86_FUNC(sub_000BC740){CHECK(R<uint32_t>(ctx.esp+4)==entity);ctx.esp+=4;}
X86_FUNC(sub_00062410){CHECK(ctx.ecx==actor);if(R<uint32_t>(ctx.esp+4)==0x302)++death_events;ctx.esp+=8;}
#define UNUSED(a) X86_FUNC(sub_##a){std::fprintf(stderr,"unexpected boundary " #a "\n");CHECK(false);}
UNUSED(0002A8E0) UNUSED(0004F450) UNUSED(000AE940) UNUSED(000B01F0) UNUSED(000B7A50)
UNUSED(000E2190) UNUSED(00106E50) UNUSED(001071B0) UNUSED(00112BD0) UNUSED(00109D40)

void x86_icall(X86Context& ctx,uint8_t* base,uint32_t target){
    switch(target){
    case 0x700001:CHECK(ctx.ecx==entity);++physical_callbacks;ctx.esp+=12;return;
    case 0x700002:CHECK(ctx.ecx==controller);ctx.eax=2;ctx.esp+=4;return;
    case 0x6d720:sub_0006D720(ctx,base);return;
    case 0x1206c0:sub_001206C0(ctx,base);return;
    case 0x11ff80:sub_0011FF80(ctx,base);return;
    default:std::fprintf(stderr,"unexpected native virtual %08x\n",target);CHECK(false);
    }
}
X86Context Context(uint32_t object){X86Context c{};c.esp=stack;c.ecx=object;c.fcw=0x27f;c.ebx=0x12345678;c.esi=0x23456789;c.edi=0x3456789a;c.ebp=0x456789ab;W(stack,0xfffffff0u);return c;}
void Returned(const X86Context& c,unsigned args){CHECK(c.esp==stack+4+args*4);CHECK(c.ebx==0x12345678&&c.esi==0x23456789&&c.edi==0x3456789a&&c.ebp==0x456789ab);CHECK(c.top==0&&c.fcw==0x27f&&R<uint32_t>(0x2df818)==0);}
bool NativeAiActive(){auto c=Context(controller);sub_000E57F0(c,guest.data());Returned(c,0);return (c.eax&255)!=0;}
unsigned CorpseCount(){unsigned count=0;uint32_t prior=manager+4;for(uint32_t n=R<uint32_t>(manager+4);n!=manager+8;n=R<uint32_t>(n)){CHECK(n&&count<4&&R<uint32_t>(n+4)==prior);CHECK(R<uint32_t>(n+8)==entity_handle);prior=n;++count;}CHECK(R<uint32_t>(manager+12)==prior);return count;}
void Register(){auto c=Context(manager);W(stack+4,entity_handle);W(stack+8,1.f);sub_00011910(c,guest.data());Returned(c,2);}
void Setup(bool dead,bool with_ragdoll){
    std::fill(guest.begin(),guest.end(),0);LoadNativeConstants();queued.clear();entry_boundary=false;
    next_allocation=0x40000;allocations=freed_nodes=death_events=shutdowns=physical_callbacks=canceled_tasks=0;
    W(0x2df818,0u);W(0x2db9f8,registry);W(0x2dc80c,actors);W(0x2dae7c,manager);W(0x2dbc08,0x2a000u);
    W(0x2e1340,0u);W(controller+0x14,controller+0x18);W(controller+0x1c,controller+0x14);
    W(0x2ae1bc,uint8_t(0));W(controller+8,0x400u);
    W(0x2e0e4c,0u);W(0x2e0e50,0u);W(manager+4,manager+8);W(manager+12,manager+4);
    W(registry+0xa0+2*8,entity);W(registry+0xa4+2*8,1u);
    W(actors+0x40+1*8,actor);W(actors+0x44+1*8,1u);
    W(entity,entity_vtable);W(entity_vtable+0x68,0x700001u);W(entity+0x68,physical);W(physical+8,1u);
    W(entity+0xb8,component);W(component+0x534,with_ragdoll?ragdoll:0u);W(ragdoll+0x28,bones);W(ragdoll+0x30,2u);
    W(ragdoll+0x3350,2u);W(bones+0xf0,uint8_t(1));W(bones+0x154+0xf0,uint8_t(1));
    W(entity+0xd4,collider);W(entity+0x130,body);W(entity+0x134,entity_handle);W(entity+0x138,actor_handle);W(entity+0x13c,controller);
    W(entity+0x154,dead?-10.f:75.f);W(controller,controller_vtable);W(controller_vtable+8,0x700002u);W(controller+0x98,0x17000u);
    W(body+0xc,0x80000u);W(body+0x30,0x13u);W(body+0x130,0x40000u);W(state,0x28d018u);W(state+4,0x13u);
    W(actor,0x2880b8u);W(actor+0x14,1u);W(actor+0x18,0x11u);W(actor+0x38,entity_handle);
    CHECK(NativeAiActive());
    if(dead){auto c=Context(entity);sub_0002D900(c,guest.data());Returned(c,0);CHECK(death_events==1&&(R<uint32_t>(actor+0x3c)&1));Register();CHECK(CorpseCount()==1&&!NativeAiActive());}
}
void Enter(){auto c=Context(state);W(stack+4,entity);W(stack+8,body);x86_icall(c,guest.data(),R<uint32_t>(R<uint32_t>(state)+4));CHECK(entry_boundary);CHECK(R<uint32_t>(entity+0xd4)==0&&R<uint32_t>(state+8)==collider);CHECK(CorpseCount()==0&&!(R<uint32_t>(entity+0x144)&0x04000000));CHECK(R<uint32_t>(0x2df818)==0);}
void Exit(){auto c=Context(state);W(stack+4,entity);W(stack+8,body);x86_icall(c,guest.data(),R<uint32_t>(R<uint32_t>(state)+8));Returned(c,2);CHECK(R<uint32_t>(entity+0xd4)==collider);CHECK(!(R<uint32_t>(body+0x130)&0x40000));CHECK(!(R<uint32_t>(controller+0x10)&0x04000000));}
uint32_t DeathTask(){uint32_t result=0;for(auto q:queued)if(R<uint16_t>(q+0x10)==0x1b){CHECK(!result);result=q;}return result;}
void UpdateDeath(uint32_t task){auto c=Context(task);W(stack+4,entity);W(stack+8,1.f/60);W(stack+12,2.f);sub_000BBF10(c,guest.data());Returned(c,3);W(task+0x12,uint8_t(R<uint8_t>(task+0x12)&~1u));}
void DeadLifecycle(bool with_ragdoll){
    Setup(true,with_ragdoll);const float health=R<float>(entity+0x154);const unsigned first_shutdowns=shutdowns;
    const auto dead_controller=R<std::array<uint32_t,4>>(controller+4);
    Enter();CHECK(freed_nodes==1&&!NativeAiActive());CHECK(R<float>(entity+0x154)==health&&(R<uint32_t>(actor+0x3c)&1));
    // Paired pose/throw simulation is deliberately outside this fixture. Native
    // cleanup receives the corresponding held flags and original saved collider.
    W(controller+0x10,R<uint32_t>(controller+0x10)|0x04000000u);Exit();
    CHECK(R<float>(entity+0x154)==health&&death_events==1);CHECK(CorpseCount()==0);
    if(with_ragdoll){CHECK(!(R<uint32_t>(ragdoll+0x3350)&2));CHECK(!R<uint8_t>(bones+0xf0)&&!R<uint8_t>(bones+0x154+0xf0));}
    else CHECK((R<uint32_t>(physical+8)&0x4005)==0x4005&&physical_callbacks==2);
    auto task=DeathTask();CHECK(task&&R<uint32_t>(task+0xc)==entity_handle);
    W(body+0x30,8u);UpdateDeath(task);CHECK(R<uint32_t>(task+0x18)==1&&CorpseCount()==0&&death_events==1);
    W(body+0x130,R<uint32_t>(body+0x130)|0x20u);UpdateDeath(task);
    CHECK(CorpseCount()==1);CHECK(R<uint32_t>(entity+0x144)&0x04000000);CHECK(!(R<uint32_t>(entity+0x144)&0x40000000));
    CHECK((!NativeAiActive()&&R<std::array<uint32_t,4>>(controller+4)==dead_controller));CHECK(shutdowns==first_shutdowns+1&&R<uint8_t>(task+0x12)&4);
    CHECK(R<float>(entity+0x154)==health&&health<=0&&death_events==1&&(R<uint32_t>(actor+0x3c)&1));
    unsigned allocated=allocations;Register();CHECK(CorpseCount()==1&&allocations==allocated&&death_events==1);
    // Finished native task remains inert on a repeated scheduler visit.
    UpdateDeath(task);CHECK(CorpseCount()==1&&death_events==1&&allocations==allocated);
}
int main(int argc,char**argv){
    omit_registration=argc>1&&std::strcmp(argv[1],"--omit-registration")==0;
    DeadLifecycle(true);DeadLifecycle(false);
    Setup(false,true);Enter();Exit();CHECK(!DeathTask()&&CorpseCount()==0&&R<float>(entity+0x154)==75.f&&death_events==0&&NativeAiActive());
    puts("PASS native corpse entry-prefix/list removal, full exit/collider/ragdoll restoration, death-task wait/settle/re-registration, dead health, once-only death, one-node dedup and AI shutdown; alive downed target stays alive");
}
