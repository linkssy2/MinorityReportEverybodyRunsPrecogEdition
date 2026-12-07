#include "../analysis/pc_cycle_native_fixture.inc"

void DedicatedHero(bool armed=false){
    W(0x2dafe8,0xd000u);W(0xd110,0xa000u);W(0xa134,0x2008u);W(0xa13c,0x9000u);
    W(0x2db9f8,0xe000u);W(0xe0a8,0xa000u);W(0xe0ac,1u);W(0x9004,armed?0x40000u:0u);
}
void RepeatCollector(){auto c=Context();c.ecx=input_object;sub_00050060(c,guest.data());CHECK(c.esp==0x18004);}
void DedicatedKick(){
    for(unsigned config=0;config<4;++config)for(bool camera:{false,true}){
        Setup(config);DedicatedHero();shoulder=camera;
        Exact(Actions(16),16,16,0);Exact(Actions(16),16,0,0);Exact(Actions(0),0,0,16);
        // A native consumed strong-attack query sees one press; R has no kick bit.
        Actions(16);auto c=Context();c.ecx=input_object;W(c.esp+4,4u);W(c.esp+8,0u);
        sub_0004FE90(c,guest.data());CHECK((c.eax&255)==1);
        c=Context();c.ecx=input_object;W(c.esp+4,4u);W(c.esp+8,0u);sub_0004FE90(c,guest.data());CHECK((c.eax&255)==0);
        Actions(0);host_actions.reload_pressed=true;++host_actions.reload_serial;++host_actions.serial;Exact(Actions(0),0,0,0);
        CHECK(MinorityPcReloadX(guest.data(),input_object));CHECK(!MinorityPcReloadX(guest.data(),input_object));
        // Holding V after drawing cannot fire any native gun input. LMB remains action5.
        Setup(config);DedicatedHero(true);shoulder=camera;Exact(Actions(16),0,0,0);CHECK(!FireHeld()&&!FireEdge());
        Exact(Actions(48),32,32,0);CHECK(FireHeld()&&FireEdge()&&!FireEdge());
        // Physical strong attack keeps its original contextual semantics.
        Setup(config);DedicatedHero(true);const auto physical=1u<<presets[config][4];
        auto e=Actions(16,physical);CHECK((e.held&16)&&(e.pressed&16)&&FireHeld());
        Setup(config);DedicatedHero();W(input_object+0x10c,16u);Exact(Actions(16),0,0,0);
        Setup(config);DedicatedHero();W(0xe0ac,2u);Exact(Actions(16),0,0,0);
        Setup(config);DedicatedHero();W(child+0xc,5u);Exact(Actions(16),0,0,0);
        Setup(config);DedicatedHero();native_hooks=false;Exact(Actions(16),0,0,0);
    }
    std::puts("PASS dedicated V/native strong4 across4presets and both camera modes; unarmed press/hold/release, actual consumed query, armed no-fire, independent LMB, physical context, masks/owner/pause exclusions");
}
void DedicatedReload(){
    for(unsigned config=0;config<4;++config){
        Setup(config);DedicatedHero(true);host_actions.serial=1;host_actions.reload_pressed=true;++host_actions.reload_serial;Exact(Actions(0),0,0,0);
        RepeatCollector();CHECK(MinorityPcReloadX(guest.data(),input_object));CHECK(!MinorityPcReloadX(guest.data(),input_object));
        RepeatCollector();CHECK(!MinorityPcReloadX(guest.data(),input_object));CHECK(!FireHeld()&&!FireEdge());
        ++host_actions.serial;host_actions.reload_pressed=false;Actions(0);CHECK(!MinorityPcReloadX(guest.data(),input_object));
        ++host_actions.serial;host_actions.reload_pressed=true;++host_actions.reload_serial;Actions(0);CHECK(MinorityPcReloadX(guest.data(),input_object));
        // PC R and physical X coalesce, including presets where X is grab3.
        ++host_actions.serial;Actions(8,2);CHECK(MinorityPcReloadX(guest.data(),input_object));CHECK(!MinorityPcReloadX(guest.data(),input_object));
        CHECK(R<uint32_t>(input_object+0xfc)==8&&R<uint32_t>(input_object+0x100)==8);
        // No press survives an unavailable host, a new epoch, or a later publication.
        Setup(config);host_actions.serial=1;host_actions.reload_pressed=true;++host_actions.reload_serial;Actions(0);host_available=false;CHECK(!MinorityPcReloadX(guest.data(),input_object));
        Setup(config);host_actions.serial=1;host_actions.reload_pressed=true;++host_actions.reload_serial;Actions(0);++host_epoch;CHECK(!MinorityPcReloadX(guest.data(),input_object));
        Setup(config);host_actions.serial=1;host_actions.reload_pressed=true;++host_actions.reload_serial;Actions(0);++host_actions.serial;host_actions.reload_pressed=false;Actions(0);CHECK(!MinorityPcReloadX(guest.data(),input_object));
        Setup(config);host_actions.reload_pressed=true;++host_actions.reload_serial;W(child+0xc,5u);Actions(0);CHECK(!MinorityPcReloadX(guest.data(),input_object));
        // A real new-epoch press is accepted, but same-publication repeated reads are not.
        Setup(config);host_actions.serial=1;host_epoch=2;host_actions.reload_pressed=true;++host_actions.reload_serial;Actions(0);CHECK(MinorityPcReloadX(guest.data(),input_object));
        CHECK(!MinorityPcReloadX(guest.data(),input_object));
    }
    std::puts("PASS independent R publication pulse, repeated collector/read dedup, PC+pad coalescing, E provenance, focus/epoch/pause expiry and no gun-fire action");
}
void DedicatedCycle(){
    constexpr uint32_t inventory=0x10000,entries=0x11000,controller=0x9000;
    auto prepare=[&](unsigned config){
        Setup(config);DedicatedHero(true);W(inventory+0x10,entries);W(inventory+0x14,4u);
        for(unsigned n=0;n<4;++n){const uint32_t handle=0x2100+n*8;W(entries+n*12,n==1?1u:0u);W(entries+n*12+4,handle);
            W(0xe0a0+((handle>>3)&0x3ff)*8,0x20000+n*0x100);W(0xe0a4+((handle>>3)&0x3ff)*8,1u);}
    };
    auto publish=[&](bool next,bool previous,uint32_t physical=0){
        ++host_actions.serial;host_actions.next_weapon_pressed=next;host_actions.previous_weapon_pressed=previous;host_actions.next_weapon_serial+=next;host_actions.previous_weapon_serial+=previous;return Actions(0,physical);
    };
    auto select=[&](bool completed=true){
        if(completed)W(controller+0xd8,0u); // Native attachment completion is outside this slice.
        auto c=Context();c.edi=controller;c.ebp=inventory;W(c.esp+0x28,0u);W(c.esp+0x20,0xa000u);
        NativeCycleSelection(c,guest.data());CHECK(c.esp==0x18000);return R<uint32_t>(inventory+0x18);
    };
    for(unsigned config=0;config<4;++config){
        prepare(config);
        for(unsigned wanted:{2u,3u,0u}){publish(true,false);CHECK(select()==wanted);CHECK(R<uint32_t>(controller+0xf8)==2);
            CHECK(R<uint32_t>(0x18014)==0x20000+wanted*0x100);CHECK(select()==wanted);}
        for(unsigned wanted:{3u,2u,0u}){publish(false,true);CHECK(select()==wanted);CHECK(R<uint32_t>(controller+0xf8)==1);}
        publish(true,true);CHECK(select()==2); // Original simultaneous-direction priority is Next.
        prepare(config);publish(true,false,1u<<presets[config][8]);CHECK(select()==2);CHECK(select()==2);
        RepeatCollector();CHECK(select()==2); // Same publication cannot create another wheel edge.
        publish(false,false);CHECK(select()==2);
        prepare(config);W(input_object+0x10c,256u);publish(true,false);CHECK(select()==0);
        W(input_object+0x10c,0u);RepeatCollector();CHECK(select()==0);publish(false,false);CHECK(select()==0);
        publish(true,false);CHECK(select()==2);
        prepare(config);publish(true,false);W(controller+0xd8,8u);CHECK(select(false)==0);
        publish(false,false);CHECK(select()==0); // Busy original consumer does not queue a later cycle.
        prepare(config);host_available=false;publish(true,false);CHECK(select()==0);
        prepare(config);publish(true,false);CHECK(select()==2);host_available=false;Step(false);host_available=true;RepeatCollector();CHECK(select()==2);
        ++host_epoch;host_actions.next_weapon_serial=host_actions.previous_weapon_serial=0;publish(false,false);CHECK(select()==2);publish(false,true);CHECK(select()==0);
        prepare(config);W(child+0xc,5u);publish(true,false);CHECK(select()==0);
        prepare(config);native_hooks=false;publish(true,false);CHECK(select()==0);
        // Toggle configuration still coalesces the physical and PC edge once.
        prepare(config);W(input_object+0x108,256u);publish(true,false,1u<<presets[config][8]);CHECK(select()==2);
        publish(true,false);CHECK((R<uint32_t>(input_object+0xfc)&256)==0);
        CHECK(!FireHeld()&&!FireEdge());
    }
    std::puts("PASS actual50060/4FE90/57A70/F6A10/F7450/35E00 cycling: both directions, holes, wrap, consecutive wheel publications, consumed-once, simultaneous native priority, masks/busy/menu/focus, toggle coalescing; native attachment is a stated boundary");
}
void PublishedBindings(){
    for(bool remapped:{false,true})for(unsigned config=0;config<4;++config){
        Setup(config);DedicatedHero();pc::State producer;auto bindings=pc::kDefaults;
        if(remapped){bindings[10]={'T','G'};bindings[22]={'B','N'};bindings[23]={pc::kWheelDown,'O'};bindings[24]={pc::kWheelUp,'P'};}
        auto publish=[&]{
            producer.Publish(1.0/60.0,1,false);++host_actions.serial;
            host_actions.kick=producer.Bound(22,bindings);host_actions.reload_pressed=producer.Pressed(10,bindings);
            host_actions.next_weapon_pressed=producer.Pressed(23,bindings);host_actions.previous_weapon_pressed=producer.Pressed(24,bindings);
            host_actions.reload_serial=producer.PressSerial(10,bindings);host_actions.next_weapon_serial=producer.PressSerial(23,bindings);host_actions.previous_weapon_serial=producer.PressSerial(24,bindings);
            return Step(false);
        };
        producer.Key(bindings[22].primary,true);producer.Key(bindings[22].primary,false);Exact(publish(),16,16,0);
        Exact(publish(),0,0,16);
        producer.Key(bindings[10].primary,true);producer.Key(bindings[10].primary,false);Exact(publish(),0,0,0);
        CHECK(MinorityPcReloadX(guest.data(),input_object));RepeatCollector();CHECK(!MinorityPcReloadX(guest.data(),input_object));
        for(unsigned n=0;n<2;++n){producer.Key(bindings[23].primary,true);producer.Key(bindings[23].primary,false);auto e=publish();CHECK(e.held==256&&e.pressed==256);}
        producer.Key(bindings[24].primary,true);producer.Key(bindings[24].primary,false);auto e=publish();CHECK(e.held==128&&e.pressed==128&&e.released==256);
        if(remapped){
            producer.Key('R',true);producer.Key('V',true);Exact(publish(),0,0,128);CHECK(!MinorityPcReloadX(guest.data(),input_object));
            producer.Key('G',true);producer.Key('N',true);producer.Key('O',true);e=publish();CHECK(e.held==(16|256)&&e.pressed==(16|256));CHECK(pc_pulses.reload);
            e=publish();CHECK(e.held==16&&!e.pressed&&e.released==256);CHECK(!MinorityPcReloadX(guest.data(),input_object));
            producer.Key('G',false);publish();DedicatedHero(true);producer.Key('G',true);publish();CHECK(MinorityPcReloadX(guest.data(),input_object));
        }
        // The same persisted Reload binding remains Xbox X in menus only.
        producer.Clear();producer.Key(bindings[10].primary,true);producer.Publish(1.0/60.0,1,false);
        input::Pad pad{};pad.analog[2]=73;producer.Merge(pad,bindings,true);CHECK(pad.analog[2]==73);
        producer.Merge(pad,bindings,false);CHECK(pad.analog[2]==255);
    }
    std::puts("PASS actual pc::State key/tap/Publish/Bound/Pressed/Merge to original50060: default/remapped/alternate Kick/Reload/cycle, consecutive wheel pulses, held key no repeated cycle, gameplay X suppression and menu/physical X preservation; WM routing tested separately by host fixture");
}
void DelayedPublication(){
    for(unsigned config=0;config<4;++config){Setup(config);DedicatedHero(true);pc::State producer;
        producer.Key(pc::kWheelUp,true);producer.Key(pc::kWheelUp,false);producer.Key('R',true);producer.Key('R',false);
        for(unsigned i=0;i<4;++i)producer.Publish(1./60,1,false);
        host_actions.serial=4;host_actions.reload_serial=producer.PressSerial(10,pc::kDefaults);
        host_actions.next_weapon_serial=producer.PressSerial(23,pc::kDefaults);
        CHECK(!producer.Pressed(10,pc::kDefaults)&&!producer.Pressed(23,pc::kDefaults));
        auto e=Actions(0);CHECK(e.pressed==256&&e.held==256);CHECK(MinorityPcReloadX(guest.data(),input_object));
        auto c=Context();c.ecx=input_object;W(c.esp+4,8u);W(c.esp+8,0u);sub_0004FE90(c,guest.data());CHECK(c.eax&255);
        RepeatCollector();CHECK(!R<uint32_t>(input_object+0x100));CHECK(!MinorityPcReloadX(guest.data(),input_object));
        ++host_actions.serial;e=Actions(0);CHECK(!e.pressed&&!e.held);
        // A consumed masked request never reappears after the script releases it.
        ++host_actions.next_weapon_serial;W(input_object+0x10c,256u);++host_actions.serial;Actions(0);
        W(input_object+0x10c,0u);++host_actions.serial;e=Actions(0);CHECK(!e.pressed&&!e.held);
    }
    std::puts("PASS delayed four-presentation State edge counters through original50060, consume once and masked-edge expiry");
}
void ShoulderCycleRing(){
    constexpr uint32_t inventory=0x10000,entries=0x11000,controller=0x9000,actor=0xa000,body=0xb000,proc=0xc000;
    auto prepare=[&](unsigned config,bool single=false){
        Setup(config);DedicatedHero(false);shoulder=true;
        W(actor+0x130,body);W(body+0x140,proc);W(proc+0x88,3u);W(inventory+0x10,entries);W(inventory+0x14,single?1u:4u);
        for(unsigned i=0;i<(single?1u:4u);++i){uint32_t h=0x2100+i*8,e=0x20000+i*0x200;
            W(entries+i*12,i==1?1u:0u);W(entries+i*12+4,h);W(0xe0a0+((h>>3)&0x3ff)*8,e);W(0xe0a4+((h>>3)&0x3ff)*8,1u);W(e+0x134,h);}
    };
    auto step=[&](int direction,uint32_t physical=0,bool completed=true){
        ++host_actions.serial;if(direction>0)++host_actions.next_weapon_serial;if(direction<0)++host_actions.previous_weapon_serial;
        if(completed)W(controller+0xd8,R<uint32_t>(controller+0xd8)&~8u);
        Actions(0,physical);auto c=Context();c.edi=controller;c.ebp=inventory;W(c.esp+0x20,actor);W(c.esp+0x28,0u);
        const auto old_index=R<uint32_t>(inventory+0x18);
        NativeCycleSelection(c,guest.data());CHECK(c.esp==0x18000);
        if(R<uint32_t>(controller+0xd8)&8)CHECK(R<uint32_t>(inventory+0x1c)==old_index);
        c=Context();c.edi=0;W(c.esp+0x10,controller);W(c.esp+0x14,input_object);W(c.esp+0x20,actor);
        NativeWeaponRequest(c,guest.data());CHECK(c.esp==0x18000);
        return R<uint32_t>(inventory+0x18);
    };
    auto settle=[&](bool armed){W(controller+4,armed?0x40000u:0u);W(controller+0xd8,armed?0x40u:0u);};
    for(unsigned config=0;config<4;++config){
        prepare(config);CHECK(step(1)==0&&weapon_choice.drawn&&(R<uint32_t>(controller+0xd8)&0x40));settle(true);
        CHECK(step(1)==2&&weapon_choice.drawn);settle(true);CHECK(step(1)==3&&weapon_choice.drawn);settle(true);
        CHECK(step(1)==3&&!weapon_choice.drawn&&(R<uint32_t>(controller+0xd8)&0x80));settle(false);
        CHECK(step(-1)==3&&weapon_choice.drawn);settle(true);CHECK(step(-1)==2);settle(true);CHECK(step(-1)==0);settle(true);
        CHECK(step(-1)==0&&!weapon_choice.drawn);settle(false);CHECK(step(1)==0&&weapon_choice.drawn);
        prepare(config,true);CHECK(step(1)==0&&weapon_choice.drawn);settle(true);CHECK(step(1)==0&&!weapon_choice.drawn);
        settle(false);CHECK(step(-1)==0&&weapon_choice.drawn);settle(true);CHECK(step(-1)==0&&!weapon_choice.drawn);
        prepare(config,true);CHECK(step(1)==0&&weapon_choice.drawn);settle(true);
        for(unsigned i=0;i<3;++i)CHECK(step(0)==0&&weapon_choice.drawn&&(R<uint32_t>(input_object+0xfc)&64));
        ++host_epoch;host_actions.next_weapon_serial=host_actions.previous_weapon_serial=0;
        CHECK(step(0)==0&&weapon_choice.drawn);CHECK(step(1)==0&&!weapon_choice.drawn);
        prepare(config);W(input_object+0x10c,64u);CHECK(step(1)==2&&!weapon_choice.active); // Original selection remains, forced draw prohibited.
        prepare(config);W(input_object+0x10c,256u);CHECK(step(1)==0&&!weapon_choice.active);
        prepare(config);W(controller+0xd8,8u);CHECK(step(1,0,false)==0&&!weapon_choice.active);CHECK(step(0)==0);
        prepare(config);CHECK(step(1,1u<<presets[config][8])==2&&!weapon_choice.active);
        prepare(config);CHECK(step(1,1u<<presets[config][6])==2&&!weapon_choice.active);
        prepare(config);W(0xe0a4+((0x2100>>3)&0x3ff)*8,2u);CHECK(step(1)==2&&!weapon_choice.active);
        prepare(config);W(body+0x30,0x12u);CHECK(step(1)==2&&!weapon_choice.active);
        prepare(config);shoulder=false;CHECK(step(1)==2&&!weapon_choice.active);
        prepare(config);W(child+0xc,5u);CHECK(step(1)==0&&!weapon_choice.active);
    }
    std::puts("PASS PC wheel native selection/holster ring: direct first/last draw, both directions+reversal, one gun, holes, original request40/80, masks/busy/physical/registry/carry/menu/camera exclusions; attachment completion controlled");
}
void DedicatedActions(){DedicatedKick();DedicatedReload();DedicatedCycle();PublishedBindings();DelayedPublication();ShoulderCycleRing();}

void WeaponWheelSelection(){
 constexpr uint32_t inventory=0x10000,entries=0x11000,controller=0x9000,actor=0xa000,body=0xb000;
 for(bool camera:{false,true})for(unsigned config=0;config<4;++config){
  Setup(config);DedicatedHero();shoulder=camera;W(actor+0x130,body);W(body+0x140,0xc000u);W(0xc088,3u);
  W(controller+0x14,inventory+4);W(inventory+4,controller+0x18);W(inventory+12,0x2fu);W(inventory+0x10,entries);W(inventory+0x14,4u);
  for(unsigned i=0;i<4;++i){uint32_t h=0x2100+i*8,e=0x20000+i*0x200,p=0x30000+i*0x100;
   W(entries+i*12,i==1?1u:0u);W(entries+i*12+4,h);W(0xe0a0+((h>>3)&0x3ff)*8,e);W(0xe0a4+((h>>3)&0x3ff)*8,1u);
   W(e+0x134,h);W(e+0x140,p);W(p+8,0x5347554eu);
  }
  wheel_requested=true;Actions(0);CHECK(published_wheel.count==4&&published_wheel.items[0].handle==0&&published_wheel.items[2].handle==0x2110);
  wheel_requested=false;
  auto choose=[&](uint32_t h){
   ++host_actions.serial;++host_actions.wheel_serial;host_actions.wheel_hero=0x2008;host_actions.wheel_weapon=h;
   W(controller+0xd8,R<uint32_t>(controller+0xd8)&~8u);Actions(0);
   auto c=Context();c.edi=controller;c.ebp=inventory;W(c.esp+0x20,actor);W(c.esp+0x28,0u);NativeCycleSelection(c,guest.data());
   c=Context();c.edi=0;W(c.esp+0x10,controller);W(c.esp+0x14,input_object);W(c.esp+0x20,actor);NativeWeaponRequest(c,guest.data());
  };
  for(unsigned wanted:{3u,0u,2u}){
   choose(0x2100+wanted*8);CHECK(R<uint32_t>(inventory+0x18)==wanted&&weapon_choice.active&&weapon_choice.drawn);
   CHECK(R<uint32_t>(controller+0xd8)&0x40);W(controller+4,0x40000u);
  }
  choose(0);CHECK(!weapon_choice.drawn&&(R<uint32_t>(controller+0xd8)&0x80));
  W(controller+4,0u);choose(0x2100);CHECK(weapon_choice.drawn&&R<uint32_t>(inventory+0x18)==0);
  wheel_requested=true;W(0xe0a4+((0x2100>>3)&0x3ff)*8,2u);WheelInventoryFrame(guest.data());CHECK(!published_wheel.count);
 }
 std::puts("PASS copied wheel inventory/holes/stale handles, direct native slot3/0/2 equip and fists holster, both camera modes/four presets; native attachment request path");
}
