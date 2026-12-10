#include "../common/pc_controls.h"
#include "shoulder_lock.h"
#include "weapon_magazine.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"

#include <cstring>
#include <cstdlib>

namespace {
template<class T> bool CrouchRead(uint8_t* base, uint32_t address, T& value) {
    if (!base || !address || address > UINT32_MAX - (sizeof(T) - 1)) return false;
    const uint32_t end = address + sizeof(T) - 1;
    for (uint32_t page = address & ~(mem::kPage - 1);;) {
        if (!mem::IsCommitted(page)) return false;
        if (page == (end & ~(mem::kPage - 1))) break;
        page += mem::kPage;
    }
    std::memcpy(&value, base + address, sizeof(value));
    return true;
}
template<class T> bool CrouchField(uint8_t* base, uint32_t object, uint32_t offset, T& value) {
    return object && object <= UINT32_MAX - offset && CrouchRead(base, object + offset, value);
}
struct ActionEdges {
    uint8_t* base = nullptr;
    uint32_t input = 0, stack = 0;
    uint64_t epoch = 0;
    uint32_t held = 0, previous = 0;
    bool block = false, block_pressed = false, block_used = false;
    bool native_block = false, native_press = false, block_ready = false;
    bool grab_consumed = false;
    uint32_t decision_stack = 0;
    uint32_t grab_target = 0, grab_hero = 0, grab_controller = 0;
    bool grab_query_used = false;
    uint32_t pulses = 0;
    bool cycle_used = false;
    uint32_t wheel_hero=0,wheel_weapon=0;
    bool wheel_choice=false;
};
thread_local ActionEdges action_edges;
struct ReloadInput { uint8_t* base=nullptr;uint32_t input=0;bool pressed=false,raw_pressed=false,held=false; };
thread_local ReloadInput reload_input;
struct PcPulses {
    uint8_t* base=nullptr;uint32_t input=0;uint64_t epoch=0,serial=0;bool reload=false;
    uint64_t reload_serial=0,next_serial=0,previous_serial=0,wheel_serial=0;
};
thread_local PcPulses pc_pulses;
thread_local unsigned reload_diagnostic_attempts = 0;
struct WeaponChoice {
    uint8_t* base=nullptr;
    uint32_t input=0,hero=0,handle=0;
    uint64_t epoch=0;
    bool active=false,drawn=false,key=false,published=false,from_wheel=false;
};
thread_local WeaponChoice weapon_choice;
struct CycleStart { uint8_t* base=nullptr;uint32_t stack=0,controller=0,inventory=0;bool next=false; uint32_t selected=UINT32_MAX; };
thread_local CycleStart cycle_start;
bool PcHero(uint8_t* base,uint32_t& hero,uint32_t& handle,uint32_t& controller){
    uint32_t world=0,registry=0,actual=0,generation=0;
    return CrouchRead(base,0x2dafe8,world)&&CrouchField(base,world,0x110,hero)&&
        CrouchField(base,hero,0x134,handle)&&handle&&CrouchRead(base,0x2db9f8,registry)&&
        CrouchField(base,registry,0xa0+((handle>>3)&0x3ff)*8,actual)&&actual==hero&&
        CrouchField(base,registry,0xa4+((handle>>3)&0x3ff)*8,generation)&&generation==(handle>>13)&&
        CrouchField(base,hero,0x13c,controller)&&controller;
}
void WheelInventoryFrame(uint8_t* base) {
    if (!pc::WeaponWheelRequested()) return;
    pc::WheelInventory out{};
    uint32_t hero=0,handle=0,controller=0,flow=0,outer=0,child=0,inner=0,node=0,inventory=0,registry=0;
    uint32_t body=0,state=0;
    const auto fail=[] { pc::PublishWeaponWheel({}); };
    if(!PcHero(base,hero,handle,controller)||!CrouchRead(base,0x2df858,flow)||!CrouchRead(base,flow,outer)||outer!=3||
       !CrouchField(base,flow,0x10,child)||!CrouchField(base,child,0xc,inner)||inner!=3||
       !CrouchField(base,hero,0x130,body)||!CrouchField(base,body,0x30,state)||state==0x12||state==0x13||
       !CrouchRead(base,0x2dafe8,out.world)||!CrouchRead(base,0x2db9f8,registry)||!CrouchField(base,controller,0x14,node)){fail();return;}
    out.hero=handle;out.count=1;
    for(unsigned i=0;node&&node!=controller+0x18&&i<128;++i) {
        uint32_t type=0,next=0;if(!CrouchRead(base,node,next)||!CrouchField(base,node,8,type)){fail();return;}
        if(type==0x2f){if(node<4){fail();return;}inventory=node-4;break;}node=next;
    }
    if(!inventory && node && node!=controller+0x18){fail();return;}
    if(inventory) {
        uint32_t count=0,entries=0;
        if(!CrouchField(base,inventory,0x14,count)||count>32||!CrouchField(base,inventory,0x10,entries)){fail();return;}
        for(uint32_t i=0;i<count;++i) {
            uint32_t status=0,h=0,e=0,g=0,back=0,props=0,tag=0,component=0,holder=0;int ammo=0;
            if(!CrouchField(base,entries,i*12,status)){fail();return;}if(status)continue;
            if(!CrouchField(base,entries,i*12+4,h)||!h||!CrouchField(base,registry,0xa0+((h>>3)&0x3ff)*8,e)||!e||
               !CrouchField(base,registry,0xa4+((h>>3)&0x3ff)*8,g)||g!=(h>>13)||!CrouchField(base,e,0x134,back)||back!=h||
               !CrouchField(base,e,0x140,props)||!CrouchField(base,props,8,tag)){fail();return;}
            if(CrouchField(base,e,0x13c,component)&&CrouchField(base,component,0x18,holder)&&holder==handle)CrouchField(base,component,0x1c,ammo);
            out.items[out.count++]={h,tag,std::max(0,ammo)};
        }
    }
    pc::PublishWeaponWheel(out);
}
bool PcGunAiming(uint8_t* base,uint32_t controller){
    uint32_t flags=0;return pc::ShoulderCameraEnabled()&&CrouchField(base,controller,4,flags)&&(flags&0x40000);
}
bool ShoulderWeapon(X86Context& ctx,uint8_t* base,uint32_t input,bool snapshot,
                    uint32_t outer,uint32_t inner,uint32_t disabled,uint32_t& current){
    uint32_t hero=0,handle=0,controller=0,button=0,pressed=0,held=0;
    if((!pc::ShoulderCameraEnabled()&&!(weapon_choice.active&&weapon_choice.from_wheel))||outer!=3||inner!=3||!PcHero(base,hero,handle,controller)||
       !CrouchField(base,input,0x28,button)||button>=32||!CrouchRead(base,input,pressed)||!CrouchField(base,input,8,held)){
        weapon_choice={};return false;
    }
    auto& choice=weapon_choice;
    if(choice.base!=base||choice.input!=input||choice.hero!=hero||choice.handle!=handle){
        choice={base,input,hero,handle};
        choice.key=snapshot&&(action_edges.previous&64)!=0;
    }
    bool key_press=false;
    if(snapshot){
        const bool key=(action_edges.held&64)!=0;
        key_press=key&&!choice.key&&(!choice.epoch||choice.epoch==action_edges.epoch);
        choice.key=key;choice.epoch=action_edges.epoch;
    }
    // Native4FF60 can cancel draw for unavailable equipment. Do not requeue it.
    if(choice.active&&choice.drawn&&choice.published&&!(ctx.ebp&64))choice.active=choice.drawn=false;
    if(disabled&64){choice.active=choice.drawn=choice.published=false;return true;}
    // A physical weapon action keeps its own hold/toggle setting and takes over.
    if((pressed|held)&(1u<<button))choice.active=false;
    else if(key_press){choice.drawn=!(choice.active?choice.drawn:bool(ctx.ebp&64));choice.active=true;}
    if(choice.active)current=(current&~64u)|(choice.drawn?64u:0u);
    choice.published=choice.active&&choice.drawn;
    return true;
}
struct GrabDiagnostic {
    uint8_t* base = nullptr;
    uint32_t input = 0, hero = 0, controller = 0, stack = 0;
    uint64_t update = 0, attempt_update = 0;
    unsigned attempts = 0;
};
thread_local GrabDiagnostic grab_diagnostic;
bool GrabTraceEnabled() {
    static const bool enabled = [] { const char* s = diag::Environment("MR_CAMERA_TRACE"); return s && !std::strcmp(s, "1"); }();
    return enabled;
}
bool GrabTraceCurrent(uint8_t* base) {
    return GrabTraceEnabled() && grab_diagnostic.base == base && grab_diagnostic.attempts &&
        grab_diagnostic.attempts <= 128 && grab_diagnostic.attempt_update == grab_diagnostic.update;
}
void GrabTrace(const char* stage, uint8_t* base, uint32_t value = 0) {
    if (!GrabTraceCurrent(base)) return;
    uint32_t held = 0, pressed = 0, disabled = 0, body = 0, body_state = UINT32_MAX;
    CrouchField(base, grab_diagnostic.input, 0xfc, held);
    CrouchField(base, grab_diagnostic.input, 0x100, pressed);
    CrouchField(base, grab_diagnostic.input, 0x10c, disabled);
    CrouchField(base, grab_diagnostic.hero, 0x130, body); CrouchField(base, body, 0x30, body_state);
    LOGR("INPUT event=pc_grab stage=%s attempt=%u update=%llu epoch=%llu hero=%08X hero_state=%u held=%08X pressed=%08X disabled=%08X value=%08X",
        stage, grab_diagnostic.attempts, static_cast<unsigned long long>(grab_diagnostic.update),
        static_cast<unsigned long long>(action_edges.epoch), grab_diagnostic.hero, body_state, held, pressed, disabled, value);
}
void GrabTargetTrace(uint8_t* base, uint32_t controller) {
    if (!GrabTraceCurrent(base)) return;
    uint32_t flags = 0, node = 0, target = 0, entity = 0, registry = 0, generation = 0;
    if (CrouchField(base, controller, 4, flags) && (flags & 1) && CrouchField(base, controller, 0x14, node)) {
        for (unsigned i = 0; node && node != controller + 0x18 && i < 128; ++i) {
            uint32_t type = UINT32_MAX, next = 0;
            if (!CrouchRead(base, node, next) || !next || !CrouchField(base, node, 8, type)) break;
            if (!type) { CrouchField(base, node, 0xc, target); break; }
            node = next;
        }
    }
    if (target && CrouchRead(base, 0x2db9f8, registry)) {
        const uint32_t slot = ((target >> 3) & 0x3ff) * 8;
        if (!CrouchField(base, registry, 0xa0 + slot, entity) ||
            !CrouchField(base, registry, 0xa4 + slot, generation) || generation != (target >> 13)) entity = 0;
    }
    uint32_t body = 0, state = UINT32_MAX, state_object = 0, target_controller = 0, target_flags = 0;
    float health = 0;
    CrouchField(base, entity, 0x130, body); CrouchField(base, body, 0x30, state);
    CrouchField(base, body, 0x80, state_object); CrouchField(base, entity, 0x154, health);
    CrouchField(base, entity, 0x13c, target_controller); CrouchField(base, target_controller, 4, target_flags);
    LOGR("INPUT event=pc_grab_target attempt=%u update=%llu controller_flags=%08X handle=%08X entity=%08X state=%u state_object=%08X health=%.4f target_controller_flags=%08X",
        grab_diagnostic.attempts, static_cast<unsigned long long>(grab_diagnostic.update), flags, target, entity, state, state_object, health, target_flags);
}
}

bool MinorityPcReloadX(uint8_t* base,uint32_t input){
    // Called only for the proven equipped shoulder gun, after this input update.
    // X is logical4 in presets1/3 and logical3 in2/4. E remains independent.
    uint32_t actual=0,held=0,pressed=0,released=0,disabled=0;
    if(!CrouchRead(base,0x2dc084,actual)||actual!=input||!CrouchField(base,input,0xfc,held)||
       !CrouchField(base,input,0x100,pressed)||!CrouchField(base,input,0x104,released)||!CrouchField(base,input,0x10c,disabled))return false;
    for(unsigned action:{3u,4u}){
        uint32_t button=0;const uint32_t bit=1u<<action;
        if(!CrouchField(base,input,0x10+4*action,button)||button!=1)continue;
        held&=~bit;pressed&=~bit;released&=~bit;
        if(action==3&&action_edges.base==base&&action_edges.input==input){action_edges.native_block=false;action_edges.native_press=false;}
        if(action==3&&!(disabled&bit)&&action_edges.base==base&&action_edges.input==input){
            const bool down=(action_edges.held&bit)!=0,was=(action_edges.previous&bit)!=0;
            if(down)held|=bit;if(down&&!was)pressed|=bit;if(!down&&was)released|=bit;
        }
    }
    std::memcpy(base+input+0xfc,&held,4);std::memcpy(base+input+0x100,&pressed,4);std::memcpy(base+input+0x104,&released,4);
    pc::GameplayActions latest{};
    const bool pc_edge=pc_pulses.base==base&&pc_pulses.input==input&&pc_pulses.reload&&
        pc::GameplayActionSnapshot(latest)&&latest.epoch==pc_pulses.epoch;
    if(pc_pulses.base==base&&pc_pulses.input==input)pc_pulses.reload=false;
    const bool edge=pc_edge||(reload_input.base==base&&reload_input.input==input&&reload_input.pressed);
    if(reload_input.base==base&&reload_input.input==input)reload_input.pressed=false;
    return edge;
}

void MinorityPcActions(X86Context& ctx, uint8_t* base) {
    // 50060 unrolls four actions. These seams admit only jump0, crouch1,
    // grab3, kick4, fast attack5, arm6 and weapon cycling7/8 before native edges.
    const uint32_t bit = ctx.edx;
    const bool first = ctx.edi == 2 && (bit == 1 || bit == 2 || bit == 8);
    const bool second = ctx.edi == 6 && (bit == 16 || bit == 32 || bit == 64 || bit == 128);
    const bool third = ctx.edi == 10 && bit == 256;
    uint32_t input = 0;
    const uint32_t offset = third ? 0x34 : (second ? 0x24 : 0x14);
    if ((!first && !second && !third) || ctx.eax > UINT32_MAX - offset ||
        ctx.ebx != ctx.eax + offset || !CrouchRead(base, 0x2dc084, input) || input != ctx.eax) return;
    // Sample all bindings once, so a host publication cannot split one
    // native input update. Toggle press history remains independent per bit.
    if (bit == 1) {
        WheelInventoryFrame(base);
        // Raw X already contains the native rising edge. Consume it once per
        // collector update, independently of weapon switches or PC availability.
        uint32_t raw=0,raw_held=0;
        if(CrouchRead(base,input,raw)&&CrouchField(base,input,8,raw_held)){
            const bool p=(raw&2)!=0,h=(raw_held&2)!=0;
            if(reload_input.base!=base||reload_input.input!=input)reload_input={base,input};
            if(p!=reload_input.raw_pressed||h!=reload_input.held)
                reload_input.pressed=p&&!reload_input.raw_pressed;
            reload_input.raw_pressed=p;reload_input.held=h;
        }else reload_input={};
        if (GrabTraceEnabled()) ++grab_diagnostic.update;
        pc::GameplayActions snapshot{};
        if (!pc::GameplayActionSnapshot(snapshot)) { action_edges = {}; pc_pulses.reload = false; return; }
        const bool fresh = pc_pulses.base != base || pc_pulses.input != input ||
            pc_pulses.epoch != snapshot.epoch || pc_pulses.serial != snapshot.serial;
        const bool same_epoch=pc_pulses.base==base&&pc_pulses.input==input&&pc_pulses.epoch==snapshot.epoch;
        const bool replaced_input=pc_pulses.base&&(pc_pulses.base!=base||pc_pulses.input!=input);
        auto edge=[&](uint64_t serial,uint64_t previous){return !replaced_input&&serial&&serial!=(same_epoch?previous:0);};
        const bool wheel_edge=fresh&&edge(snapshot.wheel_serial,pc_pulses.wheel_serial)&&snapshot.wheel_hero;
        const uint32_t pulses=(wheel_edge?256u:0u)|(edge(snapshot.previous_weapon_serial,pc_pulses.previous_serial)?128u:0u)|
                              (edge(snapshot.next_weapon_serial,pc_pulses.next_serial)?256u:0u);
        const bool reload_edge=fresh&&edge(snapshot.reload_serial,pc_pulses.reload_serial);
        if(fresh)pc_pulses={base,input,snapshot.epoch,snapshot.serial,
            edge(snapshot.reload_serial,pc_pulses.reload_serial),snapshot.reload_serial,snapshot.next_weapon_serial,snapshot.previous_weapon_serial,snapshot.wheel_serial};
        if(diag::Enabled&&reload_edge&&reload_diagnostic_attempts<64){
            uint32_t flow=0,outer=0,child=0,inner=0,disabled=0;
            const bool valid=CrouchRead(base,0x2df858,flow)&&CrouchRead(base,flow,outer)&&
                (outer!=3||(CrouchField(base,flow,0x10,child)&&CrouchField(base,child,0xc,inner)))&&
                CrouchField(base,input,0x10c,disabled);
            LOGR("INPUT event=pc_reload stage=collector attempt=%u epoch=%llu publication=%llu reload_serial=%llu input=%08X flow=%u/%u flow_valid=%u disabled=%08X",
                ++reload_diagnostic_attempts,static_cast<unsigned long long>(snapshot.epoch),
                static_cast<unsigned long long>(snapshot.serial),static_cast<unsigned long long>(snapshot.reload_serial),
                input,outer,inner,unsigned(valid),disabled);
        }
        const uint32_t previous = action_edges.base == base && action_edges.input == input &&
            action_edges.epoch == snapshot.epoch ? action_edges.held : 0;
        const bool previous_block = action_edges.base == base && action_edges.input == input &&
            action_edges.epoch == snapshot.epoch && action_edges.block;
        const uint32_t held = (snapshot.jump ? 1u : 0u) | (snapshot.crouch ? 2u : 0u) |
            (snapshot.grab ? 8u : 0u) | (snapshot.kick ? 16u : 0u) | (snapshot.attack ? 32u : 0u) |
            (snapshot.weapon ? 64u : 0u) | pulses;
        action_edges = {base, input, ctx.esp, snapshot.epoch, held, previous};
        action_edges.pulses=pulses;
        action_edges.wheel_choice=wheel_edge;action_edges.wheel_hero=snapshot.wheel_hero;action_edges.wheel_weapon=snapshot.wheel_weapon;
        uint32_t hero=0,handle=0,controller=0;
        action_edges.block = snapshot.block&&!(PcHero(base,hero,handle,controller)&&PcGunAiming(base,controller));
        action_edges.block_pressed = action_edges.block && !previous_block;
        if (GrabTraceEnabled() && snapshot.grab && !(previous & 8) && grab_diagnostic.attempts < 129) {
            ++grab_diagnostic.attempts;
            grab_diagnostic.base = base; grab_diagnostic.input = input;
            grab_diagnostic.attempt_update = grab_diagnostic.update; grab_diagnostic.stack = 0;
            uint32_t world = 0;
            grab_diagnostic.hero = grab_diagnostic.controller = 0;
            CrouchRead(base, 0x2dafe8, world); CrouchField(base, world, 0x110, grab_diagnostic.hero);
            CrouchField(base, grab_diagnostic.hero, 0x13c, grab_diagnostic.controller);
            GrabTrace("published", base);
        }
    } else if (bit!=64&&(action_edges.base != base || action_edges.input != input || action_edges.stack != ctx.esp)) return;
    const bool snapshot=action_edges.base==base&&action_edges.input==input&&action_edges.stack==ctx.esp;
    uint32_t flow = 0, outer = 0, child = 0, inner = 0, disabled = 0, toggles = 0, current = 0;
    if (!CrouchRead(base, 0x2df858, flow) || !CrouchRead(base, flow, outer) ||
        (outer == 3 && (!CrouchField(base, flow, 0x10, child) || !CrouchField(base, child, 0xc, inner))) ||
        !CrouchField(base, input, 0x10c, disabled) || !CrouchField(base, input, 0x108, toggles) ||
        !CrouchField(base, input, 0xfc, current)) {
        action_edges = {};
        pc_pulses.reload = false;
        return;
    }
    if(bit==64&&ShoulderWeapon(ctx,base,input,snapshot,outer,inner,disabled,current)){
        std::memcpy(base+input+0xfc,&current,4);return;
    }
    if(!snapshot)return;
    // New PC actions are gameplay-only. Strong attack is also a native gun-fire
    // input, so the dedicated kick cannot enter it while holding a gun or actor.
    if(bit==16||bit==128||bit==256){
        uint32_t hero=0,handle=0,controller=0,flags=0;
        if(outer!=3||inner!=3)return;
        if(bit==16&&(!PcHero(base,hero,handle,controller)||!CrouchField(base,controller,4,flags)||(flags&0x40000)))return;
    }
    if(outer!=3||inner!=3)pc_pulses.reload=false;
    // Consume a blocked press now; tutorial/script masks must not queue a toggle for later.
    if (bit == 8) {
        action_edges.block_ready = true;
        action_edges.native_block = (current & 8) != 0;
        uint32_t button = 0, pressed = 0;
        if (!CrouchField(base, input, 0x1c, button) || button >= 16 || !CrouchRead(base, input, pressed)) {
            action_edges = {};
            return;
        }
        action_edges.native_press = (pressed & (1u << button)) != 0;
    }
    if (outer == 3 && inner == 3 && (disabled & bit)) {
        if (bit == 8) {
            action_edges.block_ready = false;
            action_edges.block_pressed = action_edges.native_block = action_edges.native_press = false;
            GrabTrace("masked", base, disabled);
        }
        return;
    }
    if (toggles & bit) {
        // Native controller and PC presses in the same update represent one toggle.
        if (((action_edges.pulses & bit) || ((action_edges.held & bit) && !(action_edges.previous & bit))) && !((current ^ ctx.ebp) & bit)) current ^= bit;
    } else if (action_edges.held & bit) current |= bit;
    if((action_edges.pulses&bit)&&!(toggles&bit)){
        // Two wheel events on adjacent publications are two presses even when
        // the prior publication's held bit has not had an intervening release.
        uint32_t pressed=0;
        if(CrouchField(base,input,0x100,pressed)){pressed|=bit;std::memcpy(base+input+0x100,&pressed,4);}
    }
    // Native instructions immediately following this hook derive pressed/released edges.
    std::memcpy(base + input + 0xfc, &current, sizeof(current));
    if (bit == 8) GrabTrace("merge_before_edges", base, ctx.ebp);
}

// Original57A70 has found this controller's inventory and checked its busy flag.
// PC cycling adds an unarmed slot without creating a fake inventory entity.
void MinorityPcWeaponCycle(X86Context& ctx,uint8_t* base){
    cycle_start={};
    uint32_t input=0,hero=0,handle=0,controller=0,flow=0,outer=0,child=0,inner=0;
    uint32_t disabled=0,raw=0,physical=0,count=0,entries=0,index=0,flags=0,actor=0,automatic=0,registry=0,held=0,body=0,state=0;
    pc::GameplayActions current{};
    if((!pc::ShoulderCameraEnabled()&&!action_edges.wheel_choice)||action_edges.base!=base||action_edges.cycle_used||!action_edges.pulses||
       !pc::GameplayActionSnapshot(current)||current.epoch!=action_edges.epoch||
       !CrouchRead(base,0x2dc084,input)||input!=action_edges.input||input!=ctx.esi||
       !PcHero(base,hero,handle,controller)||controller!=ctx.edi||
       !CrouchRead(base,0x2df858,flow)||!CrouchRead(base,flow,outer)||outer!=3||
       !CrouchField(base,flow,0x10,child)||!CrouchField(base,child,0xc,inner)||inner!=3||
       !CrouchField(base,ctx.esp,0x20,actor)||actor!=hero||
       !CrouchField(base,ctx.esp,0x28,automatic)||automatic||
       !CrouchField(base,input,0x10c,disabled)||!CrouchRead(base,input,raw)||!CrouchField(base,input,8,physical)||
       !CrouchField(base,ctx.ebp,0x14,count)||!count||count>32||count!=ctx.ebx||
       !CrouchField(base,ctx.ebp,0x10,entries)||!CrouchField(base,ctx.ebp,0x18,index)||index>=count||
       !CrouchField(base,controller,4,flags)||!CrouchRead(base,0x2db9f8,registry)||
       !CrouchField(base,input,0xfc,held)||!CrouchField(base,hero,0x130,body)||!CrouchField(base,body,0x30,state)||state==0x12||state==0x13)return;
    action_edges.cycle_used=true;
    const uint32_t pulses=action_edges.pulses&~disabled;
    if(!pulses||(disabled&64)||!ctx.eax)return;
    for(unsigned action:{6u,7u,8u}){
        uint32_t button=0;if(!CrouchField(base,input,0x10+action*4,button)||button>=32)return;
        if((raw|physical)&(1u<<button))return; // Physical controls retain their own setting.
    }
    uint32_t first=UINT32_MAX,last=UINT32_MAX,status=0,selected=UINT32_MAX;
    if(action_edges.wheel_choice && action_edges.wheel_hero!=handle)return;
    for(uint32_t i=0;i<count;++i){
        if(!CrouchField(base,entries,i*12,status))return;
        if(!status){
            uint32_t h=0,e=0,g=0,back=0;
            if(!CrouchField(base,entries,i*12+4,h)||!h||
               !CrouchField(base,registry,0xa0+((h>>3)&0x3ff)*8,e)||!e||
               !CrouchField(base,registry,0xa4+((h>>3)&0x3ff)*8,g)||g!=(h>>13)||
               !CrouchField(base,e,0x134,back)||back!=h)return;
            if(first==UINT32_MAX)first=i;last=i;
            if(action_edges.wheel_choice && h==action_edges.wheel_weapon)selected=i;
        }
    }
    if(first==UINT32_MAX)return;
    const bool next=(pulses&256)!=0;
    auto& choice=weapon_choice;
    const bool own_choice=choice.base==base&&choice.input==input&&choice.hero==hero&&choice.handle==handle&&choice.active;
    const bool drawn=own_choice?choice.drawn:(flags&0x40000)!=0;
    if(action_edges.wheel_choice && action_edges.wheel_weapon && selected==UINT32_MAX)return;
    const bool holster=action_edges.wheel_choice ? !action_edges.wheel_weapon : drawn&&index==(next?last:first);
    choice={base,input,hero,handle,action_edges.epoch,true,!holster,(action_edges.held&64)!=0,!holster};
    choice.from_wheel=action_edges.wheel_choice;
    held=holster?(held&~64u):(held|64u);std::memcpy(base+input+0xfc,&held,4);
    if(holster){
        uint32_t pressed=0;if(CrouchField(base,input,0x100,pressed)){pressed&=~pulses;std::memcpy(base+input+0x100,&pressed,4);}
        ctx.eax=0; // Existing <=1 branch leaves inventory and attachment untouched.
    }else if(!drawn || action_edges.wheel_choice){
        cycle_start={base,ctx.esp,controller,ctx.ebp,next,selected};
        ctx.eax=std::max(ctx.eax,2u); // One real weapon can cycle against the unarmed slot.
    }
}

// Feed the original modulo/empty-slot scan. It still updates and attaches the
// chosen real weapon through57BA5,56B50 and the original arm/holster request.
void MinorityPcWeaponCycleStart(X86Context& ctx,uint8_t* base){
    if(cycle_start.base==base&&cycle_start.stack==ctx.esp&&cycle_start.controller==ctx.edi&&cycle_start.inventory==ctx.ebp)
        ctx.eax=cycle_start.selected!=UINT32_MAX ? cycle_start.selected-1 : cycle_start.next?UINT32_MAX:0;
    cycle_start={};
}

namespace {
bool BlockOwner(X86Context& ctx, uint8_t* base) {
    pc::GameplayActions current{};
    uint32_t input = 0, world = 0, hero = 0, controller = 0, handle = 0, manager = 0, actual = 0, generation = 0;
    uint32_t flow = 0, child = 0, outer = 0, inner = 0, body = 0, row = 0, flags = 0, disabled = 0;
    return action_edges.base == base && action_edges.block_ready &&
        CrouchRead(base, 0x2dc084, input) && input == action_edges.input &&
        pc::GameplayActionSnapshot(current) && current.epoch == action_edges.epoch &&
        CrouchRead(base, 0x2df858, flow) && CrouchRead(base, flow, outer) && outer == 3 &&
        CrouchField(base, flow, 0x10, child) && CrouchField(base, child, 0xc, inner) && inner == 3 &&
        CrouchField(base, input, 0x10c, disabled) && !(disabled & 8) &&
        CrouchRead(base, 0x2dafe8, world) && CrouchField(base, world, 0x110, hero) && hero == ctx.esi &&
        CrouchField(base, hero, 0x13c, controller) && controller == ctx.ebp &&
        CrouchField(base, hero, 0x134, handle) && handle && CrouchRead(base, 0x2db9f8, manager) &&
        CrouchField(base, manager, 0xa0 + ((handle >> 3) & 0x3ff) * 8, actual) && actual == hero &&
        CrouchField(base, manager, 0xa4 + ((handle >> 3) & 0x3ff) * 8, generation) && generation == (handle >> 13) &&
        CrouchField(base, hero, 0x130, body) && CrouchField(base, body, 0xf8, row) &&
        (!row || (CrouchField(base, row, 0xc, flags) && !(flags & 8)));
}
}

// Original54040 has consumed action3 and cleared EBX. Native/E presses keep
// their grapple eligibility; a separate RMB press takes the existing block path.
bool MinorityPcBlockPress(X86Context& ctx, uint8_t* base) {
    if (GrabTraceCurrent(base) && ctx.esi == grab_diagnostic.hero && ctx.ebp == grab_diagnostic.controller) {
        grab_diagnostic.stack = ctx.esp;
        GrabTrace("decision", base, ctx.eax & 255);
        GrabTargetTrace(base, ctx.ebp);
    }
    action_edges.grab_consumed = false;
    action_edges.grab_target = 0;
    action_edges.grab_query_used = false;
    action_edges.decision_stack = 0;
    if (!BlockOwner(ctx, base)) return false;
    action_edges.decision_stack = ctx.esp;
    const bool native_event = (ctx.eax & 255) != 0;
    action_edges.grab_consumed = native_event && !action_edges.native_press &&
        (action_edges.held & 8) && !(action_edges.previous & 8);
    const bool block = action_edges.block_pressed && !action_edges.block_used && !PcGunAiming(base,ctx.ebp);
    action_edges.block_used = true;
    return block && !native_event;
}

// A fresh explicit PC grab can select a contextual shoulder target without
// changing the persistent lock. The original eligibility and request still run.
bool MinorityPcGrabTarget(X86Context& ctx, uint8_t* base) {
    if (!action_edges.grab_consumed || action_edges.grab_query_used || action_edges.decision_stack != ctx.esp || !BlockOwner(ctx,base)) return false;
    action_edges.grab_query_used = true;
    uint32_t target = 0;
    if (!MinorityShoulderGrabTarget(ctx,base,ctx.esi,ctx.ebp,action_edges.epoch,target)) return false;
    action_edges.grab_target = target;
    action_edges.grab_hero = ctx.esi; action_edges.grab_controller = ctx.ebp;
    ctx.ebx = target;
    return true;
}
void MinorityPcGrabRequestTarget(X86Context& ctx, uint8_t* base) {
    uint32_t caller = 0, hero = 0, controller = 0, input = 0;
    pc::GameplayActions current{};
    if (action_edges.base != base || !action_edges.grab_target || ctx.esp > UINT32_MAX-44 ||
        ctx.esp+44 != action_edges.decision_stack ||
        !CrouchField(base,ctx.esp,36,caller) || caller != 0x5447a ||
        !CrouchField(base,ctx.esp,40,hero) || hero != action_edges.grab_hero ||
        !CrouchField(base,hero,0x13c,controller) || controller != action_edges.grab_controller ||
        !CrouchRead(base,0x2dc084,input) || input != action_edges.input ||
        !pc::GameplayActionSnapshot(current) || current.epoch != action_edges.epoch) return;
    ctx.ebp = action_edges.grab_target;
    action_edges.grab_target = 0;
}

// Failed explicit E grab does not turn into a block. Physical shared-button
// behavior and a separate RMB press while E is merely held remain unchanged.
bool MinorityPcGrabNoBlock(X86Context& ctx, uint8_t* base) {
    if (GrabTraceCurrent(base) && grab_diagnostic.stack == ctx.esp && ctx.esi == grab_diagnostic.hero)
        GrabTrace("eligibility_fallback", base);
    return action_edges.grab_consumed && action_edges.decision_stack == ctx.esp && BlockOwner(ctx, base);
}

// Original58310 has finished its obstruction query or constructed its request.
// Read-only diagnostics retain the native target and every CPU/memory field.
void MinorityPcGrabQueryTrace(X86Context& ctx, uint8_t* base) {
    if (GrabTraceCurrent(base) && ctx.ebx == grab_diagnostic.hero && ctx.esp <= UINT32_MAX - 44 &&
        ctx.esp + 44 == grab_diagnostic.stack) GrabTrace("obstruction_result", base, ctx.ebp);
}
void MinorityPcGrabRequestTrace(X86Context& ctx, uint8_t* base) {
    if (!GrabTraceCurrent(base) || ctx.ebx != grab_diagnostic.hero || ctx.esp > UINT32_MAX - 44 ||
        ctx.esp + 44 != grab_diagnostic.stack) return;
    uint32_t target = 0;
    CrouchField(base, ctx.eax, 0x14, target);
    GrabTrace(ctx.eax ? "request" : "allocation_failed", base, target);
}

void MinorityPcBlockHeld(X86Context& ctx, uint8_t* base) {
    if (!BlockOwner(ctx, base)) return;
    ctx.eax = (ctx.eax & 0xffffff00u) | unsigned(action_edges.native_block || (action_edges.block&&!PcGunAiming(base,ctx.ebp)));
}
