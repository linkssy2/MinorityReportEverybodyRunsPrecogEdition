namespace empty_weapon_cases {
constexpr uint32_t inventory=0x90000,entries=0x91000,save_data=0xa0000;
std::vector<weapon_magazine::Owner> Inventory(unsigned count,unsigned selected=0){
    using namespace lifetime_cases;Setup();Frame();std::vector<weapon_magazine::Owner> guns{Current()};
    for(unsigned i=1;i<count;++i)guns.push_back(Additional(i));
    W(target_node,inventory+4);W(inventory+4,controller+0x18);W(inventory+0xc,0x2fu);
    W(controller+8,0x8000u);W(inventory+0x10,entries);W(inventory+0x14,count);W(inventory+0x18,selected);
    for(unsigned i=0;i<count;++i){W(entries+i*12,0u);W(entries+i*12+4,guns[i].handle);W(guns[i].component+0x1c,0);}
    W(controller+0x118,guns[selected].weapon);Equip(guns[selected]);
    empty_cycles=empty_removals=empty_detaches=empty_deletions=0;return guns;
}
void EmptyUpdate(){
    auto c=Context();c.ecx=controller;c.esi=0x12345678;W(c.esp+4,hero);
    sub_00057E30(c,base);CHECK(c.esp==0x38008&&c.esi==0x12345678&&c.top==0);
}
void StowedUpdate(){
    W(controller+0xd8,0x400000u);auto c=Context();c.ecx=controller;W(c.esp+4,hero);
    c.ebx=0x11223344;c.ebp=0x22334455;c.esi=0x33445566;c.edi=0x44556677;
    sub_00056EF0(c,base);CHECK(c.esp==0x38008&&c.top==0&&c.ebx==0x11223344&&c.ebp==0x22334455&&c.esi==0x33445566&&c.edi==0x44556677);
}
void SaveGun(uint32_t w=weapon,unsigned index=2){
    auto c=Context();c.eax=w;c.esi=hero;c.edi=inventory;c.ebp=index;c.ebx=0x30+4*index;
    W(0x2dbd0c,save_data);W(save_data+0x20+index,uint8_t(0));W(save_data+0x30+4*index,0x76543210u);
    NativeSaveGun(c,base);CHECK(c.esp==0x38000&&c.top==0);
}
void Run(){
    for(uint32_t tag:{0x50435246u,0x5347554eu,0x4d414348u,0x534d464cu,0x474c4348u,0x534b474cu})
    for(unsigned count:{1u,3u})for(unsigned selected=0;selected<count;++selected){
        auto guns=Inventory(count,selected);const auto initial=std::vector<uint8_t>(base+entries,base+entries+count*12);
        W(wprops+8,tag);
        for(unsigned frame=0;frame<120;++frame){EmptyUpdate();StowedUpdate();}
        CHECK(empty_cycles==0&&empty_removals==0&&empty_detaches==0&&empty_deletions==0);
        CHECK(R<unsigned>(inventory+0x14)==count&&R<unsigned>(inventory+0x18)==selected);
        CHECK(!std::memcmp(base+entries,initial.data(),initial.size()));
        for(const auto& gun:guns)CHECK(R<int>(gun.component+0x1c)==0&&weapon_magazine::Registered(base,gun.weapon,gun.handle));
        lifetime_cases::Equip(guns[0]);Frame();CHECK(!Shot()&&Loaded()==0);Frame(true,true);
        CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None&&R<int>(component+0x1c)==0);
    }
    // Old paths independently reproduce automatic selection/drop and erasing
    // stowed empty entries; the latter executes native F7250 compaction.
    Inventory(1);native_hooks=false;EmptyUpdate();CHECK(empty_removals==1&&empty_cycles==0);
    Inventory(3);native_hooks=false;EmptyUpdate();CHECK(empty_removals==0&&empty_cycles==1);
    for(unsigned selected=0;selected<3;++selected){auto guns=Inventory(3,selected);native_hooks=false;StowedUpdate();
        CHECK(empty_detaches==2&&empty_deletions==2&&R<unsigned>(inventory+0x14)==1&&R<unsigned>(inventory+0x18)==0);
        CHECK(R<uint32_t>(entries+4)==guns[selected].handle);}
    // Explicit native removal remains valid with the new hooks enabled.
    Inventory(3);auto c=Context();c.ecx=inventory;W(c.esp+4,1u);sub_000F7250(c,base);
    CHECK(R<unsigned>(inventory+0x14)==2&&c.esp==0x38008);
    std::puts("PASS empty guns: native57E30/56EF0,six gun types,120 idle/switch-cleanup updates,one/three guns,first/middle/last index; original auto-drop/force-cycle and F7250 deletion negatives; explicit removal unchanged; zero ammo cannot fire or reload.");

    Inventory(1);Frame();CHECK(Loaded()==0);c=Context();c.ebp=inventory;c.edi=0x5347554e;W(c.esp+0x3c,4);
    W(c.esp,0x11111111u);W(c.esp+4,0x22222222u);W(c.esp+8,0x33333333u);W(c.esp+12,0x44444444u);
    NativeExistingGunPickup(c,base);CHECK(c.eax==weapon&&c.esp==0x38034&&c.edi==0x11111111&&c.esi==0x22222222&&c.ebp==0x33333333&&c.ebx==0x44444444);
    CHECK(R<int>(component+0x1c)==4&&R<unsigned>(inventory+0x14)==1&&R<unsigned>(entries+4)==0x2010);
    Frame();CHECK(Loaded()==0);Begin();W(tree+0x50,1.f);Complete();End();CHECK(Loaded()==4&&R<int>(component+0x1c)==4);CHECK(Shot());
    std::puts("PASS native existing-tag pickup E7ADB/F73F0/293D0/E7630 retains same identity and adds4 to zero; manual reload moves4 into magazine, one shot consumes1.");

    for(uint32_t tag:{0x50435246u,0x5347554eu,0x4d414348u,0x534d464cu,0x474c4348u,0x534b474cu})
    for(unsigned flow:{3u,5u,15u})for(unsigned body_case=0;body_case<3;++body_case)for(unsigned status:{0u,1u,2u}){
        Inventory(1);W(wprops+8,tag);W(0x700c,flow);W(entries,status);
        if(body_case==1)W(hero+0x130,0u);if(body_case==2)W(body+0x140,0xdeadbeefu);
        SaveGun();CHECK(R<uint8_t>(save_data+0x22)==1&&R<int>(save_data+0x38)==0);
    }
    Inventory(1);native_hooks=false;SaveGun();CHECK(R<uint8_t>(save_data+0x22)==0&&R<uint32_t>(save_data+0x38)==0x76543210);
    Inventory(1);W(component+0x1c,3);SaveGun();CHECK(R<uint8_t>(save_data+0x22)==1&&R<int>(save_data+0x38)==3);
    std::puts("PASS native serializer38360..38386: six guns,gameplay/pause/mission-transition0F,missing body/stale proc and all native inventory statuses save presence1/total0; old source omits0; positive counts unchanged.");

    for(unsigned reject=0;reject<11;++reject){
        Inventory(1);c=Context();c.esi=controller;c.eax=component;W(c.esp+4,weapon);W(c.esp+12,hero);
        switch(reject){case 0:enabled=false;break;case 1:W(0x700c,5u);break;case 2:W(component+0x18,0x4008u);break;
        case 3:W(registry+0xb4,2u);break;case 4:W(component,0x285b00u);break;case 5:W(component+0x1c,-1);break;
        case 6:W(wprops+8,0x42424154u);break;case 7:W(wprops+8,0x12345678u);break;case 8:W(c.esp+12,hero+0x1000);break;
        case 9:W(controller+0x118,weapon+0x1000);break;case 10:W(hero+0x130,0u);break;}
        const auto before=c;const auto memory=guest;CHECK(!MinorityWeaponKeepSelectedEmpty(c,base));CHECK(!std::memcmp(&c,&before,sizeof(c))&&guest==memory);
    }
    Inventory(3);c=Context();c.edi=weapon;c.eax=component;c.ebx=inventory;c.esi=0;W(c.esp+0x14,controller+4);
    {const auto before=c;const auto memory=guest;CHECK(MinorityWeaponKeepStowedEmpty(c,base));CHECK(!std::memcmp(&c,&before,sizeof(c))&&guest==memory);}
    W(entries+4,0x2110u);CHECK(!MinorityWeaponKeepStowedEmpty(c,base));W(entries+4,0x2010u);W(target_node,controller+0x18);CHECK(!MinorityWeaponKeepStowedEmpty(c,base));
    for(unsigned reject=0;reject<7;++reject){Inventory(1);c=Context();c.eax=0;c.ecx=weapon;c.esi=hero;c.edi=inventory;c.ebp=2;
        switch(reject){case 0:enabled=false;break;case 1:W(component+0x18,0x4008u);break;case 2:c.esi=hero+0x1000;break;
        case 3:W(entries+4,0x2110u);break;case 4:c.ebp=16;break;case 5:W(inventory+0x14,129u);break;case 6:W(target_node,controller+0x18);break;}
        const auto before=c;const auto memory=guest;CHECK(!MinorityWeaponSaveEmpty(c,base));CHECK(!std::memcmp(&c,&before,sizeof(c))&&guest==memory);}
    std::puts("PASS pure retention guards: classic mode,paused runtime,NPC/holder,stale generation,retired component,negative total,baton/unknown tag,wrong slot/list/index and malformed save bounds reject without CPU/guest writes.");
}
}
void EmptyWeaponCases(){empty_weapon_cases::Run();}
