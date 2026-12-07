// Original PAS publication, playback arguments/cache and completion operate on
// controlled animation resources; the private asset cache is tested separately.
namespace reload_playback_cases {
X86Context Seam(){
    Setup();private_playback=true;Frame();Shot();Frame(true,true);Accept();
    W(proc+0xb8,4u);W(proc+0xbc,5u);
    auto c=Context();c.ecx=hero;c.eax=0x12345678;c.ebx=0x23456789;c.esi=0x3456789a;c.edi=0x456789ab;
    c.ebp=0x56789abc;c.cf=c.pf=c.of=1;c.xflags=0x200000;c.top=3;for(auto& value:c.st)value=0.125;
    W(c.esp+4,0x2ccf2u);W(c.esp+8,3u);W(c.esp+0xc,0x70000u);W(0x70000,0x40400u);
    W(c.esp+0x10,0x50400u);W(c.esp+0x14,0.f);W(c.esp+0x18,0x8a01u);W(c.esp+0x1c,UINT32_MAX);W(c.esp+0x34,0x129bc6u);
    return c;
}
void Update(){
    // Native command-list query sees the current aim request. Its target and
    // geometric solver are controlled; actual12D760 branching/ABI executes.
    W(proc+0x100,0x72000u);W(0x72000,proc+0x104);W(0x72004,proc+0x100);W(0x72008,1u);
    auto c=Context();c.ecx=0x73000;W(0x73004,0x1234u);W(c.esp+4,proc);W(c.esp+8,1.f/60);
    sub_0012D760(c,base);CHECK(c.esp==0x3800c&&c.eax==0x1234&&c.top==0);
}
void SeamCases(){
    auto c=Seam();const auto cpu=c;auto bytes=guest;const auto records=weapon_magazine::magazines;const auto token=weapon_magazine::reload;
    MinorityWeaponReloadPlayback(c,base);CHECK(R<uint32_t>(c.esp+0x10)==0x71800&&private_clip_calls==1);
    std::memcpy(bytes.data()+c.esp+0x10,base+c.esp+0x10,4);
    CHECK(guest==bytes&&!std::memcmp(&cpu,&c,sizeof(c))&&!std::memcmp(records.data(),weapon_magazine::magazines.data(),sizeof(records))&&
          !std::memcmp(&token,&weapon_magazine::reload,sizeof(token)));
    for(unsigned rejection=0;rejection<23;++rejection){
        c=Seam();
        switch(rejection){
        case 0:weapon_magazine::reload.stage=weapon_magazine::Stage::None;break;
        case 1:weapon_magazine::reload.stage=weapon_magazine::Stage::Queued;break;
        case 2:weapon_magazine::reload.stage=weapon_magazine::Stage::Playing;break;
        case 3:weapon_magazine::reload.owner.base=nullptr;break;case 4:++c.ecx;break;
        case 5:W(c.esp+4,0x2ccf3u);break;case 6:W(c.esp+0x34,0x129c07u);break;
        case 7:W(c.esp+8,0u);break;case 8:W(0x70000,0x40000u);break;
        case 9:W(c.esp+0x10,0u);break;case 10:W(c.esp+0x14,.1f);break;
        case 11:W(c.esp+0x18,0x8a05u);break;case 12:W(c.esp+0x1c,0u);break;
        case 13:W(proc+0xb8,0xffffu);break;case 14:W(proc+0xbc,4u);break;
        case 15:enabled=false;break;case 16:W(controller+4,0u);break;
        case 17:W(registry+0xb4,2u);break;case 18:W(world+0x110,hero+0x400u);break;
        case 19:W(body+0xf4,0x74000u);break;case 20:W(0x2e2224,0x74000u);break;
        case 21:private_clip_failure=true;break;case 22:W(c.esp+0xc,0u);break;
        }
        const auto before=c;const auto memory=guest;const auto state=weapon_magazine::reload;
        MinorityWeaponReloadPlayback(c,base);
        CHECK(guest==memory&&!std::memcmp(&before,&c,sizeof(c))&&!std::memcmp(&state,&weapon_magazine::reload,sizeof(state)));
        CHECK(private_clip_calls==(rejection==21?1u:0u));
    }
    std::puts("PASS reload playback seam: exact4-byte argument replacement, CPU/x87/magazine/token preservation and23 owner/caller/slot/name/flags/resource exclusions.");
}
void Transactions(){
    for(unsigned row=0;row<5;++row){
        Setup();private_playback=true;selected_reload_row=int(row);W(wprops+8,row==4?0x5347554eu:0x50435246u);
        Frame();CHECK(Shot());Begin();CHECK(private_clip_calls==1&&private_tree_calls==1);
        CHECK(weapon_magazine::reload.clip==0x71000+row*0x200&&R<float>(tree+0x58)==1.15f&&Hud()=="4/5");
        for(float t:{0.f,.5f,1.f,1.1499f}){W(tree+0x50,t);CHECK(Complete()==-1&&Hud()=="4/5"&&R<int>(component+0x1c)==9);Update();CHECK(aim_updates==0);}
        W(tree+0x50,1.15f);Complete();CHECK(Hud()=="5/4"&&R<int>(component+0x1c)==9);
        Complete();CHECK(Hud()=="5/4");End();CHECK(R<uint32_t>(slots+12)==0);
        // Body dispatcher consumption is outside this reload slice. Retire the
        // prior acknowledged request before issuing another physical key edge.
        W(body,body+4);W(body+8,body);
        CHECK(Shot());Frame();Begin();CHECK(private_tree_calls==2&&weapon_magazine::reload.clip==0x71000+row*0x200&&R<float>(tree+0x50)==0);
        End();CHECK(Hud()=="4/4");
    }
    for(bool prior_private:{false,true}){
        Setup();private_playback=true;Frame();Shot();
        W(slots+12,tree);W(tree+4,0x10u);W(tree+8,hero);W(tree+0x44,0x40400u);
        W(tree+0x48,prior_private?0x71800u:0x50400u);W(tree+0x50,1.15f);W(tree+0x58,1.15f);W(tree+0x60,0u);
        Begin();CHECK(private_tree_calls==1&&R<uint32_t>(tree+0x48)==0x71800&&R<float>(tree+0x50)==0);
    }
    // Native8A01 does not restart an unfinished same-name tree. This is not
    // claimed as a force-restart flag; ordinary exit clears slot3 before retry.
    Setup();private_playback=true;Frame();Shot();W(slots+12,tree);W(tree+4,0x10u);W(tree+8,hero);
    W(tree+0x44,0x40400u);W(tree+0x48,0x50400u);W(tree+0x58,1.f);W(tree+0x50,.25f);W(tree+0x60,0u);
    Begin();CHECK(private_clip_calls==1&&private_tree_calls==0&&R<uint32_t>(tree+0x48)==0x50400);Update();CHECK(aim_updates==1);End();
    Setup();private_playback=true;private_clip_failure=true;Frame();Shot();Begin();
    CHECK(R<uint32_t>(tree+0x48)==0x50400&&R<float>(tree+0x58)==1.f);Update();CHECK(aim_updates==1);
    W(tree+0x50,1.f);Complete();CHECK(Hud()=="5/4");End();
    Setup();private_playback=true;Frame();Shot();Start();CHECK(private_clip_calls==0&&R<uint32_t>(tree+0x48)==0x50400);
    Update();CHECK(aim_updates==1);W(tree+0x50,1.f);Complete();CHECK(Hud()=="4/5");
    std::puts("PASS all5 private manual paths: actual native PAS publication/playback arguments/2B9C0 fresh and completed-name reuse;1.15s end commits once, repeat starts0, retail/cache-failure/automatic reload retain native aim and ammo semantics.");
}
void PoseOwnership(){
    for(unsigned rejection=0;rejection<10;++rejection){
        Setup();private_playback=true;Frame();Shot();Begin();
        auto c=Context();c.esi=proc;c.eax=weapon;
        CHECK(MinorityWeaponReloadPose(c,base));
        switch(rejection){
        case 0:End();break;case 1:enabled=false;break;case 2:W(controller+4,0u);Frame();break;
        case 3:W(tree+0x48,0x50400u);break;case 4:W(slots+12,0u);break;
        case 5:++c.esi;break;case 6:++c.eax;break;case 7:W(proc+0xb8,0u);break;
        case 8:W(registry+0xb4,2u);break;case 9:W(component+0x18,0x4008u);break;
        }
        const auto before=c;const auto memory=guest;const auto records=weapon_magazine::magazines;
        CHECK(!MinorityWeaponReloadPose(c,base));CHECK(guest==memory&&!std::memcmp(&before,&c,sizeof(c))&&
            !std::memcmp(records.data(),weapon_magazine::magazines.data(),sizeof(records)));
        CHECK(R<int>(component+0x1c)==9&&weapon_magazine::magazines[0].loaded==4);
    }
    std::puts("PASS private-pose IK gate: native update bypass only while captured manual clip owns slot3;10 cancellation/retail/identity exclusions preserve CPU and guest state.");
}
void FamilyCases(){
    for(unsigned rig=1;rig<=2;++rig)for(bool ready:{false,true}) {
        Setup();private_playback=true;
        const char* name=rig==1?"NIKI_CALM_IDLE":"BENM_CALM_IDLE";
        W(0x41028,int16_t(1));W(0x46000,uint16_t(5));W(0x29114,0x47000u);
        W(0x47000,uint16_t(std::strlen(name)));std::strcpy((char*)base+0x47004,name);
        W(0x44004,0x48000u);W(0x48010,0x48100u);W(0x48100,0x47000u);W(0x48104,0x48200u);
        W(0x48000+(rig==1?8:12),0x44100u);W(0x48200,uint8_t(ready?'Z':'R'));W(0x48210,1.f);
        Frame();CHECK(Loaded()==5&&weapon_magazine::magazines[0].private_reload==ready);
        if(ready)CHECK(weapon_magazine::magazines[0].reload_rig==rig);
        Shot();Begin();CHECK(private_clip_calls==unsigned(ready));
        W(tree+0x50,ready?1.15f:1.f);Complete();CHECK(Hud()=="5/4");End();
    }
    for(unsigned missing=0;missing<7;++missing){
        Setup();private_playback=true;
        switch(missing){
        case 0:W(0x29010,1u);break; // No identified locomotion rig.
        case 1:W(0x41028,int16_t(1));break; // Nara: forward only.
        case 2:W(0x46000+3*0x1c,uint16_t(0));break;
        case 3:W(0x60300,uint8_t('R'));break;
        case 4:W(0x4101c,7u);break; // Matching names outside group0 do not qualify.
        case 5:W(0x41028,int16_t(1025));break;
        case 6:W(0x46000+2*0x1c,uint16_t(0xffff));break;
        }
        Frame();CHECK(Loaded()==5&&!weapon_magazine::magazines[0].private_reload);Shot();Begin();
        CHECK(private_clip_calls==0&&weapon_magazine::reload.clip==0x50400&&R<float>(tree+0x58)==1.f);
        Update();CHECK(aim_updates==1);W(tree+0x50,1.f);Complete();CHECK(Hud()=="5/4"&&R<int>(component+0x1c)==9);
    }
    std::puts("PASS7 private-rig exclusions: absent/forward-only/missing/invalid locomotion family retains supported magazines, original reload pose, native aim and conserved end-commit.");
}
void ConcurrentAim(){
    // Live hero has low address byte20. Native128B2E reuses its argument byte
    // for the aim flag, so a hero-address comparison at128C20 is invalid.
    for(uint8_t aim_flag:{uint8_t(0),uint8_t(1)}){
        Setup(0x11020);private_playback=true;Frame();Shot();Frame(true,true);
        CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Queued);
        auto c=Context();c.ecx=0x76000;W(c.esp+4,0x76100u);W(c.esp+8,aim_flag);
        W(0x76100,1.f);W(0x76104,2.f);W(0x76108,3.f);sub_0005B650(c,base);CHECK(c.esp==0x3800c);
        c=Context();c.ecx=body;W(c.esp+4,0x76000u);sub_00106E50(c,base);CHECK(c.esp==0x38008);
        Accept();CHECK(R<uint32_t>(0x38004)==((hero&~255u)|aim_flag));
        CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Accepted);
        Start();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Playing&&R<float>(tree+0x58)==1.15f);
        W(tree+0x50,1.15f);Complete();CHECK(Hud()=="5/4"&&R<int>(component+0x1c)==9);End();
    }
    std::puts("PASS original5B650 aim producer+106E50 queue+128AA0 mixed aim/reload: native overwrites hero argument byte, stable body/procedure ownership admits private playback and conserved commit.");
    for(unsigned mismatch=0;mismatch<10;++mismatch){
        Setup(0x11020);Frame();Shot();Frame(true,true);
        auto c=Context();c.ebp=0xdeadbeef;c.eax=weapon_magazine::reload.command;
        W(c.esp,0x110d40u);W(c.esp+4,body);W(c.esp+8,0xau);W(c.esp+12,0u);
        switch(mismatch){
        case 0:W(c.esp,0x110d41u);break;case 1:++c.eax;break;case 2:W(c.esp+4,body+4);break;
        case 3:W(proc+4,hero+0x200);break;case 4:W(world+0x110,hero+0x200);break;
        case 5:W(registry+0xb4,2u);break;case 6:enabled=false;break;
        case 7:W(c.esp+8,3u);break;case 8:W(c.esp+12,2u);break;case 9:W(body+0x140,proc+0x200u);break;
        }
        const auto cpu=c;const auto bytes=guest;const auto token=weapon_magazine::reload;
        MinorityWeaponReloadAccepted(c,base);
        CHECK(!std::memcmp(&cpu,&c,sizeof(c))&&guest==bytes&&!std::memcmp(&token,&weapon_magazine::reload,sizeof(token)));
    }
    std::puts("PASS10 shared-query acceptance exclusions: wrong caller/queued command/body/procedure owner/local hero/weapon generation/original mode/type/subtype/procedure identity retain exact CPU, guest memory and transaction.");
}
}
void ReloadPlaybackCases(){reload_playback_cases::ConcurrentAim();reload_playback_cases::SeamCases();reload_playback_cases::Transactions();reload_playback_cases::PoseOwnership();reload_playback_cases::FamilyCases();}
