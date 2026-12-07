// Connect the actual magazine/display API to the original HUD number builder.
#include "../src/game/weapon_hud.cpp"
#include <map>
#include <string>
bool hud_hook=true;
std::map<uint32_t,std::string> hud_strings;
void x86_trap(X86Context&,uint32_t pc,const char* why){std::fprintf(stderr,"native trap %08x: %s\n",pc,why);std::exit(90);}
#include "../analysis/weapon_hud_native_fixture.inc"
X86_FUNC(sub_000B0970){hud_strings[ctx.ecx]=std::to_string(R<int>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000132A0){hud_strings[ctx.ecx]=hud_strings.at(R<uint32_t>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0890){hud_strings.erase(R<uint32_t>(ctx.esp+4));ctx.esp+=4;}
X86_FUNC(sub_000B0BE0){const auto p=R<uint32_t>(ctx.esp+4);CHECK(p==0x2bdcb4||p==0x2bdcb8);hud_strings[ctx.ecx]=p==0x2bdcb8?"/":"%";ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0D80){hud_strings[ctx.ecx]+=hud_strings.at(R<uint32_t>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
std::string Hud(uint32_t w=weapon,uint32_t component_arg=component){
    hud_strings.clear();auto c=Context();c.esi=w;c.edi=component_arg;c.ebx=0x5347554e;
    NativeAmmoFormat(c,base);CHECK(c.esp==0x37ffc&&c.top==0);CHECK(hud_strings.size()==1&&hud_strings.contains(0x38018));
    return hud_strings.at(0x38018);
}
void DisplayReadOnly(uint32_t w=weapon,uint32_t c=component){
    const auto bytes=guest;const auto records=weapon_magazine::magazines;const auto transaction=weapon_magazine::reload;const unsigned input_reads=x_filters;
    int loaded=-1,reserve=-1;CHECK(MinorityWeaponAmmoDisplay(base,w,c,100,loaded,reserve));CHECK(loaded+reserve==R<int>(c+0x1c));
    CHECK(guest==bytes&&!std::memcmp(records.data(),weapon_magazine::magazines.data(),sizeof(records))&&
        !std::memcmp(&transaction,&weapon_magazine::reload,sizeof(transaction))&&input_reads==x_filters);
}
void HudLifetimeCases(){
    // A holstered HUD precedes the first equipped update (and may precede the
    // gun procedure). Preview caches capability, not an initialized partition.
    Setup();W(component+0x20,24);W(component+0x1c,24);W(controller+4,0u);W(controller+0x14,0u);W(body+0x140,0u);
    const auto before_preview=guest;const auto before_reload=weapon_magazine::reload;
    int preview_loaded=-1,preview_reserve=-1;
    CHECK(MinorityWeaponAmmoDisplay(base,weapon,component,24,preview_loaded,preview_reserve));
    CHECK(preview_loaded==12&&preview_reserve==12&&guest==before_preview&&x_filters==0);
    CHECK(!std::memcmp(&before_reload,&weapon_magazine::reload,sizeof(before_reload)));
    CHECK(weapon_magazine::magazines[0].supported&&!weapon_magazine::magazines[0].initialized&&
        weapon_magazine::magazines[0].loaded==0&&weapon_magazine::magazines[0].capacity==0);
    CHECK(Hud()=="12/12");DisplayReadOnly();
    W(0x700c,5u);CHECK(Hud()=="12/12");DisplayReadOnly();weapon_magazine::Owner paused;
    CHECK(!weapon_magazine::Current(base,weapon,component,paused));
    W(0x700c,3u);W(body+0x140,proc);W(controller+4,0xc0000u);W(controller+0x14,target_node);Frame();
    CHECK(Hud()=="12/12"&&Loaded()==12&&R<int>(component+0x1c)==24);
    W(0x700c,5u);CHECK(Hud()=="12/12");DisplayReadOnly();
    std::puts("PASS first holstered/procedureless HUD12/12 -> first draw12/12 -> pause12/12; preview only caches capability, gameplay alone initializes ammo.");

    Setup();W(component+0x20,24);W(component+0x1c,8);W(controller+4,0u);CHECK(Hud()=="8/0");
    lifetime_cases::Delta(0xe7b04,10);CHECK(Hud()=="12/6"&&!weapon_magazine::magazines[0].initialized);
    W(controller+4,0xc0000u);Frame();CHECK(Loaded()==12&&Shot()&&Hud()=="11/6");
    Begin();CHECK(Hud()=="11/6");W(0x700c,5u);CHECK(Hud()=="11/6");DisplayReadOnly();
    CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Playing);
    W(0x700c,3u);W(tree+0x50,1.f);Complete();CHECK(Hud()=="12/5"&&R<int>(component+0x1c)==17);End();
    W(0x700c,5u);CHECK(Hud()=="12/5");DisplayReadOnly();
    W(0x700c,3u);W(controller+4,0u);CHECK(Hud()=="12/5");DisplayReadOnly();
    std::puts("PASS pre-draw pickup preview8/0 ->12/6; shot11/6, paused in-progress reload unchanged, native completion12/5 and holster retain total17.");

    Setup();W(component+0x1c,0);CHECK(Hud()=="0/0"&&!weapon_magazine::magazines[0].initialized);DisplayReadOnly();
    Setup();W(0x50400,uint8_t('A'));CHECK(Hud()=="10/10"&&!weapon_magazine::magazines[0].checked&&!weapon_magazine::magazines[0].initialized);
    W(0x50400,uint8_t('Z'));CHECK(Hud()=="5/5"&&!weapon_magazine::magazines[0].initialized);DisplayReadOnly();Frame();CHECK(Loaded()==5);
    Setup();W(0x50400,uint8_t('A'));CHECK(Hud()=="10/10");W(0x50400,uint8_t('Z'));Frame();CHECK(Loaded()==5&&Hud()=="5/5");
    Setup();W(0x60000,uint8_t('A'));CHECK(Hud()=="5/5"&&!weapon_magazine::magazines[0].private_reload&&!weapon_magazine::magazines[0].checked);
    DisplayReadOnly();W(0x60000,uint8_t('Z'));Frame();CHECK(Loaded()==5&&weapon_magazine::magazines[0].private_reload&&weapon_magazine::magazines[0].checked);
    Setup();W(wprops+8,0x55555555u);CHECK(Hud()=="10/10"&&!weapon_magazine::magazines[0].initialized);
    Setup();Frame();weapon_magazine::magazines[0].loaded=4;W(component+0x1c,2);
    CHECK(Hud()=="2/0"&&weapon_magazine::magazines[0].loaded==4);DisplayReadOnly();
    W(component+0x1c,9);W(aprops+0xe8,3);CHECK(Hud()=="4/5"&&weapon_magazine::magazines[0].capacity==5);DisplayReadOnly();
    std::puts("PASS empty/unsupported preview, same-map late resource retry, preview-to-gameplay readiness and initialized-count/capacity non-reconciliation.");

    Setup();W(component+0x20,16);W(component+0x1c,8);Frame();CHECK(Hud()=="8/0");
    for(unsigned i=0;i<8;++i){
        W(controller+4,0u);W(controller+0x14,0u);Frame();weapon_magazine::Owner rejected;
        CHECK(!weapon_magazine::Current(base,weapon,component,rejected));
        CHECK(Hud()=="8/0");DisplayReadOnly();CHECK(R<int>(component+0x1c)==8);
        W(controller+4,0xc0000u);W(controller+0x14,target_node);Frame();CHECK(Hud()=="8/0");DisplayReadOnly();
    }
    CHECK(Shot()&&Hud()=="7/0");lifetime_cases::Delta(0xe7b04,5);CHECK(Hud()=="7/5");
    Begin();W(controller+4,0u);Frame();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
    CHECK(Hud()=="7/5");W(tree+0x50,1.f);Complete();CHECK(Hud()=="7/5"&&R<int>(component+0x1c)==12);DisplayReadOnly();
    W(controller+4,0xc0000u);Frame();CHECK(Hud()=="7/5");
    auto second=lifetime_cases::Additional(1);lifetime_cases::Find(second)->loaded=2;
    CHECK(Hud(second.weapon,second.component)=="2/8"&&Hud()=="7/5");
    W(controller+4,0u);W(controller+0x14,0u);CHECK(Hud(second.weapon,second.component)=="2/8"&&Hud()=="7/5");
    DisplayReadOnly(second.weapon,second.component);DisplayReadOnly();
    std::puts("PASS actual magazine->HUD->native formatter: repeated draw/holster8/0, shot/pickup7/5, interrupted reload no refill, selected-weapon switch and read-only retained partitions.");
    for(unsigned rejection=0;rejection<14;++rejection){
        Setup();W(component+0x20,16);W(component+0x1c,8);Frame();
        W(controller+4,0u);W(controller+0x14,0u);
        if(rejection==0)W(proc+4,hero+0x400u);
        if(rejection==1)enabled=false;
        if(rejection==2)W(registry+0xb4,2u);
        if(rejection==3)W(0x2dafe8,world+0x400u);
        if(rejection==4)W(world+0x110,hero+0x400u);
        if(rejection==5){auto c=Context();c.ecx=component;MinorityWeaponMagazineDestroyed(c,base);W(component,0x285b00u);}
        if(rejection==6)W(body+0xf4,0x70000u);
        if(rejection==7)W(0x2e2224,0x70000u);
        if(rejection==8)W(component+0x18,0x4008u);
        if(rejection==9)W(0x700c,4u);
        if(rejection==10)W(registry+0xac,2u);
        if(rejection==11)W(weapon+0x13c,component+0x100u);
        if(rejection==12)W(component+4,weapon+0x100u);
        if(rejection==13)W(0x6000,4u);
        const auto records=weapon_magazine::magazines;
        CHECK(Hud()=="8/16");CHECK(!std::memcmp(records.data(),weapon_magazine::magazines.data(),sizeof(records)));
    }
    std::puts("PASS display native fallback for stale procedure, original mode, stale hero/weapon generation/world/local hero, destroyed identity, changed PAS/map/holder/backrefs and non-gameplay/non-pause menus; no partition reconciliation.");
}
