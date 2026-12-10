// Real host State publication and native input collection feed the real magazine
// bridge. OS messages/focus remain covered by the separate host fixture.
namespace reload_input_cases {
pc::State producer;
std::array<pc::Binding,pc::kActionCount> bindings;
void Publish(){
    producer.Publish(1.0/60.0,1,false);++connected_actions.serial;
    connected_actions.reload_pressed=producer.Pressed(10,bindings);
    connected_actions.reload_serial=producer.PressSerial(10,bindings);
    connected_actions.next_weapon_pressed=producer.Pressed(23,bindings);
    connected_actions.next_weapon_serial=producer.PressSerial(23,bindings);
    connected_actions.previous_weapon_pressed=producer.Pressed(24,bindings);
    connected_actions.previous_weapon_serial=producer.PressSerial(24,bindings);
}
void Collect(uint32_t physical=0){
    W(input_object,physical);W(input_object+8,physical);
    W(input_object+0x100,0u);W(input_object+0x104,0u);
    auto c=Context();c.ecx=input_object;const auto esp=c.esp;
    sub_00050060(c,base);CHECK(c.esp==esp+4);
}
void Prepare(unsigned preset,bool remapped=false){
    Setup(0x11020);private_playback=true;selected_reload_row=0;W(wprops+8,0x50435246u);
    Frame();CHECK(Shot());CHECK(Hud()=="4/5");
    connected_input=true;connected_actions.epoch=1;producer={};bindings=pc::kDefaults;
    if(remapped)bindings[10]={'T','G'};
    for(unsigned i=0;i<16;++i)W(0x78004+i*4,reload_input_presets[preset][i]);
    auto c=Context();c.ecx=0x78000;sub_00050860(c,base);CHECK(c.esp==0x38004);
    Publish();Collect();Frame();
}
void Press(unsigned extra_publications=0,bool alternate=false){
    const auto key=alternate?bindings[10].alternate:bindings[10].primary;
    CHECK(key);producer.Key(key,true);producer.Key(key,false);Publish();
    for(unsigned n=0;n<extra_publications;++n)Publish();
    Collect();Frame();
}
void Finish(){
    CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Queued);
    // Add the real concurrent aim request which overwrites the old hero argument.
    auto c=Context();c.ecx=0x76000;W(c.esp+4,0x76100u);W(c.esp+8,uint8_t(1));
    W(0x76100,1.f);W(0x76104,2.f);W(0x76108,3.f);sub_0005B650(c,base);
    c=Context();c.ecx=body;W(c.esp+4,0x76000u);sub_00106E50(c,base);
    Accept();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Accepted);
    Start();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Playing);
    CHECK(R<float>(tree+0x58)==1.15f&&Hud()=="4/5");
    Publish();Collect();Frame();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Playing);
    W(tree+0x50,1.1499f);CHECK(Complete()==-1&&Hud()=="4/5");
    W(tree+0x50,1.15f);Complete();CHECK(Hud()=="5/4"&&R<int>(component+0x1c)==9);
    Complete();CHECK(Hud()=="5/4");End();
    W(body,body+4);W(body+8,body);
    Collect();Frame();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
}
void Cases(){
    for(unsigned preset=0;preset<4;++preset)for(bool remapped:{false,true})for(unsigned skipped:{0u,1u,4u}){
        Prepare(preset,remapped);Press(skipped,remapped);Finish();
    }
    for(unsigned preset=0;preset<4;++preset){
        Prepare(preset);W(proc+0x88,4u);Press();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
        W(proc+0x88,1u);Publish();Collect();Frame();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
        Press();Finish();
        Prepare(preset);W(component+0x1c,4);Press();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
        W(component+0x1c,9);Publish();Collect();Frame();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
        Press();Finish();
        Prepare(preset);producer.Key('R',true);producer.Key('R',false);Publish();Collect();connected_available=false;
        Frame();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
        connected_available=true;producer.Clear();++connected_actions.epoch;Publish();Collect();Frame();
        CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);Press();Finish();
        Prepare(preset);producer.Key('R',true);producer.Key('R',false);Publish();Collect(2);Frame(true,true);Finish();
    }
    std::puts("PASS connected State R publication/50060/PcReloadX/native mixed-aim acceptance/private1.15s completion:4presets, remapped alternate,1/4 intervening publications, once-only transfer, busy/no-reserve/focus expiry and PC+pad coalescing; total ammo conserved.");
}
void DiagnosticCases(){
    Setup();private_playback=true;Frame();Shot();Begin();W(tree+0x50,1.15f);Complete();End();
    for(const char* event:{"edge","queued","accepted","playback_private","started","completed"}){
        const std::string wanted=std::string("event=")+event+" ";
        CHECK(std::count_if(reload_log.begin(),reload_log.end(),[&](const auto& line){return line.find(wanted)!=std::string::npos;})==(diag::Enabled?1:0));
    }
    CHECK(Hud()=="5/4"&&R<int>(component+0x1c)==9);
    Setup();Frame();Shot();Frame(true,true);Frame();
    CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
    CHECK(std::count_if(reload_log.begin(),reload_log.end(),[](const auto& line){return line.find("event=frame_cancel ")!=std::string::npos;})==(diag::Enabled?1:0));
    Setup();Frame();const auto original=weapon_magazine::magazines;
    for(unsigned i=0;i<80;++i)Frame(true,true);
    CHECK(reload_log.size()==(diag::Enabled?128u:0u)&&weapon_magazine::reload_trace.requests==(diag::Enabled?64u:0u));
    CHECK(!std::memcmp(original.data(),weapon_magazine::magazines.data(),sizeof(original))&&R<int>(component+0x1c)==10);
    std::puts("PASS normal-log reload witness: exact native transaction milestones and queued-expiry outcome,64-request bound, unchanged magazine/ammo and existing CPU/guest preservation checks.");
}
void Aim(){
    auto c=Context();c.ecx=0x76000;W(c.esp+4,0x76100u);W(c.esp+8,uint8_t(1));
    W(0x76100,1.f);W(0x76104,2.f);W(0x76108,3.f);sub_0005B650(c,base);
    c=Context();c.ecx=body;W(c.esp+4,0x76000u);sub_00106E50(c,base);
}
X86Context Route(unsigned route){
    constexpr uint32_t state=0x2a000;
    auto c=Context();c.ecx=state;W(c.esp+4,hero);W(c.esp+8,body);
    W(state+8,route==1?6u:2u);W(state+0x28,1u);W(state+0x14,0x1000u);
    if(route==0||route==1)sub_00110B70(c,base);
    else if(route==2)sub_001194E0(c,base);
    else if(route==3)sub_0010B2E0(c,base);
    else sub_00128AA0(c,base);
    CHECK(c.esp==0x3800c&&c.top==0);
    return c;
}
bool HasNativeReloadCommand(){
    uint32_t node=R<uint32_t>(proc+0x100);
    for(unsigned n=0;node&&node!=proc+0x104&&n<16;++n){
        if(R<uint32_t>(node+8)==4)return true;
        node=R<uint32_t>(node);
    }
    return false;
}
void NativeRoutes(){
    // Old production observed only the jetpack query. Disabling the new shared
    // seam therefore reproduces the exact missing admission on the normal path.
    Prepare(0);W(0x50010,0.466666669f);Press();Aim();reload_query_hook=false;Route(0);
    CHECK(HasNativeReloadCommand()&&weapon_magazine::reload.stage==weapon_magazine::Stage::Queued);
    Start();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Queued&&R<float>(tree+0x58)==0.466666669f);
    Publish();Collect();Frame();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
    W(tree+0x50,0.466666669f);Complete();CHECK(Hud()=="4/5"&&R<int>(component+0x1c)==9);
    std::puts("PASS old jetpack-only admission negative: actual normal110B70 query creates native action4/retail0.466667s, but manual token expires and loaded4/reserve5 never transfers.");
    for(unsigned route=0;route<5;++route){
        Prepare(route%4);if(route==1)selected_reload_row=2;Press();Aim();reload_query_hook=false;
        const auto native_cpu=Route(route);const auto native_bytes=guest;
        Prepare(route%4);if(route==1)selected_reload_row=2;Press();Aim();const auto hooked_cpu=Route(route);
        CHECK(!std::memcmp(&native_cpu,&hooked_cpu,sizeof(native_cpu))&&guest==native_bytes);
        CHECK(HasNativeReloadCommand()&&weapon_magazine::reload.stage==weapon_magazine::Stage::Accepted);
        Start();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Playing&&R<float>(tree+0x58)==1.15f);
        Publish();Collect();Frame();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Playing);
        W(tree+0x50,1.1499f);CHECK(Complete()==-1&&Hud()=="4/5");
        W(tree+0x50,1.15f);Complete();CHECK(Hud()=="5/4"&&R<int>(component+0x1c)==9);End();
        // The same native command without a manual queued owner must stay retail.
        Prepare(route%4);auto c=Context();c.ecx=0x77000;sub_0005B630(c,base);
        c=Context();c.ecx=body;W(c.esp+4,0x77000u);sub_00106E50(c,base);Aim();Route(route);
        CHECK(HasNativeReloadCommand()&&weapon_magazine::reload.stage==weapon_magazine::Stage::None);
        Start();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None&&private_clip_calls==0);
        W(tree+0x50,1.f);Complete();CHECK(Hud()=="4/5"&&R<int>(component+0x1c)==9);
    }
    std::puts("PASS actual normal110B70 standing/crouch, jump1194E0, rappel10B2E0 and jetpack128AA0: four original reload query call sites, exact CPU/x87/guest parity at acceptance, mixed aim, manual-only private start/end transfer, native automatic commands unchanged.");
    Setup(0x11020);private_playback=true;selected_reload_row=0;W(wprops+8,0x50435246u);
    W(component+0x20,24);W(component+0x1c,24);Frame();
    for(unsigned n=0;n<12;++n)CHECK(Shot());
    lifetime_cases::Delta(0xe7b04,12);CHECK(Hud()=="0/24"&&R<int>(component+0x1c)==24);
    connected_input=true;connected_actions.epoch=1;producer={};bindings=pc::kDefaults;
    for(unsigned i=0;i<16;++i)W(0x78004+i*4,reload_input_presets[0][i]);
    auto c=Context();c.ecx=0x78000;sub_00050860(c,base);Publish();Collect();Frame();Press();Aim();Route(0);
    CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Accepted);Start();
    W(tree+0x50,1.1499f);CHECK(Complete()==-1&&Hud()=="0/24");
    W(tree+0x50,1.15f);Complete();CHECK(Hud()=="12/12"&&R<int>(component+0x1c)==24);End();
    W(controller+4,0u);CHECK(Hud()=="12/12");W(controller+4,0xc0000u);Frame();CHECK(Hud()=="12/12");
    W(0x700c,5u);CHECK(Hud()=="12/12");
    std::puts("PASS exact reported PCRF0/24 after native reserve pickup: actual normal manual R fills12/12 only at1.15s, total24 conserved through holster/draw/pause HUD.");
}
}
void ReloadInputCases(){reload_input_cases::Cases();reload_input_cases::DiagnosticCases();reload_input_cases::NativeRoutes();}
